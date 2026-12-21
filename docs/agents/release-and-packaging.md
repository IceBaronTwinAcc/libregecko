# Guide: Packaging & Release

Read this when preparing or checking user-facing downloads. A build passing
locally does not prove its package is installable or redistributable.

## Stage the Exact Artifacts

Build from a known revision using the [build guide](../building.md#building).
Stage only named release inputs under `bin/`, not a copy of a build directory.
Record the source revision, toolchain, target, dependencies, and build options
for each artifact.

| Target | Inputs and packaging checks |
| --- | --- |
| Linux / Win32 | Stage `gex` / `Gex.exe` and check runtime dependencies on a clean target. Keep the port executable separate from the user's retail `GEX.exe`. |
| Linux AppImage | Use the [`linux-appimage` preset](../building.md#linux-appimage-x86-64) on the oldest supported Linux baseline; inspect the AppDir and test both normal and no-FUSE startup. |
| macOS | Use the `Gex` executable. If shipping an app bundle, verify bundle metadata, architecture, signing/notarization as applicable, and launch from Finder. |
| Android | Use the Gradle release output; verify ABI coverage, signing, installation, and storage permissions on the target device. |
| Windows / Xbox (UWP) | Stage `Gex.exe`, `uwp/AppxManifest.xml`, and its referenced assets; verify the package publisher matches the signing certificate and test an install on the target. |
| WebAssembly | Stage [both WebAssembly variants](../building.md#hosting-the-web-build) alongside `web/`. Test folder import, persistence, filtered rendering on the threaded build, and the serial fallback. Do not preload retail assets. |
| Dreamcast | `gex_dc.elf` is a build output, not a ready retail-data-free disc image. Verify the intended distribution format separately from any private emulator/hardware test image containing local game files. |

## Release Gates

1. **Check content.** Build without retail files in the build inputs. Inspect
   build and packaging rules for embedded data, and inspect the final package
   contents for retail executables, extracted tables, and game assets. A
   `strings` scan can flag recognizable text but does not establish absence of
   retail data. Check for `TODO_USER_TEXT` before shipping; only the user's
   approved wording belongs in the final build.
2. **Check distribution obligations.** Review the
   [licensing guide](licensing-and-branding.md) and `COPYING`. Inventory the
   exact versions, licenses, and configurations actually shipped or linked,
   including optional FFmpeg. Include applicable license texts, copyright
   notices, and attributions. Make the matching Corresponding Source
   available under an applicable license-compliant distribution method,
   including required patches, build scripts, and dependency source. A tag
   alone is not enough if required inputs are missing. Check any LGPL
   relinking obligations and escalate unresolved licensing questions before
   publishing. Do not edit `README.md` without an explicit request.
3. **Smoke-test the final package.** Install or unpack on a clean target with
   no existing game data. Verify the target's expected missing-data behavior,
   then supply lawful local files via that target's setup flow. Dreamcast has
   no folder picker; use a private test image with local game files. Enter gameplay; exercise input,
   presentation, and enabled audio/FMVs; save, quit, relaunch, and load.
   Keep test data private and out of the staged package.
4. **Record what passed.** Identify the exact artifacts tested and any
   platforms checked only at build time. Do not label an untested package
   as runtime-verified or publish without authorization.
