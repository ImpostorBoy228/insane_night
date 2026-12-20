#pragma once


class TextGooner;

class RectGooner {
    bgfx::ProgramHandle program;
    bgfx::VertexLayout layout;
public:
    bool init() {
        bgfx::ShaderHandle vsh = bgfx::createShader(bgfx::makeRef(vs_rect, sizeof(vs_rect)));
        bgfx::ShaderHandle fsh = bgfx::createShader(bgfx::makeRef(fs_rect, sizeof(fs_rect)));
        program = bgfx::createProgram(vsh, fsh, true);

        layout.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
        return true;
    }

    bgfx::ProgramHandle getProgram() const { return program; }
    const bgfx::VertexLayout& getLayout() const { return layout; }

    void destroy() {
        if (bgfx::isValid(program)) bgfx::destroy(program);
    }
};

class ImageGooner {
    bgfx::ProgramHandle program;
    bgfx::UniformHandle s_tex;
    bgfx::VertexLayout layout;
public:
    bool init() {
        bgfx::ShaderHandle vsh = bgfx::createShader(bgfx::makeRef(vs_image, sizeof(vs_image)));
        bgfx::ShaderHandle fsh = bgfx::createShader(bgfx::makeRef(fs_image, sizeof(fs_image)));
        program = bgfx::createProgram(vsh, fsh, true);

        s_tex = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);

        layout.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
        return true;
    }

    bgfx::ProgramHandle getProgram() const { return program; }
    bgfx::UniformHandle getSampler() const { return s_tex; }
    const bgfx::VertexLayout& getLayout() const { return layout; }

    void destroy() {
        if (bgfx::isValid(program)) bgfx::destroy(program);
        if (bgfx::isValid(s_tex)) bgfx::destroy(s_tex);
    }
};

inline uint32_t decodeUtf8Codepoint(const char*& ptr, const char* end) {
  if (ptr >= end) return 0;

  const unsigned char* s = reinterpret_cast<const unsigned char *>(ptr);
  const unsigned char* finish = reinterpret_cast<const unsigned char *>(end);

  if ((s[0] & 0x80u) == 0) {
    ptr += 1;
    return s[0];
  }
  if ((s[0] & 0xE0u) == 0xC0u && s + 1 < finish) {
    uint32_t cp = ((s[0] & 0x1Fu) << 6) | (s[1] & 0x3Fu);
    ptr += 2;
    return cp;
  }
  if ((s[0] & 0xF0u) == 0xE0u && s + 2 < finish) {
    uint32_t cp = ((s[0] & 0x0Fu) << 12) | ((s[1] & 0x3Fu) << 6) | (s[2] & 0x3Fu);
    ptr += 3;
    return cp;
  }
  if ((s[0] & 0xF8u) == 0xF0u && s + 3 < finish) {
    uint32_t cp = ((s[0] & 0x07u) << 18) | ((s[1] & 0x3Fu) << 12) |
        ((s[2] & 0x3Fu) << 6) | (s[3] & 0x3Fu);
    ptr += 4;
    return cp;
  }

  ptr += 1;
  return 0xFFFD;
}

inline void appendUtf8Codepoint(std::string &out, uint32_t codepoint) {
  if (codepoint <= 0x7Fu) {
    out.push_back(static_cast<char>(codepoint));
  } else if (codepoint <= 0x7FFu) {
    out.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
    out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
  } else if (codepoint <= 0xFFFFu) {
    out.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
    out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
    out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
  } else {
    out.push_back(static_cast<char>(0xF0u | (codepoint >> 18)));
    out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
    out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
    out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
  }
}

inline void simdCopyBytes(const uint8_t* src, uint8_t* dst, size_t n) {
  using namespace std::experimental;
  using V = simd<uint8_t>;
  size_t i = 0;
  for (; i + V::size() <= n; i += V::size()) {
    V x(&src[i], element_aligned);
    x.copy_to(&dst[i], element_aligned);
  }
  for (; i < n; ++i) dst[i] = src[i];
}

class TextGooner {
public:
  static constexpr uint32_t INITIAL_ATLAS_SIZE = 512;
  static constexpr uint32_t MAX_ATLAS_SIZE = 2048;
  static constexpr int PADDING = 2;
  float maxBearingY = 0;
  float pixelSize = 0.0f;

  struct GlyphData {
    uint16_t atlasX = 0;
    uint16_t atlasY = 0;
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
    float advance_x = 0.0f;
    float bearing_x = 0.0f, bearing_y = 0.0f;
    float width = 0.0f, height = 0.0f;
    bool loaded = false;
  };

