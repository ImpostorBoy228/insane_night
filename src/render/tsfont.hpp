#pragma once

class Hell_Machina;

class TsFontHandler {
public:
  TsFontHandler() = default;
  ~TsFontHandler() { destroy(); }

  TsFontHandler(const TsFontHandler &) = delete;
  TsFontHandler &operator=(const TsFontHandler &) = delete;
  TsFontHandler(TsFontHandler &&other) noexcept
      : font(other.font), fontBytes(std::move(other.fontBytes)) {
    other.font = nullptr;
  }
  TsFontHandler &operator=(TsFontHandler &&other) noexcept {
    if (this != &other) {
      destroy();
      font = other.font;
      fontBytes = std::move(other.fontBytes);
      other.font = nullptr;
    }
    return *this;
  }

  bool load(const unsigned char* data, unsigned long len, float pixel_size) {
    destroy();
    if (!data || len == 0) return false;
    fontBytes.assign(data, data + len);
    font = font_load(fontBytes.data(), fontBytes.size(), pixel_size);
    if (!font) {
      fontBytes.clear();
      return false;
    }
    return true;
  }

  bool loadFromFile(const char* path, float pixel_size) {
    FILE* fp = std::fopen(path, "rb");
    if (!fp) return false;
    std::fseek(fp, 0, SEEK_END);
    long sz = std::ftell(fp);
    if (sz <= 0) { std::fclose(fp); return false; }
    auto buf = std::make_unique<unsigned char[]>(sz);
    std::fseek(fp, 0, SEEK_SET);
    if (std::fread(buf.get(), 1, sz, fp) != (size_t)sz) { std::fclose(fp); return false; }
    std::fclose(fp);
    return load(buf.get(), static_cast<unsigned long>(sz), pixel_size);
  }

  void destroy() {
    if (font) {
      font_free(font);
      font = nullptr;
    }
    fontBytes.clear();
  }

  float measureText(const char* utf8, unsigned long len) const {
    return font ? cock_measure(font, utf8, len) : 0.0f;
  }

  float getKerning(uint32_t prevCodepoint, uint32_t codepoint) const {
    return font ? cock_kern(font, prevCodepoint, codepoint) : 0.0f;
  }

  struct GlyphRun {
    std::vector<GlyphInfo> infos;
    std::vector<unsigned char> bitmap;
    int count = 0;
  };

  GlyphRun rasterize(const char* utf8, unsigned long len, int max_glyphs = 256) {
    GlyphRun result;
    if (!font || !utf8 || len == 0) return result;
    result.infos.resize(max_glyphs);
    unsigned char* bitmap_ptr = nullptr;
    unsigned long bitmap_size = 0;
    int n = font_fill_glyphs(font, utf8, len, result.infos.data(), max_glyphs,
        &bitmap_ptr, &bitmap_size);
    if (n > 0) {
      result.count = n;
      result.infos.resize(n);
      if (bitmap_ptr && bitmap_size > 0)
        result.bitmap.assign(bitmap_ptr, bitmap_ptr + bitmap_size);
      free_bitmap_buffer(bitmap_ptr);
    } else {
      result.infos.clear();
    }
    return result;
  }

  bool isValid() const { return font != nullptr; }

private:
  void* font = nullptr;
  std::vector<unsigned char> fontBytes;
};
