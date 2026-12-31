#!/bin/sh
# Cross-compiles MiniSharpNX (studio + player) for the RG DS Plus into minisharpNx/build/rgds (run in WSL).
set -e
SR=/opt/rgds-sysroot
ML=/opt/rgds-msnx-libs
mkdir -p $ML
cp "${CONSOLE_LIBCURL:-/mnt/d/Programowanie/RGBdsPlus/tools/console-libs/libcurl.so.4.8.0}" $ML/libcurl.so
cd "$(dirname "$0")/../.."
make -j"$(nproc)" BUILD=build/rgds \
  CC=aarch64-linux-gnu-gcc CXX=aarch64-linux-gnu-g++ \
  SDL_CFLAGS="-isystem $SR/usr/include -isystem $SR/usr/include/aarch64-linux-gnu -I$SR/usr/include/SDL2 -D_REENTRANT" \
  SDL_LIBS="-L$ML -L$SR/usr/lib/aarch64-linux-gnu -lSDL2 -Wl,--allow-shlib-undefined -static-libstdc++ -static-libgcc" \
  "$@"
