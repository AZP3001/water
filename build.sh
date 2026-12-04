#!/usr/bin/env bash
# Web build (same as `make emscripten`, without debug info/assertions). Needs emsdk: source emsdk_env.sh first.
set -euo pipefail
cd "$(dirname "$0")"
V=$(sed -n 's/^APP_VER_BUILD = //p' Makefile)
CFLAGS="-O3 -ffast-math -funroll-loops -fno-stack-protector -fno-exceptions -mavx -msimd128 -Wno-unused-command-line-argument"
DEFS="-DAPP_NAME=\"Sandbox\" -DAPP_VER_MAJOR=0 -DAPP_VER_MINOR=12 -DAPP_VER_BUILD=$V"
emcc $CFLAGS $DEFS -o application.js dependencies/src/glad.c src/application.c src/window.c src/simulation.c \
  src/terrainGeneration.c src/camera.c src/globals.c src/render.c \
  -sEXPORTED_RUNTIME_METHODS=cwrap -sTOTAL_MEMORY=536870912 -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_TTF=2 \
  -sUSE_WEBGL2=1 -sFULL_ES3=1 -sMAX_WEBGL_VERSION=2 -sSTACK_SIZE=1048576 \
  --preload-file Resources --preload-file src/shaders
rm -f application.wasm.map application.worker.js
