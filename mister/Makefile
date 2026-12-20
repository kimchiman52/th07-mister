# mister/Makefile: th07-portable without cmake, for the host and for the MiSTer (ARM, Pinedra's SDL2).
#   make -f mister/Makefile                  host build: build/host/th07 (system SDL2; SDL2_image/ttf static from DEPS;
#                                            both renderers: GLES 3 (upstream's) and GL1 (ours, fixed function))
#   mister/build-arm.sh DEPS                 the ARM build: build/mister/th07 (sets the variables below; GL1 only)
# Variables: CXX, SDL_CFLAGS, SDL_LIBS, IMGTTF_CFLAGS, IMGTTF_LIBS, OUT, GLES (1 | 0), OPT, EXTRA_CXXFLAGS,
# EXTRA_LDFLAGS.
ROOT := $(patsubst %/mister/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
OUT ?= $(ROOT)/build/host
CXX ?= c++
OPT ?= -O2
GLES ?= 1
SDL_CFLAGS ?= $(shell sdl2-config --cflags)
SDL_LIBS ?= $(shell sdl2-config --libs)
DEPS ?= $(ROOT)/../deps/host
IMGTTF_CFLAGS ?= -I$(DEPS)/include -I$(DEPS)/include/SDL2
IMGTTF_LIBS ?= -L$(DEPS)/lib -lSDL2_image -lSDL2_ttf -lfreetype

SRCS := AnmManager AnmVm AsciiManager BombData BulletManager Chain Controller EclManager EffectManager Ending \
  EnemyEclInstr EnemyManager FieldLock FileSystem GameErrorContext GameManager GameWindow Gui ItemManager MainMenu MidiOutput \
  MusicRoom Player ReplayManager ResultScreen Rng ScreenEffect SoundPlayer Stage Supervisor Tate TextHelper main \
  graphics/Gl1 Lang lang/LangPack lang/MsgPatch lang/TextLayout pbg4/Lzss pbg4/Pbg4Archive pbg4/Pbg4File utils
DEFS := -DNDEBUG
LIBS :=
ifeq ($(GLES),1)
SRCS += graphics/Gles
DEFS += -DTH07_GLES
LIBS += -lGLESv2
else
DEFS += -DTH07_MISTER
endif
OBJS := $(patsubst %,$(OUT)/obj/%.o,$(SRCS))
CXXFLAGS := -std=c++17 $(OPT) -Wall -Wno-unused-parameter $(DEFS) -I$(ROOT)/src -I$(ROOT)/src/pbg4 \
  $(SDL_CFLAGS) $(IMGTTF_CFLAGS) $(EXTRA_CXXFLAGS)

$(OUT)/th07: $(OBJS)
	$(CXX) $(EXTRA_LDFLAGS) -o $@ $(OBJS) $(IMGTTF_LIBS) $(SDL_LIBS) $(LIBS) -lpthread -ldl -lm

$(OUT)/obj/%.o: $(ROOT)/src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -c -o $@ $<

-include $(OBJS:.o=.d)
