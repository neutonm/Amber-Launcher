# Toolchain file for building x86_64 Linux binaries from an aarch64 Linux host (e.g. Raspberry Pi 500).
#
# Typical usage:
#    *) sudo apt install gcc-x86-64-linux-gnu g++-x86-64-linux-gnu
#    *) cmake -B build-x86 -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/toolchain_linux-x86_64.cmake
#
# Optional: export X86_SYSROOT=$HOME/sysroot-amd64 to build against an amd64 sysroot.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_ARCHITECTURE x64 CACHE STRING "NAppGUI target architecture")
set(TOOLCHAIN_PREFIX x86_64-linux-gnu)

# cross compilers to use for C and C++
set(CMAKE_C_COMPILER   ${TOOLCHAIN_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${TOOLCHAIN_PREFIX}-g++)
# (no CMAKE_RC_COMPILER or Fortran needed: windres is Windows-only)

# target environment: sysroot if provided, otherwise the multiarch install
if(DEFINED ENV{X86_SYSROOT})
    set(CMAKE_SYSROOT $ENV{X86_SYSROOT})
    set(CMAKE_FIND_ROOT_PATH $ENV{X86_SYSROOT})
    set(ENV{PKG_CONFIG_SYSROOT_DIR} $ENV{X86_SYSROOT})
    set(ENV{PKG_CONFIG_LIBDIR}
        $ENV{X86_SYSROOT}/usr/lib/${TOOLCHAIN_PREFIX}/pkgconfig:$ENV{X86_SYSROOT}/usr/share/pkgconfig)
else()
    # multiarch (dpkg --add-architecture amd64) layout
    set(CMAKE_FIND_ROOT_PATH /usr/${TOOLCHAIN_PREFIX} /)
    set(CMAKE_IGNORE_PREFIX_PATH /usr/local)
    set(CMAKE_LIBRARY_ARCHITECTURE ${TOOLCHAIN_PREFIX})
    set(ENV{PKG_CONFIG_LIBDIR} /usr/lib/${TOOLCHAIN_PREFIX}/pkgconfig:/usr/share/pkgconfig)
endif()

list(PREPEND CMAKE_FIND_ROOT_PATH "${CMAKE_BINARY_DIR}/_nappgui_install")

# modify default behavior of FIND_XXX() commands
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
