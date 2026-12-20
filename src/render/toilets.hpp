#pragma once

class Text : public Skibidi {
public:
  struct Vertex {
    float x, y, u, v;
    uint32_t color;
  };

  Text(TextGooner &gooner, const char* text, float x, float y, uint32_t color, int32_t zindex)
  : Skibidi(zindex), gooner(gooner), text(text ? text : ""), x(x), y(y), color(color) {}

    void onResize(int pw, int ph) override {
        if (hasFrac) {
          x = frx * pw;
          y = fry * ph;
          geometryDirty = true;
        }
    }

    void update(float dt) override {
        if (!revealing || revealCount < 0) return;
        if (totalGlyphs <= 0) return;
        if (revealCount >= totalGlyphs) {
            revealing = false;
            return;
        }
        revealAccum += dt;
        int steps = 0;
        while (revealAccum >= 1.0f / revealSpeed && revealCount < totalGlyphs) {
            revealAccum -= 1.0f / revealSpeed;
            revealCount++;
            steps++;
        }
        if (steps > 0) geometryDirty = true;
    }

    void collect(JohnPork &pork) override {
        if (!visible || text.empty()) {
            if (text.empty()) {
                revealing = false;
                totalGlyphs = 0;
                revealCount = -1;
            }
            return;
        }

        if (!glyphsReady) {
          if (!gooner.ensureGlyphs(text)) return;
          glyphsReady = true;
          geometryDirty = true;
        }

        if (cachedAtlasRevision != gooner.getAtlasRevision() || cachedBaselineBias != baselineBias)
          geometryDirty = true;

        if (geometryDirty && !rebuildGeometry()) return;
        if (cachedVertices.empty() || cachedIndices.empty()) return;

        BatchKey key;
        key.program = gooner.getProgram();
        key.texUniform = gooner.getSampler();
        key.tex = gooner.getAtlas();
        key.layout = &gooner.getLayout();
        key.state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_ALPHA;
        key.samplerFlags = BGFX_SAMPLER_POINT;

        pork.pushGeometry(key, cachedVertices.data(),
            static_cast<uint32_t>(cachedVertices.size()), sizeof(Vertex),
            cachedIndices.data(), static_cast<uint32_t>(cachedIndices.size()));
    }

    void startReveal(float speed) {
        revealSpeed = speed;
        revealAccum = 0;
        if (text.empty()) {
            revealCount = -1;
            revealing = false;
            totalGlyphs = 0;
        } else {
            revealCount = 1;
            revealing = true;
        }
        geometryDirty = true;
    }

    void showAll() {
        revealing = false;
        revealCount = -1;
        revealAccum = 0;
        geometryDirty = true;
    }

    bool isRevealing() const { return revealing; }

private:
  bool rebuildGeometry() {
    cachedVertices.clear();
    cachedIndices.clear();

    float renderBaselineBias = baselineBias;
    if (renderBaselineBias == 0.0f) {
      renderBaselineBias = gooner.getTextMaxBearingY(text);
    }

    const float lineHeight = gooner.getLineHeight();
    const char* ptr = text.data();
    const char* end = ptr + text.size();
    float penX = x;
    float penY = y;

    cachedVertices.reserve(text.size() * 4);
    cachedIndices.reserve(text.size() * 6);

    uint32_t prevCodepoint = 0;
    int glyphsShown = 0;
    while (ptr < end) {
      uint32_t codepoint = decodeUtf8Codepoint(ptr, end);
      if (codepoint == '\r') continue;
      if (codepoint == '\n') {
        penX = x;
        penY += lineHeight;
        prevCodepoint = 0;
        continue;
      }

      if (prevCodepoint != 0)
        penX += gooner.getKerning(prevCodepoint, codepoint);

      const auto* glyph = gooner.getGlyph(codepoint);
      if (!glyph || !glyph->loaded) {
          prevCodepoint = codepoint;
          continue;
      }

      if (revealCount < 0 || glyphsShown < revealCount) {
        const uint32_t base = static_cast<uint32_t>(cachedVertices.size());
        float x0 = floorf(penX + glyph->bearing_x + 0.5f);
        float y0 = floorf(penY + renderBaselineBias - glyph->bearing_y + 0.5f);
        float x1 = x0 + glyph->width;
        float y1 = y0 + glyph->height;

        cachedVertices.push_back({x0, y0, glyph->u0, glyph->v0, color});
        cachedVertices.push_back({x1, y0, glyph->u1, glyph->v0, color});
        cachedVertices.push_back({x1, y1, glyph->u1, glyph->v1, color});
        cachedVertices.push_back({x0, y1, glyph->u0, glyph->v1, color});

        cachedIndices.push_back(base);
        cachedIndices.push_back(base + 2);
        cachedIndices.push_back(base + 1);
        cachedIndices.push_back(base);
        cachedIndices.push_back(base + 3);
        cachedIndices.push_back(base + 2);
      }

      penX += glyph->advance_x;
      prevCodepoint = codepoint;
      glyphsShown++;
    }

    totalGlyphs = glyphsShown;
    if (revealing && revealCount >= totalGlyphs) revealing = false;

    cachedAtlasRevision = gooner.getAtlasRevision();
    cachedBaselineBias = baselineBias;
    geometryDirty = false;
    return true;
  }

