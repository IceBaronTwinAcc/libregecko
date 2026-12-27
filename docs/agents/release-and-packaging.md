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
| Linux / Windows | Stage `gex` / `Gex.exe` and check runtime dependencies on a clean target. MSVC desktop uses static SDL2/CRT; keep the port executable separate from the user's retail `GEX.exe`. |
| Linux AppImage | Use the [`linux-appimage` preset](../building.md#linux-appimage-x86-64) on the oldest supported Linux baseline; inspect the AppDir and test both normal and no-FUSE startup. |
| macOS | Use the `Gex` executable. If shipping an app bundle, verify bundle metadata, architecture, signing/notarization as applicable, and launch from Finder. |
| Android | Use the Gradle release output; verify ABI coverage, signing, installation, and storage permissions on the target device. |
| Windows / Xbox (UWP) | Stage `Gex.exe`, `Gex.winmd`, `uwp/AppxManifest.xml`, and its referenced assets. Deploy the Microsoft.VCLibs.140.00 x64 framework (14.0.33519.0 or newer), not ordinary desktop CRT DLLs. Preserve identity/publisher and test a signed install on Windows/Xbox. |
| WebAssembly | Stage [both WebAssembly variants](../building.md#hosting-the-web-build) alongside `web/`. Test folder import, persistence, filtered rendering on the threaded build, and the serial fallback. Do not preload retail assets. |
| Dreamcast | `gex_dc.elf` is a build output, not a ready retail-data-free disc image. Verify the intended distribution format separately from any private emulator/hardware test image containing local game files. |
| Native Wii U | Use `bin/WiiU/<configuration>/Gex.wuhb` for Aroma. Keep the raw ELF/RPX under `build/wiiu`; retail assets stay separate on the user's SD card. |

## Release Gates

1. **Check content.** Build without retail files in the build inputs. Inspect
   build and packaging rules for embedded data, and inspect the final package
   contents for retail executables, extracted tables, and game assets. A
   `strings` scan can flag recognizable text but does not establish absence of
   retail data. Check for `TODO_USER_TEXT` before shipping (see
   [AGENTS.md](../../AGENTS.md#non-negotiable-rules)).
2. **Check distribution obligations.** Review the
   [licensing guide](licensing-and-branding.md) and `COPYING`. Inventory the
   exact versions, licenses, and configurations actually shipped or linked,
   including optional FFmpeg. Include applicable license texts, copyright
   notices, and attributions. Make the matching Corresponding Source
   available under an applicable license-compliant distribution method,
   including required patches, build scripts, and dependency source. A tag
   alone is not enough if required inputs are missing. Check any LGPL
   relinking obligations and escalate unresolved licensing questions before
   publishing.
3. **Smoke-test the final package.** Install or unpack on a clean target with
   no existing game data. Verify the target's expected missing-data behavior,
   then supply lawful local files via that target's setup flow. Dreamcast has
   no folder picker; use a private test image with local game files. Enter gameplay; exercise input,
   presentation, and enabled audio/FMVs; save, quit, relaunch, and load.
   Keep test data private and out of the staged package.
4. **Record what passed.** Identify the exact artifacts tested and any
   platforms checked only at build time. Do not label an untested package
   as runtime-verified or publish without authorization.

## MSVC UWP Packaging

Use the `uwp-package` CMake target with native `openappx` to pack on Linux.
Openappx is MIT-licensed build tooling, not a bundled application dependency.

```sh
cmake --preset uwp \
  -DGEX_UWP_FFMPEG_LICENSE=/path/to/FFmpeg-7.1.1/COPYING.LGPLv2.1
cmake --build --preset uwp --target uwp-package
```

The unsigned output is `bin/UWP/Release/Gex-x64-unsigned.appx`. The target
builds the game, stages only named binaries, manifest, logos and license
notices in a fresh private directory, runs `validate`, `pack`, and `inspect`,
then replaces the output only on success. No validation bypasses, retail
data, signing keys, or framework DLLs are included. Failed openappx checks
preserve the previous package and remove its temporary staging.
The project GPL notice is staged as `COPYING.txt` so it has an explicit
package content type.
If FFmpeg is disabled, its license is not required. Set `GEX_OPENAPPX`
for a nondefault executable; game compilation does not require openappx.

### Development Signing (Existing LLVM Workflow)

The compiler-independent `uwp-sign` target retains the old LLVM workflow:
openappx packing followed by native `osslsigncode` signing and verification.
It reuses `bin/Xbox/GexDev.pfx` and `bin/Xbox/GexDev.cer` by default, without
generating a new key or changing the publisher. These local credentials
are not committed or included in the package.

```sh
cmake --build --preset uwp --target uwp-sign
```

The signed output is `bin/UWP/Release/Gex-x64-dev-signed.appx`, accompanied
by a public `.signer.pem` certificate and a `.verification.txt` report.
Override `GEX_UWP_SIGNING_PFX` and `GEX_UWP_SIGNING_CERT` at configure time
for another authorized key/certificate pair. Keep private keys owner-readable
only. For an encrypted PFX, supply `GEX_UWP_PFX_PASSWORD` in the process
environment; it is never a CMake cache variable or command-line argument.

The signing helper requires the PFX certificate to match the configured
public certificate and the manifest publisher exactly. It verifies the
certificate chain with that explicit trust anchor, pins the signing leaf's
SHA-256 fingerprint, inspects the signed archive, and checks unchanged
payload bytes before replacing the signed output. No publisher, certificate
validity, or signature-verification bypasses are used. The unsigned package
is retained, and failures leave the previous signed package intact.

This is self-signed development signing, not Store certification or
system-wide certificate trust. No timestamp authority is contacted; the
signature expires with its certificate. The target Windows/Xbox installation
must trust that certificate. Test a signed install on the device:
archive/signature checks do not establish full Windows manifest validation
or runtime correctness. Openappx's optional `[sign]` extra is not needed
for this osslsigncode workflow.

Use forward slashes in manifest image paths to match the package part names.
Xbox rejected backslash paths with `0x80070003` for the splash-screen image,
even though the image was present and openappx inspection passed. A resource
index is not needed for these direct image references.

Increment the manifest version when replacing a deployed build. Reusing the
same version during hardware diagnostics left stale payloads and caused
activation error `0x80073cf0`; a versioned update launched successfully without
deleting LocalState or changing the package family.

For deployment, the Xbox Device Portal UI uses each uploaded filename as its
multipart field name, including dependencies. Openappx 0.7.0's Python uploader
instead uses `file` for every field, and its installation-state response can
be stale. Use the console's UI upload format, check the actual native deployment
result and package registration, and verify application activation separately.
Neither upload acceptance nor a lone installation `Success` proves startup.

The Microsoft framework package comes with the C++ UWP tools under
`Microsoft SDKs/Windows Kits/10/ExtensionSDKs/Microsoft.VCLibs/14.0/Appx/Retail/x64`.
For sideloading, supply that framework as an installation dependency; Store
distribution uses the manifest dependency. Follow Microsoft's runtime
redistribution terms, and include SDL2/FFmpeg notices and matching source.

SDL2's NonXAML bootstrap calls `SDL_WinRTRunApp` from `WinMain`; retain the
existing `GexApp` manifest entry and generated WinMD rather than substituting
the full-trust desktop entry point. The app remains AppContainer/UWP.

The UWP build stages three SDL2 WinRT source adaptations under
`build/uwp-x64/sdl2-winrt` through `tools/prepare_sdl2_winrt.py`, without
modifying the SDL2 checkout. Xbox does not expose `CoreApplication.Exiting`
or `CoreWindow.CustomProperties` as expected by SDL2, and its optional
`GamepadAdded` subscription returned `E_NOINTERFACE`. The adaptation avoids
the Xbox-only exit subscription, tracks Xbox window activation locally, and
tolerates only that confirmed unavailable gamepad interface on Xbox.
Other subscription errors and non-Xbox behavior remain unchanged. The
generator fails if the upstream source layout no longer matches its edits.
The generated files retain SDL2's license and mark the adaptation.

Xbox also raised an asynchronous `E_NOINTERFACE` from
`Windows.Devices.Enumeration` while SDL's WASAPI backend waited for endpoint
watchers during intro playback. Skip those watchers on Xbox only: opening the
default WASAPI endpoint uses `MediaDevice` and `ActivateAudioInterfaceAsync`
without enumerating devices. Keep real audio output and non-Xbox enumeration;
do not substitute dummy audio in production.

Native openappx avoids the current Wine environment's SDK MakeAppx failure.
SDK 10.0.26100.9457's native argument parser requires Wine's unimplemented
`Rtl*GenericTableAvl` functions and exits before validating inputs. Do not
bypass validation or substitute a ZIP for a verified Appx. Build/PE import
checks do not replace Windows/Xbox package installation and runtime testing.
