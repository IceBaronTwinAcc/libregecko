#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
sdk=${GEX_JAGUAR_SDK:-"$root/bin/Jaguar/SDK"}
jobs=${JOBS:-4}
case "$jobs" in
    ''|*[!0-9]*|0) printf '%s\n' "JOBS must be a positive integer." >&2; exit 1 ;;
esac
mkdir -p "$sdk"
sdk=$(CDPATH= cd -- "$sdk" && pwd)
mkdir -p "$sdk/src" "$sdk/build" "$sdk/logs" "$sdk/tmp"
export TMPDIR="$sdk/tmp"
export PATH="$sdk/bin:$PATH"
export LC_ALL=C
# Keep the host default pre-C++20 while letting libcody append its C++11 mode.
export CXX="${CXX:-g++} -std=gnu++17"

binutils_revision=279e4129cb1ca843009504f225dbb87f0339f333
gcc_revision=385bf10be63e2c8081321386ac20cb5c77cebefe

fetch_source() {
    destination="$sdk/src/$1"
    repository=$2
    revision=$3
    if [ ! -d "$destination/.git" ]; then
        git init "$destination"
        git -C "$destination" remote add origin "$repository"
    fi
    if [ "$(git -C "$destination" remote get-url origin)" != "$repository" ]; then
        printf 'Unexpected source repository: %s\n' "$destination" >&2
        exit 1
    fi
    git -C "$destination" diff --quiet
    git -C "$destination" diff --cached --quiet
    if ! git -C "$destination" cat-file -e "$revision^{commit}" 2>/dev/null; then
        git -C "$destination" fetch --depth 1 origin "$revision"
    fi
    git -C "$destination" checkout --detach "$revision"
}

run_logged() {
    log="$sdk/logs/$1.log"
    shift
    printf 'Building Jaguar SDK: %s\n' "$log"
    if "$@" >"$log" 2>&1; then
        return
    fi
    tail -n 40 "$log" >&2
    exit 1
}

fetch_source binutils https://github.com/RetroHQ/jrisc-binutils-gdb.git "$binutils_revision"
fetch_source gcc https://github.com/RetroHQ/jrisc-gcc.git "$gcc_revision"

for target in m68k-jaguar-elf jrisc-elf; do
    mkdir -p "$sdk/build/$target-binutils" "$sdk/build/$target-gcc"
    cd "$sdk/build/$target-binutils"
    run_logged "$target-binutils-configure" "$sdk/src/binutils/configure" \
        --target="$target" --prefix="$sdk" \
        --disable-nls --disable-werror --disable-gdb --disable-gdbserver \
        --disable-gprofng --disable-sim --disable-gold --disable-shared
    run_logged "$target-binutils-build" make -j"$jobs"
    run_logged "$target-binutils-install" make install

    cd "$sdk/build/$target-gcc"
    run_logged "$target-gcc-configure" "$sdk/src/gcc/configure" \
        --target="$target" --prefix="$sdk" --enable-languages=c,c++ \
        --without-headers --disable-bootstrap --enable-multilib \
        --disable-nls --disable-shared --disable-threads --disable-werror \
        --disable-libstdcxx --disable-libssp --disable-libquadmath \
        --disable-libgomp --disable-libatomic --disable-libsanitizer \
        --enable-checking=release
    run_logged "$target-gcc-build" make -j"$jobs" all-gcc all-target-libgcc
    run_logged "$target-gcc-install" make install-gcc install-target-libgcc
    "$sdk/bin/$target-gcc" --version | head -n 1
    "$sdk/bin/$target-g++" --version | head -n 1
done

printf 'RetroHQ binutils %s\nRetroHQ GCC %s\n' \
    "$binutils_revision" "$gcc_revision" >"$sdk/versions.txt"
printf 'Jaguar SDK installed in %s\n' "$sdk"
