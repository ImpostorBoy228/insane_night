#pragma once

struct Kino {
    uint16_t id;
    bgfx::FrameBufferHandle fb;
    uint32_t clearFlags;
    uint32_t clearColor;
    uint16_t viewX = 0, viewY = 0, viewW = 0, viewH = 0;
    bool dirty = true;
    float ortho[16];
    bool useOrtho = false;

    void setViewport(uint16_t w, uint16_t h);
    void setOrtho(float left, float right, float bottom, float top);
    void begin();
};
