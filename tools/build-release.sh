#!/bin/bash

# Linux x64 uses Debian multiarch development libraries (:amd64).

set -euo pipefail

# sudo apt install mmdebstrap
# export X86_SYSROOT="$HOME/sysroots/trixie-amd64"
# mkdir -p "$HOME/sysroots"

build_package() {
    local target=$1 name="$release-$1"
    local options=()
    if [[ $target == windows-x64 ]]; then
        options+=("-DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain_mingw-w64.cmake" -DAL_STATIC_LINKING=ON)
    elif [[ $target == linux-x64 ]]; then
        options+=("-DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain_gcc_x86_64.cmake")
        local host_tools="$work/$target/_nappgui_build/tools/build/Debug/bin"
        mkdir -p "$host_tools"
        cp "$work/linux-arm64/_nappgui_build/tools/build/Debug/bin/nrc" "$host_tools/"
    else
        options+=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++)
    fi

    XDG_DATA_HOME="$work/$target/share" cmake -S . -B "$work/$target" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DAL_AUTOVERSION=OFF -DAL_USE_BUNDLED_LUA=ON -DAL_USE_BUNDLED_NAPPGUI=ON "${options[@]}"
    cmake --build "$work/$target" --parallel "$CMAKE_BUILD_PARALLEL_LEVEL"
    (
        cd "$work/$target"
        cpack -G ZIP -C Release -B packages -D "CPACK_PACKAGE_FILE_NAME=$name" \
            -D "CPACK_ARCHIVE_ZIP_FILE_NAME=$name"
        local binary=AmberLauncher
        case "$target" in
            linux-arm64) binary=AmberLauncher_arm64 ;;
            windows-x64) binary=AmberLauncher.exe ;;
            windows-arm64) binary=AmberLauncher_arm64.exe ;;
        esac
        unzip -Z1 "packages/$name.zip" > packages/contents
        if grep -Ei '^[^/]+/AmberLauncherGUI[^/]*\.exe$' packages/contents; then
            echo "Unexpected internal target name in $name.zip" >&2
            exit 1
        fi
        grep -Fxq "$name/$binary" packages/contents
        grep -Fxq "$name/${binary%.exe}.ico" packages/contents
        mv "packages/$name.zip" "$work/output/"
        if [[ $target == windows-x64 ]]; then
            cpack -G NSIS -C Release -B packages -D "CPACK_PACKAGE_FILE_NAME=$name-setup"
            mv "packages/$name-setup.exe" "$work/output/"
        fi
        cmake -E remove_directory packages/_CPack_Packages
    )
}

cd "$(dirname "$0")/.."
[[ $(uname -m) == aarch64 ]] || { echo "Run on a 64-bit Raspberry Pi OS host." >&2; exit 1; }
for tool in git unzip cmake cpack ninja clang clang++ x86_64-w64-mingw32-g++ makensis x86_64-linux-gnu-gcc x86_64-linux-gnu-g++ pkg-config; do
    command -v "$tool" >/dev/null || { echo "Missing release tool: $tool" >&2; exit 1; }
done

revision=$(git rev-parse HEAD)
release=AmberLauncher
if tag=$(git describe --tags --abbrev=0 "$revision" 2>/dev/null); then
    release+="-${tag//\//-}"
fi
release_dir="$PWD/release"
destination="$release_dir/$release"
[[ ! -e $destination ]] || { echo "Release already exists: $destination" >&2; exit 1; }

target_pc="${X86_SYSROOT:-}/usr/lib/x86_64-linux-gnu/pkgconfig:${X86_SYSROOT:-}/usr/share/pkgconfig"
PKG_CONFIG_PATH='' PKG_CONFIG_LIBDIR="$target_pc" pkg-config --exists gtk+-3.0 libcurl egl gl readline || {
    echo "Install the amd64 development packages for GTK3, curl, EGL, OpenGL and readline." >&2
    exit 1
}

mkdir -p "$release_dir"
work=$(mktemp -d "$release_dir/.work-XXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/output"
git archive --format=zip --prefix="$release/" -o "$work/output/$release-source.zip" "$revision"
unzip -q "$work/output/$release-source.zip" -d "$work"
cd "$work/$release"
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}

build_package windows-x64
build_package linux-arm64
PKG_CONFIG_PATH='' PKG_CONFIG_LIBDIR="$target_pc" build_package linux-x64

mv -T "$work/output" "$destination"
echo "Release files: $destination"
