#!/bin/sh
# mister/build-arm.sh DEPS [make args]: the game for the MiSTer (armhf, glibc 2.31), build/mister/th07, compiled in the
# pinedra-arm image (gcc 10) with podman, against DEPS/arm from mister/deps-arm.sh. Dynamic: needs the board's libc,
# libstdc++ 6 (gcc 10's or newer), libSDL2-2.0.so.0 and libSDL2_image-2.0.so.0 (Pinedra's runtime, LD_LIBRARY_PATH);
# SDL2_ttf and FreeType are linked in. GL1 renderer only (Pinedra has no GLES); sound through SDL (TH07_MISTER).
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
D=$(cd "$1" && pwd); shift
podman run --rm --userns=keep-id -v "$ROOT:/r" -v "$D:/d" -w /r localhost/pinedra-arm \
  make -f mister/Makefile -j16 OUT=/r/build/mister CXX=arm-linux-gnueabihf-g++ GLES=0 \
    OPT="-O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard" \
    SDL_CFLAGS="-I/d/arm/include -I/d/arm/include/SDL2 -D_REENTRANT" SDL_LIBS="-L/d/arm/lib -lSDL2 -lpthread" \
    IMGTTF_CFLAGS= IMGTTF_LIBS="-L/d/arm/lib -lSDL2_image -l:libSDL2_ttf.a -l:libfreetype.a" "$@"
