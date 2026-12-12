#!/bin/bash
set -e

cd "$(dirname "$0")/.."
build="build-linux86-release"

if [[ -z ${X86_SYSROOT:-} && -d "$HOME/sysroots/trixie-amd64" ]]; then
    export X86_SYSROOT="$HOME/sysroots/trixie-amd64"
fi

# NAppGUI runs its resource compiler on the build host.
host_tools="$build/_nappgui_build/tools/build/Debug/bin"
mkdir -p "$host_tools"
install -m 755 "$(command -v nrc)" "$host_tools/nrc"

export XDG_DATA_HOME="$PWD/$build/share"

cmake -S . -B "$build" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchain_gcc_x86_64.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DAL_AUTOVERSION=OFF \
  -DAL_USE_BUNDLED_LUA=ON \
  -DAL_USE_BUNDLED_NAPPGUI=ON \
  -DAL_STATIC_LINKING=ON

cmake --build "$build" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}"
