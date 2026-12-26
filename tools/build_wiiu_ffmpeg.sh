#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
source_dir=$(CDPATH= cd -- "${1:?Usage: sh tools/build_wiiu_ffmpeg.sh /path/to/FFmpeg-7.1.1}" && pwd)
devkitpro=${DEVKITPRO:-/opt/devkitpro}
build="$root/build/wiiu/ffmpeg-build"
prefix="$root/build/wiiu/ffmpeg-install"
mkdir -p "$build"
cd "$build"
DEVKITPRO="$devkitpro" "$source_dir/configure" \
    --prefix="$prefix" --enable-cross-compile --target-os=none --arch=ppc --cpu=750 \
    --cross-prefix="$devkitpro/devkitPPC/bin/powerpc-eabi-" \
    --disable-everything --disable-programs --disable-doc --disable-network --disable-autodetect \
    --disable-asm --disable-inline-asm --disable-altivec --disable-vsx \
    --disable-pthreads --disable-w32threads --disable-os2threads --disable-debug \
    --enable-small --enable-static --disable-shared \
    --enable-avformat --enable-avcodec --enable-avutil --enable-swscale --enable-swresample \
    --enable-protocol=file --enable-demuxer=avi --enable-decoder=indeo3,cinepak,pcm_u8,pcm_s16le \
    --extra-cflags="-O2 -mcpu=750 -meabi -mhard-float -DESPRESSO -D__WIIU__ -D__WUT__ -I$devkitpro/wut/include" \
    --extra-ldflags="-L$devkitpro/wut/lib -specs=$devkitpro/wut/share/wut.specs -lwut -lm"
make -j"${JOBS:-4}"
make install
