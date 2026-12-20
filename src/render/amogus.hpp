#pragma once

class Amogus {
private:
  SDL_Window* buzz = nullptr;
  int x, y;
  bgfx::RendererType::Enum goonerType;
  uint32_t resetFlags = BGFX_RESET_VSYNC;

  Amogus(SDL_Window* buzz, int x, int y, bgfx::RendererType::Enum goonerType)
  : buzz(buzz), x(x), y(y), goonerType(goonerType) {}
public:
  ~Amogus() {if (buzz) bgfx::shutdown();}

  static Amogus rizzing(SDL_Window* buzz, int w, int h, bgfx::RendererType::Enum goonerType) {
      bgfx::PlatformData pld{};
      pld.nwh = nullptr;
      pld.ndt = nullptr;
      pld.context = nullptr;
      pld.backBuffer = nullptr;
      pld.backBufferDS = nullptr;
      pld.type = bgfx::NativeWindowHandleType::Wayland;

      SDL_PropertiesID props = SDL_GetWindowProperties(buzz);
      void* wl_display = SDL_GetPointerProperty(
          props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
      void* wl_surface = SDL_GetPointerProperty(
          props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);

      if (wl_display && wl_surface) {
        pld.ndt = wl_display;
        pld.nwh = wl_surface;
      } else {
        pld.type = bgfx::NativeWindowHandleType::Default;
        void* x11_display = SDL_GetPointerProperty(
            props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
        Sint64 x11_window = SDL_GetNumberProperty(
            props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
        if (x11_display && x11_window != 0) {
          pld.ndt = x11_display;
          pld.nwh = reinterpret_cast<void*>(static_cast<uintptr_t>(x11_window));
        } else {
          throw std::runtime_error("no wayland or x11 props");
        }
      }

      bgfx::Init init;
      init.type = goonerType;
      init.resolution.width = w;
      init.resolution.height = h;
      init.resolution.reset = BGFX_RESET_VSYNC;
      init.platformData = pld;

      if (!bgfx::init(init))
        throw std::runtime_error("bgfx::init edged");

      bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000ff, 1.0f, 0);
      bgfx::setViewRect(0, 0, 0, w, h);

      return Amogus(buzz, w, h, goonerType);
  }

  void frame() {bgfx::touch(0); bgfx::frame();}
  void resize(int w, int h) {
    bgfx::reset(w, h, resetFlags);
    bgfx::setViewRect(0, 0, 0, (uint16_t)w, (uint16_t)h);
    x = w;
    y = h;
  }

  void setVsync(bool on) {
    uint32_t newResetFlags = on ? (resetFlags | BGFX_RESET_VSYNC)
        : (resetFlags & ~BGFX_RESET_VSYNC);
    if (newResetFlags == resetFlags) return;
    resetFlags = newResetFlags;
    bgfx::reset(x, y, resetFlags);
    bgfx::setViewRect(0, 0, 0, (uint16_t)x, (uint16_t)y);
  }

  Amogus(const Amogus&) = delete;
  Amogus& operator=(const Amogus&) = delete;

  Amogus(Amogus&& other) noexcept
  : buzz(other.buzz), x(other.x), y(other.y), goonerType(other.goonerType), resetFlags(other.resetFlags) {
      other.buzz = nullptr;
  }

  Amogus& operator=(Amogus&& other) noexcept {
    if (this != &other) {
      buzz = other.buzz;
      x = other.x;
      y = other.y;
      goonerType = other.goonerType;
      resetFlags = other.resetFlags;
      other.buzz = nullptr;
    }
    return *this;
  }
};
