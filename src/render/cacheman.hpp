#pragma once

inline bgfx::TextureHandle loadTextureUncached(const char* path, int* outW = nullptr, int* outH = nullptr) {
    int w, h, n;
    stbi_uc* data = stbi_load(path, &w, &h, &n, STBI_rgb_alpha);
    if (data) {
        if (outW) *outW = w;
        if (outH) *outH = h;
        auto mem = bgfx::copy(data, (uint32_t)(w * h * 4));
        stbi_image_free(data);
        return bgfx::createTexture2D((uint16_t)w, (uint16_t)h, false, 1,
            bgfx::TextureFormat::RGBA8, 0, mem);
    }

    FILE* fp = std::fopen(path, "rb");
    if (!fp) return BGFX_INVALID_HANDLE;
    std::fseek(fp, 0, SEEK_END);
    long sz = std::ftell(fp);
    if (sz <= 0) { std::fclose(fp); return BGFX_INVALID_HANDLE; }
    auto buf = std::make_unique<uint8_t[]>(sz);
    std::fseek(fp, 0, SEEK_SET);
    if (std::fread(buf.get(), 1, sz, fp) != (size_t)sz) {
        std::fclose(fp); return BGFX_INVALID_HANDLE;
    }
    std::fclose(fp);

    bimg::ImageContainer img;
    bx::Error err;
    if (bimg::imageParse(img, buf.get(), (uint32_t)sz, &err)) {
        if (img.m_format != bimg::TextureFormat::RGBA8) {
            bx::DefaultAllocator alloc;
            auto* conv = bimg::imageConvert(&alloc, bimg::TextureFormat::RGBA8, img);
            if (conv) {
                if (outW) *outW = conv->m_width;
                if (outH) *outH = conv->m_height;
                auto mem = bgfx::copy(conv->m_data, conv->m_size);
                auto tex = bgfx::createTexture2D(
                    conv->m_width, conv->m_height, false, 1,
                    bgfx::TextureFormat::RGBA8, 0, mem);
                bimg::imageFree(conv);
                return tex;
            }
        }
        if (outW) *outW = img.m_width;
        if (outH) *outH = img.m_height;
        auto mem = bgfx::copy(img.m_data, img.m_size);
        auto tex = bgfx::createTexture2D(
            img.m_width, img.m_height, false, 1,
            bgfx::TextureFormat::RGBA8, 0, mem);
        return tex;
    }
    return BGFX_INVALID_HANDLE;
}

struct CachedTexture {
    bgfx::TextureHandle handle;
    int width = 0;
    int height = 0;
};

class CacheMan {
    std::vector<std::string> texturePaths;
    std::unordered_map<std::string, CachedTexture> textures;
public:
    CacheMan() { texturePaths.reserve(64); }
    ~CacheMan() { destroy(); }

    CacheMan(const CacheMan &) = delete;
    CacheMan &operator=(const CacheMan &) = delete;
    CacheMan(CacheMan &&) = delete;
    CacheMan &operator=(CacheMan &&) = delete;

    bgfx::TextureHandle loadTexture(const char* path, int* outW = nullptr, int* outH = nullptr) {
        if (!path || *path == '\0') return BGFX_INVALID_HANDLE;

        auto it = textures.find(path);
        if (it != textures.end() && bgfx::isValid(it->second.handle)) {
            if (outW) *outW = it->second.width;
            if (outH) *outH = it->second.height;
            return it->second.handle;
        }

        CachedTexture ct;
        bgfx::TextureHandle tex = loadTextureUncached(path, &ct.width, &ct.height);
        if (bgfx::isValid(tex)) {
            ct.handle = tex;
            texturePaths.emplace_back(path);
            textures.emplace(texturePaths.back(), ct);
            if (outW) *outW = ct.width;
            if (outH) *outH = ct.height;
        }
        return tex;
    }

    int getWidth(const char* path) {
        if (!path) return 0;
        auto it = textures.find(path);
        if (it != textures.end()) return it->second.width;
        loadTexture(path, nullptr, nullptr);
        it = textures.find(path);
        return it != textures.end() ? it->second.width : 0;
    }

    int getHeight(const char* path) {
        if (!path) return 0;
        auto it = textures.find(path);
        if (it != textures.end()) return it->second.height;
        loadTexture(path, nullptr, nullptr);
        it = textures.find(path);
        return it != textures.end() ? it->second.height : 0;
    }

    void destroy() {
        for (auto &[path, ct] : textures) {
            (void)path;
            if (bgfx::isValid(ct.handle)) {
                bgfx::destroy(ct.handle);
            }
        }
        textures.clear();
        texturePaths.clear();
    }

    void preloadTextures(const std::string &dir) {
        static constexpr const char* exts[] = {".png", ".jpg", ".jpeg", ".tga", ".bmp"};
        std::vector<std::string> files;
        if (!std::filesystem::exists(dir)) return;
        for (auto &entry : std::filesystem::recursive_directory_iterator(dir)) {
            if (!entry.is_regular_file()) continue;
            auto ext = entry.path().extension().string();
            for (auto* e : exts) {
                if (ext == e) { files.push_back(entry.path().string()); break; }
            }
        }

        struct Decoded {
            std::string path;
            int w = 0, h = 0;
            std::vector<uint8_t> pixels;
        };

        const unsigned kMaxThreads =
            std::max(1u, std::min(4u, std::thread::hardware_concurrency()));
        int loaded = 0;

        for (size_t i = 0; i < files.size(); i += kMaxThreads) {
            const size_t chunkEnd = std::min(files.size(), i + kMaxThreads);
            std::vector<std::future<Decoded>> futures;
            futures.reserve(chunkEnd - i);

            for (size_t j = i; j < chunkEnd; ++j) {
                auto &f = files[j];
                futures.push_back(std::async(std::launch::async, [f]() -> Decoded {
                    int w, h, n;
                    stbi_uc* data = stbi_load(f.c_str(), &w, &h, &n, STBI_rgb_alpha);
                    if (!data) return Decoded{f};
                    Decoded d{f, w, h, std::vector<uint8_t>(data, data + (size_t)w * h * 4)};
                    stbi_image_free(data);
                    return d;
                }));
            }

            for (auto &fut : futures) {
                auto d = fut.get();
                if (d.pixels.empty()) continue;
                auto mem = bgfx::copy(d.pixels.data(), (uint32_t)d.pixels.size());
                auto tex = bgfx::createTexture2D((uint16_t)d.w, (uint16_t)d.h, false, 1,
                    bgfx::TextureFormat::RGBA8, 0, mem);
                d.pixels.clear();
                d.pixels.shrink_to_fit();
                if (bgfx::isValid(tex)) {
                    CachedTexture ct{tex, d.w, d.h};
                    texturePaths.emplace_back(d.path);
                    textures.emplace(texturePaths.back(), ct);
                    loaded++;
                }
            }
        }
        printf("preloaded %d textures from %s\n", loaded, dir.c_str());
    }
};
