#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
platform=${1:?Usage: sh tools/build_ogc_sdl2.sh wii|gamecube}
case "$platform" in
    wii|gamecube) ;;
    *) printf '%s\n' "Expected wii or gamecube" >&2; exit 2 ;;
esac
devkitpro=${DEVKITPRO:-/opt/devkitpro}
sources="$root/build/ogc-sdl2-source"
source_dir="$sources/SDL2-2.28.5"
build="$root/build/$platform/sdl2-build"
prefix="$root/build/$platform/sdl2-install"
mkdir -p "$sources"

if [ ! -f "$sources/SDL2-2.28.5.tar.gz" ]; then
    curl -fL https://libsdl.org/release/SDL2-2.28.5.tar.gz -o "$sources/SDL2-2.28.5.tar.gz"
fi
if [ ! -f "$sources/SDL2-2.28.5.patch" ]; then
    curl -fL \
        https://raw.githubusercontent.com/devkitPro/pacman-packages/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/wii/SDL2/SDL2-2.28.5.patch \
        -o "$sources/SDL2-2.28.5.patch"
fi
printf '%s  %s\n' \
    332cb37d0be20cb9541739c61f79bae5a477427d79ae85e352089afdaf6666e4 "$sources/SDL2-2.28.5.tar.gz" \
    605c3065e6848a7f9754229ef675e10f9a5d9f99d8a1f46eea147c85d6e62d94 "$sources/SDL2-2.28.5.patch" |
    sha256sum -c -
if [ ! -d "$source_dir" ]; then
    tar -xzf "$sources/SDL2-2.28.5.tar.gz" -C "$sources"
fi
if [ ! -f "$source_dir/src/joystick/ogc/SDL_sysjoystick.c" ]; then
    (cd "$source_dir" && patch --batch -p1 < "$sources/SDL2-2.28.5.patch")
fi
audio_patch="$root/tools/patches/sdl2-ogc-double-buffer.patch"
if (cd "$source_dir" && patch --batch --dry-run --forward -p1 < "$audio_patch" >/dev/null 2>&1); then
    (cd "$source_dir" && patch --batch --forward -p1 < "$audio_patch")
else
    (cd "$source_dir" && patch --batch --dry-run --reverse -p1 < "$audio_patch")
fi

"$devkitpro/portlibs/$platform/bin/powerpc-eabi-cmake" -S "$source_dir" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_C_FLAGS_RELEASE="-O3 -DNDEBUG -g" \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_TESTS=OFF \
    -DSDL2_DISABLE_SDL2MAIN=ON -DSDL_VIDEO=OFF -DSDL_RENDER=OFF \
    -DSDL_OPENGL=OFF -DSDL_OPENGLES=OFF -DSDL_VULKAN=OFF \
    -DSDL_HAPTIC=OFF -DSDL_SENSOR=OFF -DSDL_POWER=OFF -DSDL_FILESYSTEM=OFF \
    -DSDL_MISC=OFF -DSDL_LOCALE=OFF
cmake --build "$build" --parallel "${JOBS:-4}"
cmake --install "$build"
