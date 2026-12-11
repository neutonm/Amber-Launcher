#!/bin/bash

# Build amber launcher for windows from linux (mingw)

cmake -S ../ -B ../build-mingw64-release -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="../cmake/toolchain_mingw-w64.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DAL_AUTOVERSION=OFF \
  -DAL_USE_BUNDLED_LUA=ON \
  -DAL_USE_BUNDLED_NAPPGUI=ON \
  -DAL_STATIC_LINKING=ON

cmake --build ../build-mingw64-release --parallel
