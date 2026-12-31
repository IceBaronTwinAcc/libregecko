#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
sdk=${GEX_JAGUAR_SDK:-"$root/bin/Jaguar/SDK"}
sdk=$(CDPATH= cd -- "$sdk" && pwd)
jobs=${JOBS:-4}
case "$jobs" in
    ''|*[!0-9]*|0) printf '%s\n' "JOBS must be a positive integer." >&2; exit 1 ;;
esac
newlib_version=4.6.0.20260123
newlib_sha256=6ff27e3bf022666f43f7802255be680eeff722ac181b1725d21e2e8318604ee3
export PATH="$sdk/bin:$PATH" TMPDIR="$sdk/tmp" LC_ALL=C
export CXX="${CXX:-g++} -std=gnu++17"
mkdir -p "$sdk/downloads" "$sdk/build/m68k-jaguar-newlib" "$sdk/logs" "$sdk/tmp"

run_logged() {
    log="$sdk/logs/$1.log"
    shift
    printf 'Building Jaguar runtime: %s\n' "$log"
    if "$@" >"$log" 2>&1; then
        return
    fi
    tail -n 40 "$log" >&2
    exit 1
}

archive="$sdk/downloads/newlib-$newlib_version.tar.gz"
if [ ! -f "$archive" ]; then
    curl --fail --location "https://sourceware.org/pub/newlib/newlib-$newlib_version.tar.gz" -o "$archive"
fi
printf '%s  %s\n' "$newlib_sha256" "$archive" | sha256sum --check
if [ ! -d "$sdk/src/newlib-$newlib_version" ]; then
    tar -xzf "$archive" -C "$sdk/src"
fi
cd "$sdk/build/m68k-jaguar-newlib"
run_logged newlib-configure env CFLAGS_FOR_TARGET="-Os -m68000 -ffunction-sections -fdata-sections" \
    "$sdk/src/newlib-$newlib_version/configure" --target=m68k-jaguar-elf --prefix="$sdk" \
    --disable-multilib --disable-newlib-supplied-syscalls --disable-newlib-multithread \
    --enable-newlib-nano-malloc --enable-newlib-reent-small \
    --disable-newlib-io-float --disable-newlib-atexit-dynamic-alloc
run_logged newlib-build make -j"$jobs" all-target-newlib
run_logged newlib-install make install-target-newlib

mkdir -p "$sdk/build/m68k-jaguar-libstdcxx"
cd "$sdk/build/m68k-jaguar-libstdcxx"
version=$(m68k-jaguar-elf-g++ -dumpfullversion)
run_logged libstdcxx-configure env CC=m68k-jaguar-elf-gcc CXX=m68k-jaguar-elf-g++ \
    CFLAGS="-Os -m68000 -ffunction-sections -fdata-sections" \
    CXXFLAGS="-Os -m68000 -ffunction-sections -fdata-sections -fno-exceptions" \
    "$sdk/src/gcc/libstdc++-v3/configure" \
    --host=m68k-jaguar-elf --target=m68k-jaguar-elf --prefix="$sdk" \
    --with-cross-host="$("$sdk/src/gcc/config.guess")" \
    --with-target-subdir=m68k-jaguar-elf \
    --libdir="$sdk/m68k-jaguar-elf/lib" \
    --with-gxx-include-dir="$sdk/m68k-jaguar-elf/include/c++/$version" \
    --with-newlib --disable-multilib --disable-nls --disable-shared --disable-threads \
    --with-libstdcxx-zoneinfo=no --disable-libstdcxx-time --disable-libstdcxx-backtrace \
    --disable-libstdcxx-pch --disable-libstdcxx-verbose --disable-libstdcxx-filesystem-ts \
    --disable-werror
run_logged libstdcxx-build make -j"$jobs"
run_logged libstdcxx-install make install
printf 'Jaguar newlib %s and libstdc++ installed in %s\n' "$newlib_version" "$sdk"
