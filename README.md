# LibreGecko

**Disclaimer:** This project and its coordinator are not affiliated with Crystal Dynamics, Microsoft or Square Enix. Gex is a registered trademark of Square Enix. No original game assets or code is being distributed through this project.

## What is this?

LibreGecko is an AI-led modern multiplatform port of the PC version of Gex (1995) based on [decompiled code](https://github.com/IceBaronTwinAcc/gex-decomp).

## AI-led?

Entirely vibecoded due to a lack of necessary knowledge to do this manually. However, custom assets like app icons and banners are human-made in Krita and Inkscape.

## Running

You'll need to have the [Windows Release of Gex from GOG](https://www.gog.com/en/game/gex) purchased and installed on your device.

Navigate to the latest release in the Releases section on the right of the page and download the appropriate file for your platform.

Alternatively you could [try the port online](https://icebarontwinacc.github.io/libregecko/) if you use a modern browser that supports WebAssembly.

## Supported platforms

- Windows
- Linux
- MacOS
- Android
- Browsers with WebAssembly support
- Xbox One and Series X|S via Universal Windows Platform
- Sega Dreamcast
- Gamecube, Wii and Wii U in development

## Enhancements

- 64 bit
- Widescreen and ultra widescreen (toggleable)
- True saving + original password import and export
- Options + Pause menus
- Pixel scalers + smoothing for banded gradients (Unavailable on Dreamcast for performance reasons)

## Contributing

I probably won't be accepting pull requests but feel free to report how the game works for you and post issues you find as well as feature requests in Issues.

## Third-Party Material
### Software

| Software | Purpose | License |
| --- | --- | --- |
| [SDL2](https://www.libsdl.org/) | Windowing, audio, and input on most platforms| zlib License |
| [FFmpeg](https://ffmpeg.org/) | Video playback on most platforms | LGPLv2.1-or-later|
| [libmpeg2](https://libmpeg2.sourceforge.net/) | Dreamcast video decoding | GPLv2-or-later |
| [KallistiOS](https://github.com/KallistiOS/KallistiOS) | Dreamcast toolchain | KOS License (BSD-like) |
| [devkitPPC](https://devkitpro.org/wiki/devkitPPC) | Wii toolchain | GPL and component-specific licenses (GCC runtime linking exception) |
| [libogc](https://github.com/devkitPro/libogc) | Nintendo Wii platform services | zlib-style / BSD-2-Clause (component-specific licenses) |
| [ASND](https://github.com/devkitPro/libogc/blob/v3.2.1/gc/asndlib.h) | Wii audio | BSD-3-Clause-style |
| [wiiuse (libogc version)](https://github.com/devkitPro/libogc/blob/v3.2.1/wiiuse/license_libogc.txt) | Wii input| GPLv3 with libogc-specific linking exception |
| [libdvm (libfat-ogc)](https://github.com/devkitPro/libdvm) | Wii FAT storage | Zope Public License 2.1 |
| [FatFs (fatfs-mod)](https://github.com/devkitPro/fatfs-mod) | Wii FAT FS support| ChaN's permissive FatFs license |
| [Emscripten](https://emscripten.org/) | WebAssembly toolchain | MIT / University of Illinois/NCSA Open Source License |
| [libX11](https://www.x.org/) | Native Linux display integration | MIT License |
| Scale2x / EPX adapted from [MMPX](https://jcgt.org/published/0010/02/04/) | Scaling filter | MIT License |
| xBRZ 2x (adapted from DeSmuME / libretro `xbrz-freescale`, with xBR texel mapping from Hyllian) | Scaling filter | GPLv2-or-later (xBR texel mapping: MIT License) |
| `bilateral-2p` (ported from [libretro/slang-shaders](https://github.com/libretro/slang-shaders)) | Debanding filter | GPLv2-or-later |

### Assets

| Asset | Author | Source |
| --- | --- | --- |
| [Gex logo](https://www.steamgriddb.com/logo/165746) | MOAKESY82 | SteamGridDB |
| [TV noise](https://commons.wikimedia.org/wiki/File:TV_noise.jpg) (Public Domain) | Mysid | Wikimedia Commons |

## License

This project is licensed under the [**GNU General Public License v2.0 or later**](COPYING)


