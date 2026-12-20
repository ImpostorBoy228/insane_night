CC ?= gcc
CXX ?= g++
PKG_CONFIG ?= pkg-config
SUDO ?= sudo
BEAR ?= bear

LUA_VERSION ?= 5.4.8
SOLOUD_VERSION ?= 20200207
LUA_URL ?= https://www.lua.org/ftp/lua-$(LUA_VERSION).tar.gz
SOLOUD_URL ?= https://solhsa.com/soloud/soloud_$(SOLOUD_VERSION)_lite.zip

OPTFLAGS ?= -O2 -DNDEBUG -DBX_CONFIG_DEBUG=0 -flto
CFLAGS ?= -std=c23 $(OPTFLAGS)
CXXFLAGS ?= -std=gnu++26 $(OPTFLAGS)

JOBS ?= $(shell nproc 2>/dev/null || echo 4)

ifeq (,$(strip $(filter -j% j%,$(MAKEFLAGS))$(findstring --jobserver,$(MAKEFLAGS))))
MAKEFLAGS += -j$(JOBS)
endif

SRC_DIR := src
EXT_DIR := external
TESTS_DIR := tests(vibecoded)/cpp
LIB_DIR := $(EXT_DIR)/lib

LUA_DIR := $(EXT_DIR)/lua-$(LUA_VERSION)
SOLOUD_DIR := $(EXT_DIR)/soloud$(SOLOUD_VERSION)
SDL_DIR := $(EXT_DIR)/SDL
SDL_BUILD := $(SDL_DIR)/build
SDL_LIB := $(SDL_BUILD)/libSDL3.so

FREETYPE_CFLAGS := $(shell $(PKG_CONFIG) --cflags freetype2 2>/dev/null)
FREETYPE_LIBS := $(shell $(PKG_CONFIG) --libs freetype2 2>/dev/null)

INCLUDE_DIRS := $(SRC_DIR) \
 $(SRC_DIR)/ligma \
 $(EXT_DIR) \
 $(EXT_DIR)/tsfont \
 $(EXT_DIR)/bgfx/include \
 $(EXT_DIR)/bx/include \
 $(EXT_DIR)/bimg/include \
 $(SDL_DIR)/include \
 $(LUA_DIR)/src \
 $(EXT_DIR)/sol2/include \
 $(SOLOUD_DIR)/include \
 $(SOLOUD_DIR)/src/backend/miniaudio

INC = $(addprefix -I,$(INCLUDE_DIRS)) $(FREETYPE_CFLAGS)

PTHREAD := -lpthread
DL := -ldl
M := -lm

MAIN_OBJS := $(SRC_DIR)/main.cpp.o \
 \
 $(SRC_DIR)/render/kino.cpp.o \
 $(SRC_DIR)/render/hell_machina.cpp.o \
 $(SRC_DIR)/audio_unc.cpp.o \
 $(SRC_DIR)/ligma/ligma.cpp.o \
 $(EXT_DIR)/tsfont/font_handler.c.o

LTO_LINK ?= -flto=$(JOBS)
SDL_RPATH := -Wl,-rpath,$(abspath $(SDL_BUILD))

LDFLAGS = $(LTO_LINK) -L$(LIB_DIR) -Wl,--start-group -lbimg -lbgfx -lbx -llua -lsoloud -Wl,--end-group \
 $(SDL_LIB) \
 $(FREETYPE_LIBS) $(PTHREAD) $(DL) $(M) \
 $(SDL_RPATH)

SHADERS_DIR := src/shaders
BGFX_INC := $(EXT_DIR)/bgfx/src
SHADERC := $(EXT_DIR)/bgfx/tools/bin/linux/shaderc

VS_SOURCES = $(wildcard $(SHADERS_DIR)/vs_*.sc)
FS_SOURCES = $(wildcard $(SHADERS_DIR)/fs_*.sc)
VS_OUTPUTS = $(VS_SOURCES:.sc=.bin.h)
FS_OUTPUTS = $(FS_SOURCES:.sc=.bin.h)
ALL_SHADER_OUTPUTS = $(VS_OUTPUTS) $(FS_OUTPUTS)

