#define STB_IMAGE_IMPLEMENTATION
#include "heck.hpp"

void Kino::setViewport(uint16_t w, uint16_t h) {
    viewX = 0; viewY = 0; viewW = w; viewH = h;
    dirty = true;
}

void Kino::setOrtho(float left, float right, float bottom, float top) {
    bx::mtxOrtho(ortho, left, right, bottom, top, 0.0f, 1.0f, 0.0f, false);
    useOrtho = true;
    dirty = true;
}

void Kino::begin() {
    if (dirty) {
        bgfx::setViewFrameBuffer(id, fb);
        dirty = false;
    }
    bgfx::setViewRect(id, viewX, viewY, viewW, viewH);
    bgfx::setViewClear(id, clearFlags, clearColor, 1.0f, 0);
    bgfx::touch(id);
    if (useOrtho)
        bgfx::setViewTransform(id, NULL, ortho);
}

Layer& Hell_Machina::addSceneLayer(const char* name) {
    auto &layer = sceneLayers.emplace_back();
    layer.name = name ? name : "";
    layer.visible = true;
    return layer;
}

Layer& Hell_Machina::addUILayer(const char* name) {
    auto &layer = uiLayers.emplace_back();
    layer.name = name ? name : "";
    layer.visible = true;
    return layer;
}

void Hell_Machina::init(const char* title, int w, int h, bgfx::RendererType::Enum renderer) {
    width = w; height = h;
    sigma.emplace(Sigma::skid(title, w, h));
    amogus.emplace(Amogus::rizzing(sigma->getWindow(), w, h, renderer));

    scenePass.id = 0;
    scenePass.fb = BGFX_INVALID_HANDLE;
    scenePass.clearFlags = BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH;
    scenePass.clearColor = 0x000000ff;
    scenePass.setViewport((uint16_t)w, (uint16_t)h);
    scenePass.setOrtho(0, (float)w, (float)h, 0);
    bgfx::setViewMode(scenePass.id, bgfx::ViewMode::Sequential);

    uiPass.id = 1;
    uiPass.fb = BGFX_INVALID_HANDLE;
    uiPass.clearFlags = BGFX_CLEAR_NONE;
    uiPass.clearColor = 0;
    uiPass.setViewport((uint16_t)w, (uint16_t)h);
    uiPass.setOrtho(0, (float)w, (float)h, 0);
    bgfx::setViewMode(uiPass.id, bgfx::ViewMode::Sequential);

    if (!textGooner.init("assets/DejaVuSans.ttf", 32)) {
        const char* fallbacks[] = {
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/dejavu/DejaVuSans.ttf"
        };
        bool loaded = false;
        for (const char* p : fallbacks) {
            if (textGooner.init(p, 32)) {
                loaded = true;
                break;
            }
        }
        if (!loaded) {
            std::fprintf(stderr, "[font] failed to load default font (tried assets/DejaVuSans.ttf and system fallbacks)\n");
        }
    }
    rectGooner.init();
    imageGooner.init();
    audioEngine.init();
}

void Hell_Machina::frame() {
    if (pendingFullscreenChange && sigma) {
        pendingFullscreenChange = false;
        if (sigma->setFullscreen(pendingFullscreenValue)) {
            int fw, fh;
            if (SDL_GetWindowSizeInPixels(sigma->getWindow(), &fw, &fh) && fw > 0 && fh > 0) {
                resize(fw, fh);
            }
        }
    }

    size_t expectedDraws = 0;
    for (const auto &layer : sceneLayers) expectedDraws += layer.items.size();
    for (const auto &layer : uiLayers) expectedDraws += layer.items.size();
    pork.clear();
    pork.reserve(expectedDraws);

    scenePass.begin();
    for (auto &layer : sceneLayers)
      for (auto &item : layer.collect())
        item.collect(pork);
    pork.flush(scenePass.id);

    uiPass.begin();
    for (auto &layer : uiLayers)
      for (auto &item : layer.collect())
        item.collect(pork);
    pork.flush(uiPass.id);

    if (amogus) amogus->frame();
    else bgfx::frame();
}

bool Hell_Machina::handleEvent(const SDL_Event &ev) {
    // Index-based, not range-for: a click callback may addUILayer()
    // (emplace_back), which invalidates std::deque iterators but keeps
    // element references valid, so operator[] stays safe here.
    for (size_t i = 0; i < uiLayers.size(); ++i) {
        if (uiLayers[i].handleEvent(ev)) return true;
    }
    for (size_t i = 0; i < sceneLayers.size(); ++i) {
        if (sceneLayers[i].handleEvent(ev)) return true;
    }
    return false;
}

void Hell_Machina::setFullscreen(bool on) {
    if (!sigma || sigma->isFullscreen() == on) return;

    auto now = std::chrono::steady_clock::now();
    if (lastFullscreenChange.time_since_epoch().count() != 0 &&
        now - lastFullscreenChange < std::chrono::milliseconds(500)) {
        return;
    }

    pendingFullscreenChange = true;
    pendingFullscreenValue = on;
    lastFullscreenChange = now;
}

void Hell_Machina::setVsync(bool on) {
    if (amogus) amogus->setVsync(on);
}

void Hell_Machina::setVolume(float volume) {
    audioEngine.setGlobalVolume(volume);
}

void Hell_Machina::setFrameLimit(int limit) {
    frameLimit = std::max(0, limit);
}

void Hell_Machina::resize(int w, int h) {
    width = w; height = h;
    if (amogus) amogus->resize(w, h);
    scenePass.setViewport((uint16_t)w, (uint16_t)h);
    scenePass.setOrtho(0, (float)w, (float)h, 0);
    uiPass.setViewport((uint16_t)w, (uint16_t)h);
    uiPass.setOrtho(0, (float)w, (float)h, 0);
    for (auto &l : uiLayers) l.onResize(w, h);
    for (auto &l : sceneLayers) l.onResize(w, h);
}
