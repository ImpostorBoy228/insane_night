## insane_night - new gen visual novel engine

![screenshot](assets/screenshot1.png)

### Core stuff
- based on bgfx (potentially cross-platform)
- uses C++26 (GNU++26) + GCC/Clang
- lua integration for game logic
- SON for main script (settings/save use JSON)
### Docs
1. `DOCS.md` - actual docs for core C++ and Lua
2. `BUG_REPORT.md` - bug report / known issues
3. `AI_SHIT_DONT_READ.md` - early AI-generated notes (historical)

### How to start out 
> prepare your assets and modify `scripts/vn/script.son`. if you need some advanced features like cut scenes, code it.

### dependencies
1. compiler with C++26 support (GCC 16+ / Clang)
2. cmake 3.20+ and ninja
3. freetype2 (dev headers)
4. sdl3 (dev + pkg-config, pre-release 3.4.0)
5. bgfx/bimg/bx submodules with prebuilt static libs in `external/lib/` (or build via `make bgfx`)
6. tsfont, sol2, nlohmann/json, son (submodules)
7. lua 5.4.8 and soloud 20200207 — fetch via `make deps` (not submodules)
8. stb_image.h (single header)

### build & run
```bash
make deps # install/fetch deps (see Makefile)
make # build ./insane_night
make tests # build tests
./insane_night
```