  TextGooner() = default;
  ~TextGooner() { destroy(); }

  TextGooner(const TextGooner &) = delete;
  TextGooner &operator=(const TextGooner &) = delete;

  bool init(const char* fontPath, float pixelSizeValue) {
    destroy();
    atlas = BGFX_INVALID_HANDLE;
    program = BGFX_INVALID_HANDLE;
    s_tex = BGFX_INVALID_HANDLE;
    atlasSize = INITIAL_ATLAS_SIZE;
    atlasCursorX = PADDING;
    atlasCursorY = PADDING;
    atlasRowH = 0;
    atlasRevision = 0;
    maxBearingY = 0;
    pixelSize = pixelSizeValue;
    glyphs.clear();
    atlasPixels.clear();

    if (!fontHandler.loadFromFile(fontPath, pixelSizeValue)) return false;

    bgfx::ShaderHandle vsh = bgfx::createShader(bgfx::makeRef(vs_text, sizeof(vs_text)));
    bgfx::ShaderHandle fsh = bgfx::createShader(bgfx::makeRef(fs_text, sizeof(fs_text)));
    program = bgfx::createProgram(vsh, fsh, true);

    s_tex = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);

    layout.begin()
      .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
      .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
      .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
      .end();

    return createAtlas(INITIAL_ATLAS_SIZE);
  }

  bool ensureGlyphs(std::string_view text) {
    if (!fontHandler.isValid()) return false;

    std::vector<uint32_t> missing;
    seenGlyphs.clear();
    const char* ptr = text.data();
    const char* end = ptr + text.size();
    while (ptr < end) {
      uint32_t codepoint = decodeUtf8Codepoint(ptr, end);
      if (codepoint == '\n' || codepoint == '\r') continue;
      if (seenGlyphs.insert(codepoint).second && glyphs.find(codepoint) == glyphs.end()) {
        missing.push_back(codepoint);
      }
    }

    if (missing.empty()) return true;
    return appendGlyphs(missing);
  }

  const bgfx::VertexLayout& getLayout() const { return layout; }
  const GlyphData* getGlyph(uint32_t codepoint) const {
    auto it = glyphs.find(codepoint);
    return it == glyphs.end() ? nullptr : &it->second;
  }
  float measureText(std::string_view text) const {
    return fontHandler.measureText(text.data(), static_cast<unsigned long>(text.size()));
  }
  float getLineHeight() const {
    if (pixelSize > 0.0f) return pixelSize * 1.35f;
    if (maxBearingY > 0.0f) return maxBearingY * 1.35f;
    return 24.0f;
  }
  float getTextMaxBearingY(std::string_view text) const {
    float textMaxBearingY = 0.0f;
    const char* ptr = text.data();
    const char* end = ptr + text.size();
    while (ptr < end) {
      uint32_t codepoint = decodeUtf8Codepoint(ptr, end);
      if (codepoint == '\n' || codepoint == '\r') continue;
      const auto* glyph = getGlyph(codepoint);
      if (glyph && glyph->loaded && glyph->bearing_y > textMaxBearingY) {
        textMaxBearingY = glyph->bearing_y;
      }
    }
    return textMaxBearingY;
  }
  bgfx::TextureHandle getAtlas() const { return atlas; }
  bgfx::ProgramHandle getProgram() const { return program; }
  bgfx::UniformHandle getSampler() const { return s_tex; }
  uint64_t getAtlasRevision() const { return atlasRevision; }

  void destroy() {
    if (bgfx::isValid(atlas)) bgfx::destroy(atlas);
    if (bgfx::isValid(program)) bgfx::destroy(program);
    if (bgfx::isValid(s_tex)) bgfx::destroy(s_tex);
    atlas = BGFX_INVALID_HANDLE;
    program = BGFX_INVALID_HANDLE;
    s_tex = BGFX_INVALID_HANDLE;
    fontHandler.destroy();
    glyphs.clear();
    atlasPixels.clear();
    atlasSize = INITIAL_ATLAS_SIZE;
    atlasCursorX = PADDING;
    atlasCursorY = PADDING;
    atlasRowH = 0;
    atlasRevision = 0;
    maxBearingY = 0;
    pixelSize = 0.0f;
  }
  float getKerning(uint32_t prevCodepoint, uint32_t codepoint) const {
    return fontHandler.getKerning(prevCodepoint, codepoint);
  }

