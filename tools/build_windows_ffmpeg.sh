#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
source_dir=$(CDPATH= cd -- "${1:?Usage: sh tools/build_windows_ffmpeg.sh /path/to/FFmpeg-7.1.x [desktop|uwp]}" && pwd)
target=${2:-desktop}
msvc_root=${GEX_MSVC_ROOT:-/opt/msvc}
msvc_bin=${MSVC_BIN:-"$msvc_root/bin/x64"}
case "$target" in
    desktop) directory=msvc-x64; runtime=-MT; family= ;;
    uwp) directory=uwp-x64; runtime=-MD; family=-DWINAPI_FAMILY=WINAPI_FAMILY_APP ;;
    *) printf '%s\n' "Expected desktop or uwp target." >&2; exit 1 ;;
esac
build="$root/build/$directory/ffmpeg-build"
prefix="$root/build/$directory/ffmpeg-install"
mkdir -p "$build/tmp"
export TMPDIR="$build/tmp"
export PATH="$msvc_bin:$PATH"
cd "$build"
if [ -f ffbuild/config.mak ]; then
    make clean
fi
"$source_dir/configure" \
    --prefix="$prefix" --enable-cross-compile --target-os=win32 --arch=x86_64 \
    --toolchain=msvc --cc=cl --ld=link --ar=lib \
    --disable-everything --disable-programs --disable-doc --disable-network --disable-autodetect \
    --disable-avdevice --disable-avfilter \
    --disable-asm --disable-inline-asm \
    --disable-pthreads --disable-w32threads --disable-os2threads --disable-debug \
    --enable-small --enable-static --disable-shared \
    --enable-avformat --enable-avcodec --enable-avutil --enable-swscale --enable-swresample \
    --enable-protocol=file --enable-demuxer=avi --enable-decoder=indeo3,cinepak,pcm_u8,pcm_s16le \
    --extra-cflags="$runtime $family -D_WIN32_WINNT=0x0A00 -D_CRT_SECURE_NO_WARNINGS"
make -j"${JOBS:-4}"
make install