.DEFAULT_GOAL := all
.PHONY: FORCE # 😈😈😈
FORCE:

.PHONY: all clean tests deps bgfx sdl shaders clean-shaders rebuild compile_commands.json compdb

all: insane_night

deps:
	$(SUDO) ./install-build-deps.sh
	git submodule sync --recursive
	git submodule update --init --recursive
	mkdir -p $(EXT_DIR)
	curl -fsSL $(LUA_URL) | tar xz -C $(EXT_DIR)
	curl -fsSL $(SOLOUD_URL) -o /tmp/soloud.zip
	unzip -q -o /tmp/soloud.zip -d $(EXT_DIR)
	rm -f /tmp/soloud.zip
	$(MAKE) bgfx sdl

BGFX_BIN ?= $(EXT_DIR)/bgfx/.build/linux64_gcc/bin
BGFX_PROJ ?= $(EXT_DIR)/bgfx/.build/projects/gmake-linux-gcc
BGFX_LIBS := bx bgfx bimg

bgfx:
	@mkdir -p $(LIB_DIR)
	+$(MAKE) -C $(EXT_DIR)/bgfx shaderc
	+$(MAKE) -C $(BGFX_PROJ) config=release64 $(BGFX_LIBS)
	@for l in $(BGFX_LIBS); do cp -f $(BGFX_BIN)/lib$${l}Release.a $(LIB_DIR)/lib$$l.a; done

$(LIB_DIR)/libbx.a $(LIB_DIR)/libbgfx.a $(LIB_DIR)/libbimg.a &:
	+$(MAKE) bgfx

SDL_CMAKE_FLAGS ?= -G Ninja \
 -DCMAKE_BUILD_TYPE=Release \
 -DSDL_SHARED=ON -DSDL_STATIC=OFF \
 -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
 -DSDL_X11=ON -DSDL_WAYLAND=ON

sdl: $(SDL_LIB)

$(SDL_LIB):
	cmake -S $(SDL_DIR) -B $(SDL_BUILD) $(SDL_CMAKE_FLAGS)
	cmake --build $(SDL_BUILD) --parallel $(JOBS)

insane_night: $(MAIN_OBJS) $(LIB_DIR)/liblua.a $(LIB_DIR)/libsoloud.a $(LIB_DIR)/libtsfont.a FORCE | $(LIB_DIR)/libbx.a $(LIB_DIR)/libbgfx.a $(LIB_DIR)/libbimg.a $(SDL_LIB)
	$(CXX) $(CXXFLAGS) $(filter-out FORCE,$^) $(LDFLAGS) -o $@

insane_night_tests: $(TESTS_DIR)/test_logic.cpp.o FORCE | $(SDL_LIB)
	$(CXX) $(CXXFLAGS) $(INC) '$(TESTS_DIR)/test_logic.cpp.o' $(LTO_LINK) $(SDL_LIB) $(SDL_RPATH) $(FREETYPE_LIBS) $(PTHREAD) $(DL) $(M) -o $@

$(SRC_DIR)/main.cpp.o $(SRC_DIR)/render/kino.cpp.o $(SRC_DIR)/render/hell_machina.cpp.o $(TESTS_DIR)/test_logic.cpp.o: $(ALL_SHADER_OUTPUTS)

%.cpp.o: %.cpp FORCE
	$(CXX) $(CXXFLAGS) $(INC) -c '$<' -o '$@'

%.c.o: %.c FORCE
	$(CC) $(CFLAGS) $(INC) -c '$<' -o '$@'

