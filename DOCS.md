# Insane Night — Developer Documentation

> Real documentation for real developers. Last updated: 2026-12-20.

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [Architecture](#2-architecture)
3. [Engine Initialization & Main Loop](#3-engine-initialization--main-loop)
4. [Gooner System: Adding New Renderers](#4-gooner-system-adding-new-renderers)
5. [Skibidi System: Adding New UI Elements](#5-skibidi-system-adding-new-ui-elements)
6. [Layer System](#6-layer-system)
7. [Texture & Resource Management](#7-texture--resource-management)
8. [Audio System](#8-audio-system)
9. [Lua Bindings Reference](#9-lua-bindings-reference)
10. [Lua Scene Development](#10-lua-scene-development)
11. [Visual Novel System](#11-visual-novel-system)
12. [Settings & Save System](#12-settings--save-system)
13. [Build System & Asset Pipeline](#13-build-system--asset-pipeline)
14. [Best Practices & Patterns](#14-best-practices--patterns)

---

## 1. Project Overview

**Insane Night** is a 2D visual novel engine written in C++ (gnu++26) with Lua 5.4 scripting. It renders via bgfx (Vulkan renderer selected in `main.cpp`), uses SDL3 for windowing/input, SoLoud for audio, and FreeType2 via tsfont for font rendering.

```
Language    C++ (gnu++26), Lua 5.4, GLSL/bgfx shaders (.sc)
Build       Make + Ninja/CMake deps, GCC/Clang
Rendering   bgfx + bimg + bx + stb_image
Windowing   SDL3 (pre-release 3.4.0)
Audio       SoLoud (miniaudio backend)
Fonts       tsfont (FreeType2 wrapper) + FreeType2
Scripting   sol2 (C++→Lua binding)
Data        SON (dialogue script), JSON (settings/save), nlohmann/json (C++) + rxi/json.lua (Lua)
```

### Source Layout

```
src/
├── main.cpp                  Entry point, game loop
├── heck.hpp                  Monolithic engine header
├── heck.cpp                  Engine implementation + STB_IMAGE_IMPLEMENTATION
├── audio_unc.hpp/cpp         SoLoud audio wrapper
├── tsfont_wrapper.hpp        C++ wrapper for tsfont C API
├── ligma/
│   ├── ligma.hpp/cpp          LigmaEngine — sol2 Lua state wrapper
│   └── bind.hpp              Lua binding registration (all C++→Lua glue)
└── shaders/                  bgfx shader sources + compiled .bin.h
scripts/
├── main.lua                  Entry point, scene manager, key routing
├── sscreen.lua               Main menu scene ("menu")
├── game.lua                  Visual novel scene ("gay")
├── settings.lua              Settings scene
├── script.son                Dialogue tree (SON format)
├── settings.json             Persisted settings
├── state.json                Saved game state
└── libs/json.lua             Pure Lua JSON encoder/decoder
assets/
├── *.png / *.jpg / *.mp3 / *.ttf   Game assets
external/                     Submodules + vendored libs
```

---

## 2. Architecture

The engine uses a **two-layer architecture**:

```
┌──────────────────────────────────────────────────┐
│                    Lua Layer                      │
│  Scene management, UI layout, dialogue logic      │
│  main.lua, sscreen.lua, game.lua, settings.lua    │
│                                                    │
│  Calls C++ functions via sol2 bindings:            │
│  addUILayer, addTextF, loadTexture, etc.           │
└──────────────┬───────────────────────────────────┘
                │ sol2 bindings (src/ligma/bind.hpp)
                ▼
┌──────────────────────────────────────────────────┐
│                   C++ Engine                      │
│  Hell_Machina                                     │
│    ├── Sigma (SDL window)                         │
│    ├── Amogus (bgfx context)                      │
│    ├── CacheMan (texture cache)                   │
│    ├── TextGooner (font atlas + glyph rendering)  │
│    ├── RectGooner (rectangle shader)              │
│    ├── ImageGooner (image shader)                 │
│    ├── AudioEngine (SoLoud audio)                 │
│    ├── JohnPork (batch renderer)                  │
│    ├── sceneLayers / uiLayers (Layer deques)      │
│    └── Kino scenePass + uiPass (render passes)    │
└──────────────────────────────────────────────────┘
```

### Key Design Decisions

- **C++ renders, Lua decides**: Rendering primitives are C++. Layout, logic, and flow control are Lua.
- **Retained elements, batched draw**: Elements are created via `Layer::add<T>()`, stored, and rendered each frame through `collect(JohnPork&)`.
- **Batch rendering**: Draw calls in a frame are batched by shader/texture/state via `JohnPork`, then flushed with transient vertex buffers.
- **Two render passes**: scene layers render first, UI layers overlay on top.
- **Z-sorting**: Items within a layer are sorted by `zindex` ascending (lower = behind).

---

## 3. Engine Initialization & Main Loop

### Startup Sequence (`src/main.cpp`)

```
1. LigmaEngine.Init()           — create sol2 state, open Lua libs
2. Hell_Machina.init(...)       — create SDL window, init bgfx (Vulkan), shaders, audio
3. preloadTextures("assets")    — async decode via std::async, GPU upload on main thread
4. preloadSounds("assets")      — load/cache audio files
5. ligma_bind(lua, engine)      — register Lua globals + usertypes
6. ExecuteFile("scripts/main.lua") — boot Lua (loads scenes, settings, applies settings)
7. Game loop (while engine.gooning)
```

Current init call:

```cpp
engine.init("heck", 1920, 1080, bgfx::RendererType::Vulkan);
```

### Game Loop (`src/main.cpp`)

```
while (engine.gooning):
  1. Calculate dt from steady_clock
  2. SDL_PollEvent → dispatch:
     - QUIT / WINDOW_CLOSE_REQUESTED → gooning = false
     - KEY_DOWN: ESC exits, otherwise calls lua.onKeyDown(key)
     - WINDOW_RESIZED / PIXEL_SIZE_CHANGED → engine.resize() + lua.onResize(w, h)
     - FOCUS_GAINED / RESTORED / EXPOSED → windowActive = true
     - FOCUS_LOST / MINIMIZED → windowActive = false
  3. engine.handleEvent(event)  — hit-test clicks on layers
  4. engine.update(dt)
     if windowActive:
        engine.frame()
     else:
        engine.frame()
        SDL_DelayNS(50ms)        — throttle when inactive/minimized
  5. lua.onFrame(dt)
  6. Frame limiter (if frameLimit > 0):
        coarse SDL_DelayNS + short yield spin-wait to hit deadline
```

### Render Flow (`Hell_Machina::frame()`)

```
1. Handle pending fullscreen change (debounced)
2. pork.clear() + pork.reserve()
3. scenePass.begin() → collect visible scene layers → pork.flush(scenePass.id)
4. uiPass.begin()    → collect visible UI layers    → pork.flush(uiPass.id)
5. bgfx::frame()
```

---

## 4. Gooner System: Adding New Renderers

A "Gooner" is an engine component that owns a bgfx shader program, vertex layout, and optionally sampler uniforms. Gooners are the rendering backends used by Skibidi elements.

### Existing Gooners

| Gooner | Shaders | Vertex Format | Used By | Purpose |
|--------|---------|---------------|---------|---------|
| `RectGooner` | `vs_rect` + `fs_rect` | Position(vec2) + Color0(u8vec4) | `Rectangle` | Solid-color rectangles |
| `ImageGooner` | `vs_image` + `fs_image` | Position(vec2) + TexCoord0(vec2) + Color0(u8vec4) | `Image` | Textured images |
| `TextGooner` | `vs_text` + `fs_text` | Position(vec2) + TexCoord0(vec2) + Color0(u8vec4) | `Text` | Font atlas + glyph quads |

### How to Create a New Gooner

Example: `RoundedRectGooner`.

**1. Write shaders** in `src/shaders/`:

```
src/shaders/vs_rounded.sc
src/shaders/fs_rounded.sc
```

**2. Compile shaders**:

```bash
make shaders
```

This generates `*.bin.h` files.

**3. Create the Gooner class** (in `src/heck.hpp`):

```cpp
class RoundedRectGooner {
    bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout layout;
public:
    bool init() {
        bgfx::ShaderHandle vsh = bgfx::createShader(bgfx::makeRef(vs_rounded, sizeof(vs_rounded)));
        bgfx::ShaderHandle fsh = bgfx::createShader(bgfx::makeRef(fs_rounded, sizeof(fs_rounded)));
        program = bgfx::createProgram(vsh, fsh, true);

        layout.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0,   4, bgfx::AttribType::Uint8, true)
            .end();
        return true;
    }

    bgfx::ProgramHandle getProgram() const { return program; }
    const bgfx::VertexLayout& getLayout() const { return layout; }

    void destroy() {
        if (bgfx::isValid(program)) bgfx::destroy(program);
    }
};
```

**4. Add to `Hell_Machina`** (`src/heck.hpp`):

- add member
- initialize in `init()`
- expose getter
- destroy in shutdown path

**5. Register in Lua bindings** (`src/ligma/bind.hpp`) if Lua needs it:

```cpp
luaState.new_usertype<RoundedRectGooner>("RoundedRectGooner");
luaState.set_function("getRoundedRectGooner", [&]() -> RoundedRectGooner& {
    return engine.getRoundedRectGooner();
});
```

**6. Use from Lua** (only after adding a matching Layer/element API):

```lua
local rr = getRoundedRectGooner()
-- example only; requires corresponding binding + element type
```

---

## 5. Skibidi System: Adding New UI Elements

`Skibidi` is the abstract base class for renderable/clickable UI elements.

### Skibidi Interface (conceptual)

```cpp
class Skibidi {
public:
    Skibidi(std::string_view type, int32_t zindex);
    virtual ~Skibidi();
    virtual void Build() = 0;                 // one-time setup after construction
    virtual void collect(JohnPork& pork) = 0; // emit geometry each frame
    virtual void onResize(int pw, int ph);    // window resize notification
    virtual void update(float dt);            // per-frame update

    int32_t zindex;
    bool visible = true;
    std::function<void()> onClick;
    float hitX, hitY, hitW, hitH;             // hitbox in screen coords

    void setHitbox(float x, float y, float w, float h);
    bool hitTest(float mx, float my) const;

    bool hasFrac = false;
    float frx, fry, frw, frh;
    void setFrac(float rx, float ry, float rw, float rh);
};
```

### How to Create a New Skibidi Subclass

1. Inherit from `Skibidi`.
2. Store references/data needed for rendering.
3. Implement `Build()` (can be empty).
4. Implement `collect(JohnPork&)` to push vertices/indices.
5. Implement `onResize()` if the element supports fractional positioning.
6. Add a `Layer` convenience method.
7. Expose a Lua usertype/method in `bind.hpp` if needed.

Minimal pattern:

```cpp
class RoundedRect : public Skibidi {
    RoundedRectGooner& gooner;
    float x, y, w, h;
    uint32_t color;
public:
    RoundedRect(RoundedRectGooner& gooner, float x, float y, float w, float h, uint32_t color, int32_t zindex)
        : Skibidi("roundedrect", zindex), gooner(gooner), x(x), y(y), w(w), h(h), color(color) {
        setHitbox(x, y, w, h);
    }

    void Build() override {}
    void onResize(int pw, int ph) override {
        if (hasFrac) {
            x = frx * pw; y = fry * ph;
            w = frw * pw; h = frh * ph;
            setHitbox(x, y, w, h);
        }
    }
    void collect(JohnPork& pork) override {
        // pushGeometry(...) with gooner layout/program/state
    }
};
```

### Internal Workings

- **Z-sorting**: items are sorted ascending by `zindex` lazily before collect/hit-test.
- **Hit testing**: on left mouse button down, layers test visible elements in reverse z-order (topmost first). If no element handles it, clickable zones are tested.
- **Fractional positioning**: `setFrac()` stores relative coordinates; `onResize()` recomputes absolute pixel coordinates.

---

## 6. Layer System

Layers are containers for `Skibidi` elements and invisible clickable zones. `Hell_Machina` owns:

- `sceneLayers` (rendered first)
- `uiLayers` (rendered on top)

### C++ Layer API (actual)

```cpp
class Layer {
public:
    bool visible = true;

    void clear();
    void ensureSorted();

    template<typename T, typename... Args>
    requires std::derived_from<T, Skibidi>
    T* add(Args&&... args);

    Text* addText(TextGooner& gooner, const char* text, float x, float y, uint32_t color, int32_t zindex);
    Rectangle* addRectangle(RectGooner& gooner, float x, float y, float w, float h, uint32_t color, int32_t zindex);
    Image* addImage(ImageGooner& gooner, bgfx::TextureHandle tex, float x, float y, float w, float h, uint32_t color, int32_t zindex);

    void addClickable(float x, float y, float w, float h, std::function<void()> cb);
    void addClickableF(float rx, float ry, float rw, float rh, int pw, int ph, std::function<void()> cb);

    void onResize(int pw, int ph);
    void collect(JohnPork& pork);
    bool pickClickHandler(const SDL_Event& ev, std::function<void()>& callback);
    bool handleEvent(const SDL_Event& ev);
    void update(float dt);
};
```

### Lua-exposed Layer API (actual)

The current Lua binding (`src/ligma/bind.hpp`) exposes:

```lua
layer:addTextF(gooner, text, rx, ry, color, zIndex)          -- returns Txt
layer:addRectF(gooner, rx, ry, rw, rh, color, zIndex)        -- returns Rect
layer:addImageF(gooner, texture, rx, ry, rw, rh, color, zIndex) -- returns Img
layer:clear()
layer.visible = true / false
```

Notes:
- `addTextF/addRectF/addImageF` take **fractional** coordinates (0.0–1.0).
- Absolute C++ methods (`addText`, `addRectangle`, `addImage`) and clickable-zone helpers exist in C++, but are **not currently bound to Lua**.
- `addTextF` also computes a baseline bias using the font metrics so text placement is consistent.

### Common Layer Patterns

**Create/get layers from Lua:**

```lua
local ui = addUILayer("my_layer")
local sc = addSceneLayer("my_scene")

local ui2 = getUILayer("my_layer")    -- nil if not found
local sc2 = getSceneLayer("my_scene")
```

**Scene switching pattern (`scripts/main.lua`):**

```lua
function switchTo(name)
    currentSceneName = name
    if currentScene then currentScene.visible = false end

    local layerName = "scene_" .. name
    local ui = getUILayer(layerName)
    if not ui then ui = addUILayer(layerName) end

    ui:clear()
    ui.visible = true
    currentScene = ui

    local fn = scenes[name]
    if fn then fn(ui) end
end
```

On window resize, `main.lua` re-renders the active scene by clearing and calling its scene function again (`scrender()`).

---

## 7. Texture & Resource Management

### CacheMan

Central texture cache. Loads images via stb_image (fast path) or bimg fallback.

```cpp
class CacheMan {
    bgfx::TextureHandle loadTexture(const char* path, int* outW = nullptr, int* outH = nullptr);
    int getWidth(const char* path);
    int getHeight(const char* path);
    void preloadTextures(const std::string& dir);
    void destroy();
};
```

**Load behavior:**
1. Check cache by path; return cached handle if valid.
2. Try `stbi_load` (RGBA8 fast path).
3. Fallback to `bimg::imageParse` + convert to RGBA8.
4. Create bgfx RGBA8 texture and cache it.
5. On failure return `BGFX_INVALID_HANDLE` (`idx == 65535`).

**Preload:** decodes files in parallel with `std::async`, then uploads textures serially on the main thread.

**From Lua:**

```lua
local tex = loadTexture("assets/background.png")
if tex.idx ~= 65535 then
    -- valid texture
end

local w = getImageWidth("assets/background.png")
local h = getImageHeight("assets/background.png")
```

### Batching with JohnPork

`JohnPork` collects geometry from elements and batches draw calls by `BatchKey` fields (program, sampler uniform, texture, layout, state, sampler flags). Different textures/states usually mean different batches.

---

## 8. Audio System

### AudioEngine (`src/audio_unc.hpp/cpp`)

```cpp
class AudioEngine {
    bool init();
    void deinit();
    void setGlobalVolume(float volume); // clamped [0, 1]
    uint32_t playSound(std::string_view path, bool singleInstance = true);
    void stopSound(uint32_t soundId);
    void stopAllSounds();
    void preloadSounds(const std::string& dir);
};
```

**Behavior notes:**
- Sounds are loaded/cached on demand (`.mp3/.wav/.ogg`).
- `singleInstance=true` stops previous instance of the same sound before replaying.
- `playSound` returns a handle (`0` on failure).

**From Lua:**

```lua
local audio = getAudioEngine()
audio:setVolume(0.5)

local id = audio:playSound("assets/pablo_.mp3", true)
audio:stopSound(id)
audio:stopAllSounds()
```

---

## 9. Lua Bindings Reference

This section documents the bindings currently registered in `src/ligma/bind.hpp`.

### Global Functions

| Lua | Signature | Description |
|---|---|---|
| `loadTexture(path)` | `(string) -> TextureHandle` | Load/cache texture (`idx == 65535` = invalid) |
| `getImageWidth(path)` | `(string) -> int` | Cached texture width |
| `getImageHeight(path)` | `(string) -> int` | Cached texture height |
| `getAudioEngine()` | `() -> AudioEngine` | Audio controller |
| `setFullscreen(bool)` | `(bool)` | Toggle fullscreen (deferred apply) |
| `setVsync(bool)` | `(bool)` | Toggle vsync |
| `setVolume(float)` | `(float)` | Master volume (clamped by engine/audio) |
| `setFrameLimit(int)` | `(int)` | FPS limit (`-1` = use VSync mode in Lua logic, `0` = unlimited, `>0` = cap) |
| `addUILayer(name)` | `(string) -> Layer` | Create/add UI layer |
| `addSceneLayer(name)` | `(string) -> Layer` | Create/add scene layer |
| `getUILayer(name)` | `(string) -> Layer?` | Get existing UI layer or `nil` |
| `getSceneLayer(name)` | `(string) -> Layer?` | Get existing scene layer or `nil` |
| `getTextGooner()` | `() -> TextGooner` | Default text renderer/font |
| `getTextGooner(path, size)` | `(string, int) -> TextGooner` | Font renderer for specific font/size |
| `getRectGooner()` | `() -> RectGooner` | Rectangle renderer |
| `getImageGooner()` | `() -> ImageGooner` | Image renderer |
| `setFont(path, size)` | `(string, int)` | Reinitialize default font |
| `getScreenWidth()` | `() -> int` | Current window width (pixels) |
| `getScreenHeight()` | `() -> int` | Current window height (pixels) |
| `fuckOff()` | `()` | Exit game loop (`engine.gooning = false`) |

### Usertypes

#### `TextureHandle`
```lua
tex.idx  -- uint16; 65535 means invalid
```

#### `Layer`
```lua
layer:addTextF(gooner, text, rx, ry, color, zIndex)   -- -> Txt
layer:addRectF(gooner, rx, ry, rw, rh, color, zIndex) -- -> Rect
layer:addImageF(gooner, tex, rx, ry, rw, rh, color, zIndex) -- -> Img
layer:clear()
layer.visible = true / false
```

#### `Rect` (`Rectangle`)
```lua
rect:onClick(function() ... end)
```

#### `Img` (`Image`)
```lua
img:onClick(function() ... end)
```

#### `Txt` (`Text`)
```lua
txt:onClick(function() ... end)
txt:reveal(speed)       -- start typewriter reveal (glyphs/sec)
txt:showAll()           -- reveal all text immediately
txt:isRevealing()       -- boolean
```

#### `TextGooner`
```lua
gooner:measureText(text)  -- pixel width
gooner:getLineHeight()    -- pixel line height
```

#### `AudioEngine`
```lua
audio:playSound(path, singleInstance?)  -- returns handle (0 on fail)
audio:stopSound(handle)
audio:stopAllSounds()
audio:setVolume(0.0..1.0)
```

### Lua Callbacks (called from C++)

```lua
function onKeyDown(key)   -- SDL keycode
function onResize(w, h)   -- window resize
function onFrame(dt)      -- called every frame (dt in seconds)
```

### Color Format

Colors are `uint32` in **ABGR** format (`0xAABBGGRR`).

```lua
0xffffffff  -- white
0xff000000  -- black (opaque)
0xdd101014  -- semi-transparent dark
0x00000000  -- fully transparent
```

---

## 10. Lua Scene Development

### Creating a New Scene

**1. Create a scene file** (e.g. `scripts/credits.lua`):

```lua
---@diagnostic disable: undefined-global, undefined-field
local g = {
    text = getTextGooner(),
    rect = getRectGooner(),
    image = getImageGooner(),
}

register("credits", function(ui)
    setFont("assets/HackRegular-gX84.ttf", 24)

    local bg = loadTexture("assets/background.png")
    if bg.idx ~= 65535 then
        ui:addImageF(g.image, bg, 0, 0, 1, 1, 0xffffffff, -1)
    end

    ui:addTextF(g.text, "Credits", 0.4, 0.2, 0xffffffff, 1)

    local btn = ui:addRectF(g.rect, 0.35, 0.7, 0.3, 0.07, 0xffffffff, 0)
    ui:addTextF(g.text, "Back", 0.4, 0.71, 0xff000000, 1)
    btn:onClick(function()
        switchTo("menu")
    end)
end)
```

**2. Load it from `scripts/main.lua`:**

```lua
dofile("scripts/credits.lua")
```

**3. Switch to it:**

```lua
switchTo("credits")
```

### Scene Lifecycle

1. `register(name, fn)` stores the scene builder function.
2. `switchTo(name)` hides the current layer, gets/creates `scene_<name>` UI layer, clears it, marks visible, then calls `fn(ui)`.
3. During rendering, the layer's visible elements are collected and drawn.
4. On window resize, `main.lua` calls `scrender()` which clears and rebuilds the active scene.
5. Scene-specific key handling is routed by `currentSceneName` in `onKeyDown`.

### Layout & Interaction Notes

- Use fractional coordinates (`add*F`) for responsive layout.
- For click handlers, attach `:onClick(function() ... end)` to returned elements.
- `main.lua` owns global settings/state bootstrapping (`loadSettings()`, `applySettings()`, then `switchTo("menu")`).

---

## 11. Visual Novel System

The VN logic lives in `scripts/game.lua`. Dialogue is loaded from `scripts/script.son` (SON format), parsed with `external/son/src/son.lua`.

### Script Format (`scripts/script.son`)

Current script structure (simplified):

```son
{
    "start": "1"
    "nodes": {
        "1": {
            "bg": "assets/osuback.png"
            "speaker": "Санс"
            "character": "assets/sans.png"
            "character_place": "mid"
            "text": "..."
            "next": "2"
            "sound": "assets/pablo_.mp3"
        }
        "6": {
            "speaker": "???"
            "text": "Внимание вопрос"
            "qu": "Сколько букв в слове ёж"
            "choices": "4,13,9,8"
            "next": "7"
        }
        "7": {
            !"if(chosen(\"6\", \"4\"))": {
                "text": "\"4\" это неудачное число!"
            }
            !"if(not chosen(\"6\", \"4\"))": {
                "text": "Правильно! В слове \"ёж\" всего 3 буквы."
            }
            "next": "1"
        }
    }
}
```

### Supported Node Fields (as used by `game.lua`)

- `text` — dialogue text (supports `\n`)
- `next` — next node id
- `bg` — background image path (persists until changed)
- `speaker` — speaker label
- `character` — character sprite path (`""` can be used to clear)
- `character_place` — `"right"` (default), `"left"`, `"mid"`
- `sound` — sound path (`""` stops current sound; value persists until changed)
- `qu` — question prompt (enables choice mode)
- `choices` — comma-separated string in SON (converted to Lua list)

### Dialogue Behavior

- Text is wrapped using `TextGooner:measureText()` and paginated by available panel height.
- Text reveal uses `txt:reveal(40)`; clicking/Space advances reveal/page/node.
- Choice mode (`qu`) renders a choice overlay and records selected choices in `vn.currentChoices`.
- Conditional branches are evaluated via SON `eval(...)` with a `chosen(nodeId, choice)` helper.

### Save / Load / Controls (in game scene)

- `F2` — load (`scripts/state.json`)
- `F3` — save (`scripts/state.json`)
- `Space` / click — advance dialogue
- `F11` — toggle fullscreen (scene-level handler also updates settings)

When entering the game scene, it tries to load existing save (`initSload()`), otherwise starts from script start.

---

## 12. Settings & Save System

### Settings (`scripts/settings.lua`)

**File:** `scripts/settings.json`

```json
{"fullscreen":false,"volume":1.0,"framelimit":-1}
```

**Globals / functions:**
- `Settings` — global table (`fullscreen`, `volume`, `framelimit`)
- `loadSettings()` — reads and validates settings JSON
- `saveSettings()` — writes settings JSON
- `applySettings()` (defined in `main.lua`) — applies to engine

**Frame limit behavior (current Lua logic):**
- `-1` => VSync on, frame limit `0`
- `0`  => VSync off, unlimited
- `30/60/120` => VSync off, fixed cap

### Game Save State (`scripts/game.lua`)

**File:** `scripts/state.json`

```json
{"node":"5","choices":[{"node":"4","choice":"9"}]}
```

**Functions:**
- `ssave()` — saves current node + choice history
- `sload()` — loads state and restores scene
- `initSload()` — auto-load on game scene start (if save exists)

Save/load uses `scripts/libs/json.lua`.

---

## 13. Build System & Asset Pipeline

### Build Commands (from `Makefile`)

```bash
make           # build (default target: insane_night)
make all       # same as default
make tests     # build test binaries
make shaders   # compile .sc shaders to .bin.h
make deps      # install deps + fetch lua/soloud + build bgfx/sdl
make clean     # remove build artifacts
```

> Note: `OPTFLAGS` defaults to `-O2 -DNDEBUG -DBX_CONFIG_DEBUG=0 -flto` (see `Makefile`). There are no `dev`/`release` make targets in the current Makefile.

### Shader Pipeline

1. Edit/add `src/shaders/vs_*.sc` / `fs_*.sc`.
2. Run `make shaders`.
3. Compiled headers (`*.bin.h`) are included by C++ renderer code.

### Assets

- Put game assets in `assets/`.
- `main.cpp` preloads textures and sounds from `assets` at startup.
- Fonts can be selected in Lua via `setFont(path, size)` or `getTextGooner(path, size)`.

### Dependencies (high level)

- bgfx/bimg/bx (submodules + prebuilt libs in `external/lib/` or built via `make bgfx`)
- SDL3 (submodule, built via `make sdl` / CMake)
- Lua 5.4.8 (downloaded by `make deps`)
- SoLoud (downloaded by `make deps`)
- sol2, nlohmann/json, tsfont, son (in `external/`)
- FreeType2 (system)
- stb_image.h (single header)

---

## 14. Best Practices & Patterns

### Adding a New Renderable Feature (Checklist)

1. Add/extend a Gooner if a new shader/program/layout is needed.
2. Wire it into `Hell_Machina` (member/init/getter/destroy).
3. Add a `Skibidi` subclass implementing `collect()` (and `onResize()` if needed).
4. Add a `Layer` convenience method.
5. Expose Lua bindings in `src/ligma/bind.hpp` (usertype + layer/global functions).
6. Use fractional `*F` APIs for responsive UI when binding to Lua.

### Lua Scene Template

```lua
---@diagnostic disable: undefined-global, undefined-field
local g = {
    text = getTextGooner(),
    rect = getRectGooner(),
    image = getImageGooner(),
    audio = getAudioEngine(),
}

register("my_scene", function(ui)
    setFont("assets/HackRegular-gX84.ttf", 24)

    local bg = loadTexture("assets/background.png")
    if bg.idx ~= 65535 then
        ui:addImageF(g.image, bg, 0, 0, 1, 1, 0xffffffff, -1)
    end

    local btn = ui:addRectF(g.rect, 0.3, 0.3, 0.4, 0.07, 0xffffffff, 0)
    ui:addTextF(g.text, "Click Me", 0.35, 0.31, 0xff000000, 1)
    btn:onClick(function()
        g.audio:playSound("assets/click.mp3", true)
    end)
end)
```

### Practical Notes

- **Lua binding reality check:** if a method is not in `src/ligma/bind.hpp`, it is not available from Lua (even if it exists in C++).
- **Colors:** use ABGR (`0xAABBGGRR`).
- **Resize behavior:** current scene is rebuilt on resize (`main.lua` -> `scrender()`).
- **Performance:** avoid unnecessary `layer:clear()`/scene rebuilds outside scene switches/resize; preload assets; keep draw state changes in mind.
- **Debugging:** Lua callback/runtime errors are printed to stderr by C++ (click/resize/onFrame/script errors). `game.lua` also includes a small profiler (`prof.start/mark/flush`).