private:
  void updateGlyphUvs() {
    if (atlasSize == 0) return;

    const float invAtlasSize = 1.0f / static_cast<float>(atlasSize);
    for (auto &[codepoint, glyph] : glyphs) {
      (void)codepoint;
      if (!glyph.loaded || glyph.width <= 0.0f || glyph.height <= 0.0f) {
        glyph.u0 = 0.0f;
        glyph.v0 = 0.0f;
        glyph.u1 = 0.0f;
        glyph.v1 = 0.0f;
        continue;
      }

      glyph.u0 = static_cast<float>(glyph.atlasX) * invAtlasSize;
      glyph.v0 = static_cast<float>(glyph.atlasY) * invAtlasSize;
      glyph.u1 = static_cast<float>(glyph.atlasX + static_cast<uint16_t>(glyph.width)) * invAtlasSize;
      glyph.v1 = static_cast<float>(glyph.atlasY + static_cast<uint16_t>(glyph.height)) * invAtlasSize;
    }
  }

  bool uploadFullAtlas() {
    if (!bgfx::isValid(atlas) || atlasPixels.empty()) return false;

    const bgfx::Memory* mem = bgfx::copy(atlasPixels.data(), static_cast<uint32_t>(atlasPixels.size()));
    bgfx::updateTexture2D(atlas, 0, 0, 0, 0, static_cast<uint16_t>(atlasSize),
        static_cast<uint16_t>(atlasSize), mem, static_cast<uint16_t>(atlasSize));
    return true;
  }

  bool uploadAtlasRegion(uint32_t minX, uint32_t minY, uint32_t maxX, uint32_t maxY) {
    if (!bgfx::isValid(atlas) || minX >= maxX || minY >= maxY) return true;

    const uint32_t width = maxX - minX;
    const uint32_t height = maxY - minY;
    const bgfx::Memory* mem = bgfx::alloc(static_cast<uint32_t>(width * height));
    for (uint32_t row = 0; row < height; ++row) {
      simdCopyBytes(atlasPixels.data() + (minY + row) * atlasSize + minX,
                    mem->data + row * width,
                    static_cast<size_t>(width));
    }

    bgfx::updateTexture2D(atlas, 0, 0, static_cast<uint16_t>(minX), static_cast<uint16_t>(minY),
        static_cast<uint16_t>(width), static_cast<uint16_t>(height),
        mem, static_cast<uint16_t>(width));
    return true;
  }

  bool recreateAtlasTexture(uint32_t newSize) {
    bgfx::TextureHandle newAtlas = bgfx::createTexture2D(
        static_cast<uint16_t>(newSize), static_cast<uint16_t>(newSize), false, 1,
        bgfx::TextureFormat::R8);
    if (!bgfx::isValid(newAtlas)) return false;

    if (bgfx::isValid(atlas)) bgfx::destroy(atlas);
    atlas = newAtlas;
    atlasSize = newSize;
    updateGlyphUvs();
    ++atlasRevision;
    return uploadFullAtlas();
  }

  bool createAtlas(uint32_t size) {
    atlasPixels.assign(size * size, 0);
    atlasCursorX = PADDING;
    atlasCursorY = PADDING;
    atlasRowH = 0;
    return recreateAtlasTexture(size);
  }

  bool growAtlasToFit(int glyphWidth, int glyphHeight) {
    uint32_t newSize = atlasSize;
    while (true) {
      if (newSize >= MAX_ATLAS_SIZE) return false;
      newSize = std::min(newSize * 2, MAX_ATLAS_SIZE);

      int testY = atlasCursorY;
      if (atlasCursorX + glyphWidth + PADDING > static_cast<int>(newSize)) {
        testY += atlasRowH + PADDING;
      }
      if (testY + glyphHeight + PADDING <= static_cast<int>(newSize)) break;
    }

    std::vector<uint8_t> newPixels(newSize * newSize, 0);
    for (uint32_t row = 0; row < atlasSize; ++row) {
      simdCopyBytes(atlasPixels.data() + row * atlasSize,
                    newPixels.data() + row * newSize,
                    static_cast<size_t>(atlasSize));
    }

    atlasPixels.swap(newPixels);
    return recreateAtlasTexture(newSize);
  }

  bool ensureSpace(int glyphWidth, int glyphHeight) {
    if (glyphWidth <= 0 || glyphHeight <= 0) return true;

    while (true) {
      if (atlasCursorX + glyphWidth + PADDING > static_cast<int>(atlasSize)) {
        atlasCursorX = PADDING;
        atlasCursorY += atlasRowH + PADDING;
        atlasRowH = 0;
      }

      if (atlasCursorY + glyphHeight + PADDING <= static_cast<int>(atlasSize)) {
        return true;
      }

      if (!growAtlasToFit(glyphWidth, glyphHeight)) return false;
    }
  }

  bool appendGlyphs(const std::vector<uint32_t> &requestedGlyphs) {
    std::vector<uint32_t> uniqueGlyphs;
    uniqueGlyphs.reserve(requestedGlyphs.size());
    std::unordered_set<uint32_t> seen;
    for (uint32_t codepoint : requestedGlyphs) {
      if (glyphs.find(codepoint) != glyphs.end()) continue;
      if (seen.insert(codepoint).second) uniqueGlyphs.push_back(codepoint);
    }
    if (uniqueGlyphs.empty()) return true;

    std::string utf8;
    utf8.reserve(uniqueGlyphs.size() * 4);
    for (uint32_t codepoint : uniqueGlyphs) appendUtf8Codepoint(utf8, codepoint);

    TsFontHandler::GlyphRun run = fontHandler.rasterize(
        utf8.c_str(), static_cast<unsigned long>(utf8.size()), static_cast<int>(uniqueGlyphs.size()));
    if (run.count <= 0) return false;

    uint32_t dirtyMinX = atlasSize;
    uint32_t dirtyMinY = atlasSize;
    uint32_t dirtyMaxX = 0;
    uint32_t dirtyMaxY = 0;
    bool hasDirtyPixels = false;

    const int savedCursorX = atlasCursorX;
    const int savedCursorY = atlasCursorY;
    const int savedRowH = atlasRowH;
    const float savedMaxBearingY = maxBearingY;

    for (int i = 0; i < run.count; ++i) {
      const auto &info = run.infos[i];
      GlyphData glyph;
      glyph.advance_x = info.adv_x;
      glyph.bearing_x = info.br_x;
      glyph.bearing_y = info.br_y;
      glyph.width = static_cast<float>(info.bm_width);
      glyph.height = static_cast<float>(info.bm_rows);
      glyph.loaded = true;

      if (info.br_y > maxBearingY) maxBearingY = info.br_y;

      if (info.bm_width > 0 && info.bm_rows > 0) {
        if (!ensureSpace(info.bm_width, info.bm_rows)) {
          atlasCursorX = savedCursorX;
          atlasCursorY = savedCursorY;
          atlasRowH = savedRowH;
          maxBearingY = savedMaxBearingY;
          for (int k = 0; k < run.count; ++k)
            glyphs.erase(run.infos[k].codepoint);
          return false;
        }

        glyph.atlasX = static_cast<uint16_t>(atlasCursorX);
        glyph.atlasY = static_cast<uint16_t>(atlasCursorY);

        for (int row = 0; row < info.bm_rows; ++row) {
          const uint8_t* srcRow = run.bitmap.data() + info.bm_offset + row * info.bm_pitch;
          uint8_t* dstRow = atlasPixels.data() + (atlasCursorY + row) * atlasSize + atlasCursorX;
          simdCopyBytes(srcRow, dstRow, static_cast<size_t>(info.bm_width));
        }

        dirtyMinX = std::min(dirtyMinX, static_cast<uint32_t>(glyph.atlasX));
        dirtyMinY = std::min(dirtyMinY, static_cast<uint32_t>(glyph.atlasY));
        dirtyMaxX = std::max(dirtyMaxX, static_cast<uint32_t>(glyph.atlasX) + static_cast<uint32_t>(info.bm_width));
        dirtyMaxY = std::max(dirtyMaxY, static_cast<uint32_t>(glyph.atlasY) + static_cast<uint32_t>(info.bm_rows));
        hasDirtyPixels = true;

        atlasCursorX += info.bm_width + PADDING;
        atlasRowH = std::max(atlasRowH, info.bm_rows);
      }

      glyphs[info.codepoint] = glyph;
    }

    updateGlyphUvs();
    if (hasDirtyPixels) {
      return uploadAtlasRegion(dirtyMinX, dirtyMinY, dirtyMaxX, dirtyMaxY);
    }
    return true;
  }

  TsFontHandler fontHandler;
  std::unordered_set<uint32_t> seenGlyphs;
  bgfx::TextureHandle atlas = BGFX_INVALID_HANDLE;
  bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;
  bgfx::UniformHandle s_tex = BGFX_INVALID_HANDLE;
  bgfx::VertexLayout layout;
  std::unordered_map<uint32_t, GlyphData> glyphs;
  std::vector<uint8_t> atlasPixels;
  uint32_t atlasSize = INITIAL_ATLAS_SIZE;
  int atlasCursorX = PADDING;
  int atlasCursorY = PADDING;
  int atlasRowH = 0;
  uint64_t atlasRevision = 0;
};