  TextGooner &gooner;
  std::string text;
  float x, y;
  uint32_t color;
  std::vector<Vertex> cachedVertices;
  std::vector<uint32_t> cachedIndices;
  uint64_t cachedAtlasRevision = std::numeric_limits<uint64_t>::max();
    float cachedBaselineBias = std::numeric_limits<float>::max();
  bool geometryDirty = true;
  bool glyphsReady = false;

  int revealCount = -1;
  float revealAccum = 0.0f;
  float revealSpeed = 40.0f;
  int totalGlyphs = 0;
  bool revealing = false;

public:
  float baselineBias = 0;
};

class Rectangle : public Skibidi {
    RectGooner &gooner;
    float x, y, w, h;
    uint32_t color;
public:
    Rectangle(RectGooner &gooner, float x, float y, float w, float h, uint32_t color, int32_t zindex)
    : Skibidi(zindex), gooner(gooner), x(x), y(y), w(w), h(h), color(color) {
        setHitbox(x, y, w, h);
    }

    void onResize(int pw, int ph) override {
        if (hasFrac) {
            x = frx * pw; y = fry * ph;
            w = frw * pw; h = frh * ph;
            setHitbox(x, y, w, h);
        }
    }

    void collect(JohnPork &pork) override {
        struct Vertex { float x, y; uint32_t color; };
        Vertex verts[4] = {
            {x, y, color},
            {x + w, y, color},
            {x + w, y + h, color},
            {x, y + h, color},
        };
        uint16_t idxs[6] = {0, 1, 2, 0, 2, 3};

        BatchKey key;
        key.program = gooner.getProgram();
        key.texUniform = BGFX_INVALID_HANDLE;
        key.tex = BGFX_INVALID_HANDLE;
        key.layout = &gooner.getLayout();
        key.state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_ALPHA;

        pork.pushGeometry(key, verts, 4, sizeof(Vertex), idxs, 6);
    }
};

class Image : public Skibidi {
    ImageGooner &gooner;
    bgfx::TextureHandle tex;
    float x, y, w, h;
    uint32_t color;
public:
    Image(ImageGooner &gooner, bgfx::TextureHandle tex, float x, float y, float w, float h, uint32_t color, int32_t zindex)
    : Skibidi(zindex), gooner(gooner), tex(tex), x(x), y(y), w(w), h(h), color(color) {
        setHitbox(x, y, w, h);
    }

    void onResize(int pw, int ph) override {
        if (hasFrac) {
            x = frx * pw; y = fry * ph;
            w = frw * pw; h = frh * ph;
            setHitbox(x, y, w, h);
        }
    }

    void collect(JohnPork &pork) override {
        struct Vertex { float x, y, u, v; uint32_t color; };
        Vertex verts[4] = {
            {x, y, 0, 0, color},
            {x + w, y, 1, 0, color},
            {x + w, y + h, 1, 1, color},
            {x, y + h, 0, 1, color},
        };
        uint16_t idxs[6] = {0, 1, 2, 0, 2, 3};

        BatchKey key;
        key.program = gooner.getProgram();
        key.texUniform = gooner.getSampler();
        key.tex = tex;
        key.layout = &gooner.getLayout();
        key.state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_BLEND_ALPHA;

        pork.pushGeometry(key, verts, 4, sizeof(Vertex), idxs, 6);
    }
};
