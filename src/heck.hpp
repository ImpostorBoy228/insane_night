#pragma once
// shut up the compiler
// TODO: add 3d models support
#include <SDL3/SDL.h>
#include <SDL3/SDL_properties.h>
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <bx/allocator.h>
#include <bx/error.h>
#include <bimg/decode.h>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <chrono>
#include <cstring>
#include <deque>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include <cmath>
#include <filesystem>
#include <future>
#include <semaphore>
#include <thread>
#include <optional>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <coroutine>
#include <generator>
#include <experimental/simd>
#include "tsfont_wrapper.hpp"
#include "audio_unc.hpp"
#include "stb_image.h"
#include "shaders/vs_text.bin.h"
#include "shaders/fs_text.bin.h"
#include "shaders/vs_rect.bin.h"
#include "shaders/fs_rect.bin.h"
#include "shaders/vs_image.bin.h"
#include "shaders/fs_image.bin.h"

//static bool fuckCpp = true;

#include "render/cacheman.hpp"
#include "render/kino.hpp"
#include "render/johnpork.hpp"
#include "render/tsfont.hpp"
#include "render/skibidi.hpp"
#include "render/gooners.hpp"
#include "render/toilets.hpp"
#include "render/sigma.hpp"
#include "render/amogus.hpp"
#include "render/hell_machina.hpp"
