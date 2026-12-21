# LibreGecko

## What is this?

LibreGecko is a modern multiplatform port of the PC version of Gex (1995) based on the [decompilation project](https://github.com/IceBaronTwinAcc/gex-decomp).

## Supported platforms

- Windows
- Linux
- MacOS
- Android
- Browsers with WebAssembly support
- Xbox One and Series X|S via Universal Windows Platform
- Sega Dreamcast

## Enchancements

- Widescreen and ultra widescreen (toggleable)
- True saving + original password import and export
- Options + Pause menus
- Pixel scalers + smoothing for banded gradients

## Third-Party Material

### Software

| Software | Purpose | License |
| --- | --- | --- |
| [SDL2](https://www.libsdl.org/) | Windowing, 2D rendering, audio, and input | zlib License |
| [FFmpeg](https://ffmpeg.org/) (`libavformat`, `libavcodec`, `libswscale`, `libswresample`, `libavutil`) | Video playback on most platforms | LGPLv2.1-or-later|
| [libmpeg2](https://libmpeg2.sourceforge.net/) | Video decoding on Sega Dreamcast | GPLv2-or-later |
| [KallistiOS (KOS)](https://github.com/KallistiOS/KallistiOS) | Sega Dreamcast platform SDK and toolchain | KOS License (BSD-like) |
| [Emscripten](https://emscripten.org/) | WebAssembly toolchain | MIT / University of Illinois/NCSA Open Source License |
| [X11 (libX11)](https://www.x.org/) | Native Linux display integration | MIT License |
| Scale2x / EPX adapted from [MMPX](https://jcgt.org/published/0010/02/04/) | Scaling filter | MIT License |
| xBRZ 2x (adapted from DeSmuME / libretro `xbrz-freescale`, with Hyllian's xBR texel mapping) | Scaling filter | GPLv2-or-later (xBR texel mapping: MIT License) |
| `bilateral-2p` (ported from [libretro/slang-shaders](https://github.com/libretro/slang-shaders)) | Debanding filter | GPLv2-or-later |

### Assets

| Asset | Author |
| --- | --- |
| [Gex logo](https://www.steamgriddb.com/logo/165746) | MOAKESY82 (SteamGridDB) |
| [TV noise](https://commons.wikimedia.org/wiki/File:TV_noise.jpg) | Mysid (Wikimedia Commons — Public Domain) |

## License

This project is licensed under the **GNU General Public License v2.0 or later** (`GPL-2.0-or-later`); see [COPYING](COPYING) for the full license text.