LUA_DEFS := -DLUA_COMPAT_5_3 -DLUA_USE_LINUX
LUA_SRCS = $(filter-out $(LUA_DIR)/src/lua.c $(LUA_DIR)/src/luac.c,$(wildcard $(LUA_DIR)/src/*.c))
LUA_OBJS = $(LUA_SRCS:.c=.o)

$(LUA_OBJS): %.o: %.c
	$(CC) $(CFLAGS) $(LUA_DEFS) -I$(LUA_DIR)/src -c $< -o $@

$(LIB_DIR)/liblua.a: $(LUA_OBJS)
	@mkdir -p $(LIB_DIR)
	ar rcs $@ $^

SOLOUD_DEFS := -I$(SOLOUD_DIR)/include -I$(SOLOUD_DIR)/src/backend/miniaudio -DWITH_MINIAUDIO
SOLOUD_SRCS = $(wildcard $(SOLOUD_DIR)/src/core/*.cpp) \
 $(wildcard $(SOLOUD_DIR)/src/audiosource/wav/*.cpp) \
 $(wildcard $(SOLOUD_DIR)/src/filter/*.cpp) \
 $(SOLOUD_DIR)/src/backend/miniaudio/soloud_miniaudio.cpp \
 $(SOLOUD_DIR)/src/audiosource/wav/stb_vorbis.c
SOLOUD_C_SRCS = $(filter %.c,$(SOLOUD_SRCS))
SOLOUD_CXX_SRCS = $(filter %.cpp,$(SOLOUD_SRCS))
SOLOUD_OBJS = $(SOLOUD_CXX_SRCS:.cpp=.cpp.o) $(SOLOUD_C_SRCS:.c=.c.o)

$(SOLOUD_C_SRCS:.c=.c.o): %.c.o: %.c
	$(CC) $(CFLAGS) $(SOLOUD_DEFS) -c $< -o $@

$(SOLOUD_CXX_SRCS:.cpp=.cpp.o): %.cpp.o: %.cpp
	$(CXX) $(CXXFLAGS) $(SOLOUD_DEFS) -c $< -o $@

$(LIB_DIR)/libsoloud.a: $(SOLOUD_OBJS)
	@mkdir -p $(LIB_DIR)
	ar rcs $@ $^

$(EXT_DIR)/tsfont/font_handler.c.o: $(EXT_DIR)/tsfont/font_handler.c
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(LIB_DIR)/libtsfont.a: $(EXT_DIR)/tsfont/font_handler.c.o
	@mkdir -p $(LIB_DIR)
	ar rcs $@ $^

$(SHADERS_DIR)/vs_%.bin.h: $(SHADERS_DIR)/vs_%.sc $(SHADERS_DIR)/varying.def.sc FORCE
	$(SHADERC) --type vertex --platform vulkan -p spirv -i $(BGFX_INC) -f $< -o $@.tmp --bin2c $(basename $(basename $(@F)))
	cat $@.tmp > $@
	rm -f $@.tmp

$(SHADERS_DIR)/fs_%.bin.h: $(SHADERS_DIR)/fs_%.sc $(SHADERS_DIR)/varying.def.sc FORCE
	$(SHADERC) --type fragment --platform vulkan -p spirv -i $(BGFX_INC) -f $< -o $@.tmp --bin2c $(basename $(basename $(@F)))
	cat $@.tmp > $@
	rm -f $@.tmp

shaders: $(ALL_SHADER_OUTPUTS)

clean-shaders:
	rm -f $(ALL_SHADER_OUTPUTS)

tests: insane_night_tests
	cd tests\(vibecoded\)/ && sh run.sh

clean: clean-shaders
	rm -f $(SRC_DIR)/*.o $(SRC_DIR)/ligma/*.o '$(TESTS_DIR)'/*.o
	find $(LUA_DIR)/src $(SOLOUD_DIR)/src $(EXT_DIR)/tsfont -name '*.o' -delete 2>/dev/null || true
	rm -f insane_night insane_night_tests

compdb:
	@$(MAKE) clean
	$(BEAR) -- $(MAKE) all

rebuild:
	@$(MAKE) clean
	@$(MAKE) all
