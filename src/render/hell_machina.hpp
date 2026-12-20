#pragma once

struct Layer {
  std::string name;
  bool visible = true;
  std::vector<std::unique_ptr<Skibidi>> items;
  bool sortDirty = false;

  void clear() {
    items.clear();
    sortDirty = false;
  }

  void ensureSorted() {
    if (!sortDirty) return;
    std::sort(items.begin(), items.end(), [](auto &a, auto &b) { return a->zindex < b->zindex; });
    sortDirty = false;
  }

  template<typename T, typename... Args>
  requires std::derived_from<T, Skibidi>
  T* add(Args&&... args) {
    auto obj = std::make_unique<T>(std::forward<Args>(args)...);
    T* raw = obj.get();
    items.push_back(std::move(obj));
    sortDirty = true;
    return raw;
  }

    Text* addText(TextGooner& gooner, const char* text, float x, float y, uint32_t color, int32_t zindex) {
        return add<Text>(gooner, text, x, y, color, zindex);
    }
    Rectangle* addRectangle(RectGooner& gooner, float x, float y, float w, float h, uint32_t color, int32_t zindex) {
        return add<Rectangle>(gooner, x, y, w, h, color, zindex);
    }
    Image* addImage(ImageGooner& gooner, bgfx::TextureHandle tex, float x, float y, float w, float h, uint32_t color, int32_t zindex) {
        return add<Image>(gooner, tex, x, y, w, h, color, zindex);
    }

  void onResize(int pw, int ph) {
    for (auto &item : items) item->onResize(pw, ph);
  }

  std::generator<Skibidi&> collect() {
    if (!visible) co_return;
    ensureSorted();
    for (auto &item : items)
      if (item->visible)
        co_yield *item;
  }

  bool pickClickHandler(const SDL_Event &ev, std::function<void()> &callback) {
    if (!visible) return false;
    if (ev.type != SDL_EVENT_MOUSE_BUTTON_DOWN || ev.button.button != SDL_BUTTON_LEFT) {
      return false;
    }

    float mx = ev.button.x;
    float my = ev.button.y;

    ensureSorted();
    for (int i = (int)items.size() - 1; i >= 0; --i) {
      auto &item = items[i];
      if (item->visible && item->onClick && item->hitTest(mx, my)) {
        callback = item->onClick;
        return true;
      }
    }

    return false;
  }

  bool handleEvent(const SDL_Event &ev) {
    std::function<void()> callback;
    if (!pickClickHandler(ev, callback)) return false;
    callback();
    return true;
  }
  void update(float dt) {
      for (auto &item : items) item->update(dt);
  }
};
// class 3dGooner {
// private:
//
// }
//
// class 3d : Sigma {
//
// }


class Hell_Machina {
    std::optional<Sigma> sigma;
    std::optional<Amogus> amogus;
    Kino scenePass;
    Kino uiPass;
    TextGooner textGooner;
    std::unordered_map<std::string, std::unique_ptr<TextGooner>> textGooners;
    RectGooner rectGooner;
    ImageGooner imageGooner;
    CacheMan cacheMan;
    AudioEngine audioEngine;
    JohnPork pork;
    std::deque<Layer> sceneLayers;
    std::deque<Layer> uiLayers;

    static std::string makeTextGoonerKey(const char* path, int size) {
        return std::string(path ? path : "") + '\n' + std::to_string(size);
    }

public:
    int width = 1280, height = 720;
    bool gooning = true;
    bool windowActive = true;
    int frameLimit = 0;
    std::chrono::steady_clock::time_point lastFullscreenChange{};
    bool pendingFullscreenChange = false;
    bool pendingFullscreenValue = false;

    Hell_Machina() = default;

    void init(const char* title, int w, int h, bgfx::RendererType::Enum renderer);
    void frame();
    void resize(int w, int h);
    bool handleEvent(const SDL_Event &ev);
    void setFullscreen(bool on);
    void setVsync(bool on);
    void setVolume(float volume);
    void setFrameLimit(int limit);
    AudioEngine& getAudioEngine() { return audioEngine; }

    Layer& addSceneLayer(const char* name);
    Layer& addUILayer(const char* name);
    Layer* getSceneLayer(const char* name) {
        for (auto &l : sceneLayers) if (l.name == name) return &l;
        return nullptr;
    }
    Layer* getUILayer(const char* name) {
        for (auto &l : uiLayers) if (l.name == name) return &l;
        return nullptr;
    }
    TextGooner& getTextGooner() { return textGooner; }
    TextGooner& getTextGooner(const char* path, int size) {
        if (!path || *path == '\0' || size <= 0) {
            return textGooner;
        }

        auto key = makeTextGoonerKey(path, size);
        auto it = textGooners.find(key);
        if (it != textGooners.end()) {
            return *it->second;
        }

        auto gooner = std::make_unique<TextGooner>();
        if (!gooner->init(path, (float)size)) {
            throw std::runtime_error(std::string("Failed to load font: ") + path);
        }

        TextGooner &ref = *gooner;
        textGooners.emplace(std::move(key), std::move(gooner));
        return ref;
    }
    void setFont(const char* path, int size) {
        textGooner.init(path, (float)size);
    }
    bgfx::TextureHandle loadTexture(const char* path) {
        return cacheMan.loadTexture(path);
    }
    int getImageWidth(const char* path) { return cacheMan.getWidth(path); }
    int getImageHeight(const char* path) { return cacheMan.getHeight(path); }
    void preloadTextures(const std::string &dir) { cacheMan.preloadTextures(dir); }
    void preloadSounds(const std::string &dir) { audioEngine.preloadSounds(dir); }
    RectGooner& getRectGooner() { return rectGooner; }
    ImageGooner& getImageGooner() { return imageGooner; }
    void update(float dt) {
        for (auto &l : sceneLayers) l.update(dt);
        for (auto &l : uiLayers) l.update(dt);
    }

};
