# Insane Night — Lua Scripting Documentation

> Real documentation for real developers. Last updated: 2026-12-20.
>
> For C++ engine internals, rendering architecture, and build details, see [DOCS.cpp.md](DOCS.cpp.md).

---

## Table of Contents

1. [Overview](#1-overview)
2. [Lua Bindings Reference](#2-lua-bindings-reference)
3. [Lua Scene Development](#3-lua-scene-development)
4. [Visual Novel System](#4-visual-novel-system)
5. [Settings & Save System](#5-settings--save-system)
6. [Lua Scene Template & Tips](#6-lua-scene-template--tips)

---

## 1. Overview

Insane Night uses **Lua 5.4** (via sol2) for scene management, UI layout, dialogue flow, and game logic. The C++ engine handles rendering, audio, input dispatch, and resource loading; Lua decides what to show and how the game behaves.

Key entry points and scripts:

```
scripts/
├── vn/
│   ├── main.lua        Entry point, scene manager, key routing
│   ├── sscreen.lua     Main menu scene ("menu")
│   ├── game.lua        Visual novel scene ("gay")
│   ├── settings.lua    Settings scene
│   ├── script.son      Dialogue tree (SON format)
│   ├── settings.json   Persisted settings
│   └── state.json      Saved game state
└── libs/
    └── json.lua        Pure Lua JSON encoder/decoder
```

Runtime model:
- C++ calls `scripts/vn/main.lua` at startup.
- `main.lua` registers scenes, loads/applies settings, and switches to the initial scene.
- C++ dispatches input/frame callbacks to Lua (`onKeyDown`, `onResize`, `onFrame`).
- Lua builds UI by creating layers/elements through bound C++ APIs.

---

## 2. Lua Bindings Reference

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

Notes:
- `addTextF/addRectF/addImageF` take **fractional** coordinates (0.0–1.0).
- Absolute C++ methods and clickable-zone helpers exist in C++, but are **not currently bound to Lua**.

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

## 3. Lua Scene Development

### Creating a New Scene

**1. Create a scene file** (e.g. `scripts/vn/credits.lua`):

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

**2. Load it from `scripts/vn/main.lua`:**

```lua
dofile("scripts/vn/credits.lua")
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

## 4. Visual Novel System

The VN logic lives in `scripts/vn/game.lua`. Dialogue is loaded from `scripts/vn/script.son` (SON format), parsed with `external/son/src/son.lua`.

### Script Format (`scripts/vn/script.son`)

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

- `F2` — load (`scripts/vn/state.json`)
- `F3` — save (`scripts/vn/state.json`)
- `Space` / click — advance dialogue
- `F11` — toggle fullscreen (scene-level handler also updates settings)

When entering the game scene, it tries to load existing save (`initSload()`), otherwise starts from script start.

---

## 5. Settings & Save System

### Settings (`scripts/vn/settings.lua`)

**File:** `scripts/vn/settings.json`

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

### Game Save State (`scripts/vn/game.lua`)

**File:** `scripts/vn/state.json`

```json
{"node":"5","choices":[{"node":"4","choice":"9"}]}
```

**Functions:**
- `ssave()` — saves current node + choice history
- `sload()` — loads state and restores scene
- `initSload()` — auto-load on game scene start (if save exists)

Save/load uses `scripts/libs/json.lua`.

---

## 6. Lua Scene Template & Tips

### Scene Template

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
- **Resize behavior:** the active scene is rebuilt on resize (`main.lua` -> `scrender()`), so scene builders should be safe to rerun.
- **Performance:** avoid unnecessary `layer:clear()`/scene rebuilds outside scene switches/resize; preload assets when possible.
- **Debugging:** Lua callback/runtime errors are printed to stderr by C++. `game.lua` also includes a small profiler (`prof.start/mark/flush`).
