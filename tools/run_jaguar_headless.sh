#!/bin/sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
emulator=${GEX_BIGPEMU:-"$root/bin/Jaguar/BigPEmu/bigpemu/bigpemu"}
state="$root/bin/Jaguar/BigPEmu"
config=${GEX_BIGPEMU_CONFIG:-"$state/headless.bigpcfg"}
case "$config" in
    /*) ;;
    *) config="$PWD/$config" ;;
esac
if [ ! -f "$emulator" ] || { [ "${emulator##*.}" != exe ] && [ ! -x "$emulator" ]; }; then
    printf 'BigPEmu executable not found: %s\n' "$emulator" >&2
    exit 1
fi
for tool in xvfb-run Xvfb xauth; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        printf 'Missing headless testing tool: %s\n' "$tool" >&2
        exit 1
    fi
done

image=${1:-'*null'}
if [ "$#" -gt 0 ]; then
    shift
fi
case "$image" in
    /*|\**) ;;
    *) image="$PWD/$image" ;;
esac
mkdir -p "$state/headless-runtime" "$state/cache" "$state/tmp"
chmod 700 "$state/headless-runtime"

case "$emulator" in
    *.exe)
        export WINEPREFIX="$state/wine-prefix"
        export WINEDLLOVERRIDES="winewayland.drv=d;winepulse.drv=d;winealsa.drv=d;winemenubuilder.exe=d"
        case "$image" in
            /*) image=$(printf 'Z:%s' "$image" | tr '/' '\\') ;;
        esac
        config=$(printf 'Z:%s' "$config" | tr '/' '\\')
        set -- wine "$emulator" "$image" -localdata -cfgpathabs "$config" \
            -forcewidth 640 -forceheight 480 "$@"
        ;;
    *)
        set -- "$emulator" "$image" -localdata -cfgpathabs "$config" \
            -forcewidth 640 -forceheight 480 "$@"
        ;;
esac

# Xvfb alone does not prevent SDL from connecting to the desktop's Wayland compositor.
exec env -u DISPLAY -u XAUTHORITY -u WAYLAND_DISPLAY -u WAYLAND_SOCKET -u DBUS_SESSION_BUS_ADDRESS \
    SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy GDK_BACKEND=x11 QT_QPA_PLATFORM=xcb \
    XDG_RUNTIME_DIR="$state/headless-runtime" XDG_CACHE_HOME="$state/cache" TMPDIR="$state/tmp" \
    PULSE_SERVER=/dev/null PIPEWIRE_REMOTE=nonexistent \
    xvfb-run -a -s '-screen 0 640x480x24 -nolisten tcp' "$@"
