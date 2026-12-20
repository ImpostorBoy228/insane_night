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

