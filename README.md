# WineForge

![WineForge](https://img.shields.io/badge/WineForge-0.6.11-blue)
![Wine](https://img.shields.io/badge/Wine-12.0--rc2-8a2be2)
![Platform](https://img.shields.io/badge/platform-macOS-lightgrey)
![License](https://img.shields.io/badge/license-LGPL--2.1--or--later-green)
![Downloads](https://img.shields.io/github/downloads/Alien4042x/WineForge/total)

WineForge is a macOS-focused Wine 12.0-rc2 source tree focused on improving Windows game compatibility through D3DMetal, Rosetta, and launcher compatibility.

It is built around one idea: keep the Wine side understandable while making the Apple Game Porting Toolkit / D3DMetal runtime path easier to test for Windows games on macOS.

<img width="1723" height="1042" alt="WineForge" src="https://github.com/user-attachments/assets/7efcc7b6-c846-4b0d-a209-d75f8426dd3f" />

This repository is not upstream Wine, not CrossOver, and not a complete runtime bundle. It is a prepared Wine source tree with a focused patch set.

Source identity:

```text
wine-12.0-rc2 (WineForge 0.6.11)
```

## Hedera Project

[Box64 for Wine on macOS](https://github.com/Alien4042x/box64) is our experimental
port of Box64 for native ARM64 Wine on Apple Silicon. Box64EC runs x86-64 Windows
code through ARM64EC, and WowBox64 runs 32-bit x86 code through WoW64. The
[build guide](https://github.com/Alien4042x/box64#build) covers both providers.

## Native macOS fullscreen

WineForge's native fullscreen integration requires **macOS 27 Golden Gate or
later** and a build made with the **macOS 27 SDK or later**. It manages eligible
borderless fullscreen windows, Dock and menu-bar visibility, screen-corner
interactions and existing cursor confinement.

On earlier macOS versions, or when built with an older SDK, Wine keeps its
existing fullscreen handling. These requirements apply to this native
fullscreen feature.

See [Fullscreen support](docs/FULLSCREEN.md) for behavior and validation limits.

## Credits

WineForge is based on Wine.

The macOS, winemac, Rosetta, and D3DMetal work in this tree builds upon publicly available work from the Wine project, CodeWeavers, CrossOver, and the Apple Game Porting Toolkit ecosystem. WineForge keeps that provenance visible where practical and does not claim those parts as original WineForge code.

Thank you to the Wine project, CodeWeavers, CrossOver developers, and everyone involved in the Apple Game Porting Toolkit ecosystem.

## Patch Provenance

WineForge keeps provenance visible in the source where practical. The current tree contains references to the following CrossOver / CodeWeavers patch IDs:

- `18947`
- `20186`
- `20760`
- `22131`
- `22434`
- `22435`
- `23015`
- `23427`
- `24945`
- `25719`
- `26456`
- `26470`

These references are kept intentionally so the origin of the low-level compatibility work remains visible. WineForge-local changes are marked in source and local patch files where practical.

## Native Steam Play

WineForge includes opt-in Wine-side support for games launched by the native macOS Steam client.

The native Steam integration adapts components from [NotProton](https://github.com/NotProtonNot/NotProton), using v1.1.0 at commit [05a27874798f](https://github.com/NotProtonNot/NotProton/commit/05a27874798ffbffb8e64a37595bde6f16d5320a). Original source notices and per-component licenses are retained.

- `ntdll` forwards selected native Steam client exports only when `WINEFORGE_STEAM_BRIDGE=1` is present.
- `lsteamclient` connects Windows Steam interfaces to the native client.
- The Windows `steam.exe` helper starts the game through the private WineForge bridge paths and forwards its exit code.

The native Steam hook, Metal overlay shim and client profiles are maintained separately in [WineForge-Steam](https://github.com/Alien4042x/WineForge-Steam). A compatible host application owns installation, per-game settings and environments. Building Wine alone does not install the native connection.

The accepted reference uses Wine 11.20 with x86_64 and 32-bit WoW64. Both API architectures and their actual mapped libraries passed a connected control on 2026-10-17. Game rendering, overlay behavior and anti-cheat compatibility are separate validation gates.

See [the Wine-side integration contract](docs/NATIVE_STEAM.md) for build targets, runtime layout and source provenance.

### Native Steam setup
1. Fully quit Steam.
2. Open WineForge settings, enable **Steam Play**, and click **Install connection**. Confirm the installation prompt.
3. If macOS blocks the modification of Steam, open **System Settings → Privacy & Security → App Management** and allow WineForge to modify other apps. Then retry the installation.
4. Once the connection is installed, open Steam normally and launch your Windows games.

If installation fails, please report it in the [GitHub issues](https://github.com/Alien4042x/WineForge/issues). Include the full error message or a screenshot, your macOS version and Mac model.

<img width="613" height="326" alt="notproton" src="https://github.com/user-attachments/assets/a4cad1c8-384f-484b-a20a-ecac35bfab92" />

### Steam Game Recording

**We recommend disabling Steam Game Recording when playing through Wine.**
Open **Steam → Settings → Game Recording** and select **Off / Don't record**.
Recording in the background can reduce FPS during gameplay.

This recommendation applies both to games launched through WineForge's native
Steam Play integration and to the Windows Steam client running inside Wine.
See [Steam's Game Recording FAQ](https://help.steampowered.com/en/faqs/view/23B7-49AD-4A28-9590)
for the recording settings and performance considerations.

## Build Notes

This repository is the patched Wine source tree. It does not include a complete packaged runtime, bottle manager, or release installer.

A local macOS build currently expects:

- Xcode Command Line Tools.
- Intel Homebrew under `/usr/local`.
- Homebrew `bison`.
- Homebrew `pkg-config`.
- `llvm-mingw` from https://github.com/mstorsjo/llvm-mingw/releases.
- A separate Apple Game Porting Toolkit / D3DMetal runtime source from https://developer.apple.com/games/game-porting-toolkit/.

The tested local configure shape is:

```sh
arch -x86_64 "$SOURCE/configure" \
  --build=x86_64-apple-darwin \
  --enable-archs=i386,x86_64 \
  --prefix="$INSTALL" \
  --disable-tests \
  --disable-winedbg \
  --disable-winemenubuilder \
  --without-alsa \
  --without-capi \
  --with-coreaudio \
  --with-cups \
  --without-dbus \
  --with-ffmpeg \
  --without-fontconfig \
  --with-freetype \
  --with-gettext \
  --without-gettextpo \
  --without-gphoto \
  --with-gnutls \
  --without-gssapi \
  --with-gstreamer \
  --without-inotify \
  --without-krb5 \
  --with-mingw \
  --without-netapi \
  --with-opencl \
  --without-opengl \
  --without-oss \
  --with-pcap \
  --without-pcsclite \
  --with-pthread \
  --without-pulse \
  --without-sane \
  --with-sdl \
  --without-udev \
  --without-usb \
  --without-v4l2 \
  --without-vulkan \
  --without-wayland \
  --without-x
```

Then build Wine normally:

```sh
make -j8
make install
```

The exact prefix, dependency paths, and runtime sync are intentionally left to the local builder or packaging layer.

## Runtime Notes

WineForge expects the D3DMetal runtime to be available from a local runtime directory. The active source patches route D3DMetal DLL and Unix library lookup through that local layout instead of relying on a system-wide install.

Wine's Mono and Gecko handling remains upstream Wine behavior. This source tree does not bundle Mono or Gecko unpacked directories.

## Graphics Backends

D3DMetal remains the primary D3D11 and D3D12 backend. WineForge also supports process-selectable [DXMT](https://github.com/3Shain/dxmt) for D3D10 and D3D11 applications and games. DXMT does not provide D3D12 support.

DXMT runtime binaries are maintained separately and are not bundled in this
source repository.

### WineForge DXCompat

WineForge DXCompat (`WFDXCompat`) is an optional external compatibility
frontend placed in front of the process-selected D3DMetal backend. It fills
focused DirectX interfaces and resource behavior that D3DMetal does not yet
provide, while forwarding supported graphics behavior to the selected
backend.

The D3D12 frontend extends the backend with missing video-resource, plane-copy,
barrier, and resource-lifetime behavior. A separate D3D11 companion supplies
the context-state, GDI-surface, and D3D10 bridge behavior required by the
validated Rockstar launcher path. WFDXCompat activates only when D3DMetal is
the selected process backend. Processes without the matching external module
keep their existing graphics path.

The external runtime is not bundled in this source repository. Its current
layout is:

```text
lib/wfdxcompat/
  x86_64-windows/
    d3d12.dll
    d3d12core.dll
    wfdxbackend-d3d12.dll
    wfdx-launchers-v1.dll
```

WineForge reads an explicit `WFDXCOMPAT_RUNTIME_DIR`, or derives the sibling
`lib/wfdxcompat` directory from `D3DMETAL_RUNTIME_DIR`. If the frontend is
absent, WineForge retains the normal D3DMetal D3D12 path.

## Running a Local Build

The examples below assume that the Wine build and the external graphics runtimes have already been installed. The packaging layer must make the matching PE DLL and Unix library directories available through `WINEDLLPATH`, `DYLD_LIBRARY_PATH`, or equivalent launcher setup.

Set the common paths first:

```sh
export WINE=/path/to/wineforge/bin/wine
export WINEPREFIX=/path/to/prefix
export D3DMETAL_RUNTIME_DIR=/path/to/lib/d3dmetal
export DXMT_RUNTIME_DIR=/path/to/lib/dxmt
export WFDXCOMPAT_RUNTIME_DIR=/path/to/lib/wfdxcompat
```

Run with D3DMetal using the AMD / FidelityFX identity:

```sh
env GRAPHICS_BACKEND=d3dmetal \
    D3DMETAL_UPSCALER_PROFILE=amd \
    D3DM_VENDOR_ID=4098 \
    D3DM_DEVICE_ID=29631 \
    D3DM_DEVICE_DESCRIPTION="AMD Radeon RX 6800 XT" \
    WINEDLLOVERRIDES='atidxx64,amdxc64,amd_fidelityfx_upscaler_dx12,amd_fidelityfx_framegeneration_dx12=n,b;dxgi,d3d10,d3d10core,d3d11,d3d12=n,b' \
    "$WINE" /path/to/application.exe
```

Run with D3DMetal using the NVIDIA / MetalFX identity:

```sh
env GRAPHICS_BACKEND=d3dmetal \
    D3DMETAL_UPSCALER_PROFILE=nvidia \
    D3DM_VENDOR_ID=4318 \
    D3DM_DEVICE_ID=10370 \
    D3DM_DEVICE_DESCRIPTION="NVIDIA GeForce RTX 4080" \
    D3DM_ENABLE_METALFX=1 \
    WINEDLLOVERRIDES='dxgi,d3d10,d3d10core,d3d11,d3d12=n,b;nvapi,nvapi64,nvngx=b' \
    "$WINE" /path/to/application.exe
```

The NVIDIA example also requires the matching NVAPI/NVNGX PE files and registry setup supplied by the selected D3DMetal runtime package.

Run a D3D10 or D3D11 application entirely through DXMT:

```sh
env GRAPHICS_BACKEND=dxmt \
    WINEDLLOVERRIDES='dxgi,d3d10,d3d10core,d3d11,d3d12,winemetal=b' \
    "$WINE" /path/to/application.exe
```

Enable DXMT's NVIDIA extension path when a game requires it:

```sh
env GRAPHICS_BACKEND=dxmt \
    DXMT_ENABLE_NVEXT=1 \
    WINEDLLOVERRIDES='dxgi,d3d10,d3d10core,d3d11,d3d12,winemetal=b' \
    "$WINE" /path/to/game.exe
```

When the WFDXCompat launcher companion is available, WineForge routes only its
built-in exact-path Rockstar launcher processes through D3DMetal with the
companion enabled. The launched game continues to use the global
`GRAPHICS_BACKEND`. No application list or registry value is required.

## Supported Launchers

Launcher compatibility is tested as part of the WineForge game-focused runtime path.

### Steam

Steam is supported for storefront, library, download, and game launch workflows. The source includes scoped D3DMetal overlay compatibility for the verified DXGI module load orders.

### Epic Games Launcher

Classic Epic uses Unreal and CEF. Store browsing, downloads, installation
and game launches have been tested. The Friends panel can turn black or
stop responding. Restart the launcher if this happens. EOS overlay
rendering remains unresolved.

Epic Games Launcher Preview and its migration helper use WebView2.
Tests with Preview 0.134.0 covered the library, social panel, window
controls and all eight resize directions. Resizing can briefly disrupt
the image. Among Us reached its main menu through the Epic launch URI.
Downloads and migration from a live classic installation remain unverified
on Preview.

### EA App

EA App is supported for installation, sign-in, library, download, and game launch workflows.

### Rockstar Games Launcher

Rockstar Games Launcher and Social Club are supported for installation, updates, sign-in, service startup, and game launch workflows. The standalone launcher and the Epic Games Launcher to Rockstar Games Launcher path have been validated with Red Dead Redemption 2.

Selected Rockstar launcher processes use the
[WFDXCompat](https://github.com/Alien4042x/WFDXCompat) D3D11 companion with
D3DMetal, while the launched game keeps the configured global graphics backend.

### Battle.net

Battle.net is supported for installation, sign-in, library, download, and game launch workflows. Diablo II: Resurrected and Diablo IV have been validated.

### Ubisoft Connect

Ubisoft Connect is supported for installation, sign-in, library, download, and game launch workflows.

## USync 6

[USync 6](https://github.com/Alien4042x/USync) is WineForge's opt-in userspace synchronization backend for macOS,
succeeding WFUSync. It keeps supported synchronization state in shared memory
and uses atomic operations for fast acquisition.

- Fast paths for Events, Semaphores and Mutexes, including WaitAny and atomic
  WaitAll for supported combinations.
- Fewer unnecessary wake calls on uncontended operations, with native macOS
  wait/wake primitives for blocked threads.
- Improved PulseEvent handling, safe object and thread slot reuse, and
  protection against APC interruption races.
- Wine server handling for unsupported waits and operations that require it.

Enable it when launching an application:

```sh
WINEUSYNC=1 wine /path/to/application.exe
```

Disable it by unsetting `WINEUSYNC` or setting it to `0`. When migrating from
WFUSync, replace `WINEWFUSYNC` with `WINEUSYNC`. The old variable no longer
enables this backend.

USync works independently of graphics selection with both D3DMetal and DXMT,
including games launched through the native Steam bridge. It does not change
the graphics backend selected for a process.

## Contributing

Contributions are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.

WineForge prioritizes upstream compatibility, stability, and small, focused changes. Contributions should explain the underlying problem, follow documented Windows API behavior, and include validation appropriate to their scope and regression risk.

## License

WineForge is based on Wine and keeps Wine's license files in this repository.

Wine is free software under the GNU Lesser General Public License. See `LICENSE` and `LICENSE.OLD`.

## Upstream

- Wine: https://www.winehq.org/
- Wine source: https://gitlab.winehq.org/wine/wine
- Apple Game Porting Toolkit: https://developer.apple.com/games/game-porting-toolkit/
- llvm-mingw: https://github.com/mstorsjo/llvm-mingw/releases
