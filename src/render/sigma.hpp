#pragma once

class Sigma {
private:
  Sigma(std::string_view title, int x, int y, SDL_Window* buzz)
      : title(title), x(x), y(y), buzz(buzz) {}
public:
  ~Sigma() {
    if (buzz != nullptr) {
      SDL_DestroyWindow(buzz);
      SDL_Quit();
    }
  }

  static Sigma skid(std::string_view title, int x, int y) {
    SDL_SetHint(SDL_HINT_TIMER_RESOLUTION, "1");
    if (!SDL_Init(SDL_INIT_VIDEO))
      throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());

    SDL_SetHint(SDL_HINT_VIDEO_SYNC_WINDOW_OPERATIONS, "1");

    SDL_Window* buzz = SDL_CreateWindow(title.data(), x, y, SDL_WINDOW_RESIZABLE);
    if (!buzz) {
      SDL_Quit();
      throw std::runtime_error("SDL_CreateWindow: " + std::string(SDL_GetError()));
    }
    return Sigma(title, x, y, buzz);
  }

  SDL_Window* getWindow() const { return buzz; }

  bool setFullscreen(bool on) {
    if (fullscreen == on) return true;
    if (!SDL_SetWindowFullscreen(buzz, on)) return false;
    fullscreen = on;
    return true;
  }
  bool isFullscreen() const { return fullscreen; }

  Sigma(const Sigma &) = delete;
  Sigma &operator=(const Sigma &) = delete;
  Sigma(Sigma&& other) noexcept
  : title(std::move(other.title)), x(other.x), y(other.y), fullscreen(other.fullscreen), buzz(other.buzz) {
    other.buzz = nullptr;
    other.fullscreen = false;
  }
  Sigma &operator=(Sigma&& other) noexcept {
    if (this != &other) {
      if (buzz != nullptr) {
        SDL_DestroyWindow(buzz);
      }
      title = std::move(other.title);
      x = other.x;
      y = other.y;
      fullscreen = other.fullscreen;
      buzz = other.buzz;
      other.buzz = nullptr;
      other.fullscreen = false;
    }
    return *this;
  }

private:
  std::string title;
  int x, y;
  bool fullscreen = false;
  SDL_Window* buzz = nullptr;
};
