# Hedera

![Hedera](https://img.shields.io/badge/Hedera-0.7-blue)
![Wine](https://img.shields.io/badge/Wine-12.0--rc2-8a2be2)
![Platform](https://img.shields.io/badge/platform-macOS-lightgrey)
![License](https://img.shields.io/badge/license-LGPL--2.1--or--later-green)
[![Downloads](https://img.shields.io/github/downloads/Alien4042x/WineForge/total)](https://github.com/Alien4042x/WineForge/releases "Total downloads across all WineForge releases")

Hedera runs Windows games on Apple Silicon Macs. With **Hedera Launcher**, you can keep your games in one library, manage Wine bottles and choose a graphics backend for each game.

This repository contains **Hedera Wine**, the ARM64 engine behind the launcher. It’s based on **Wine 12.0-rc2** and can also run Windows applications directly from [Terminal](#running-a-local-build).

A 32-bit launcher can use DXMT while a 64-bit game uses D3DMetal or Mullion in the same bottle. You can switch backends without replacing DLLs in `System32` or `SysWOW64`.

[Downloads](https://github.com/Alien4042x/WineForge/releases) · [Graphics backends](#graphics-backends) · [Supported launchers](#supported-launchers) · [Build notes](#build-notes) · [Contributing](#contributing)

## Hedera Project

Wine runs natively on Apple Silicon. The CPU translator depends on the Windows executable. You can choose the graphics backend independently.

| Windows code | How it runs |
| --- | --- |
| ARM64 | Directly on Apple Silicon |
| x64 | Box64EC through ARM64EC by default in a new bottle, or Apple CrossArchitecture with a compatible Apple Game Porting Toolkit installation |
| 32-bit x86 | WowBox64 through WoW64 |

[Box64 for Wine on macOS](https://github.com/Alien4042x/box64) provides both Box64EC and WowBox64. The [build guide](https://github.com/Alien4042x/box64#build) covers both providers.

## Native macOS fullscreen

Native fullscreen requires **macOS 27 or later** and a build made with the **macOS 27 SDK or later**. Earlier versions use Wine’s standard fullscreen handling.

[Fullscreen support](docs/FULLSCREEN.md) · [TrueVsync](docs/TRUEVSYNC.md)

## Native Steam Play

**Experimental on Apple Silicon.** For the Windows Steam client running inside a Wine bottle, see [Steam](#steam).

The [optional bridge](docs/NATIVE_STEAM.md) lets Windows applications communicate with the native macOS Steam client. It adapts components from [NotProton v1.1.0](https://github.com/NotProtonNot/NotProton/commit/05a27874798ffbffb8e64a37595bde6f16d5320a) and Valve’s `lsteamclient`.

- `ntdll` forwards selected Steam client exports when the host enables the bridge.
- `lsteamclient` connects Windows Steam interfaces to the native client.
- The Windows `steam.exe` helper starts the game and forwards its exit code.

### Native Steam setup

The host application manages installation and per-game profiles. The native hook, Metal overlay and client profiles live in [WineForge-Steam](https://github.com/Alien4042x/WineForge-Steam). Building Wine alone leaves the macOS Steam client unchanged.

In an earlier ARM64 build with the bridge, x64 and x86 tests connected to macOS Steam and received the expected AppID. Launching a game from the native Steam library and opening the native overlay still need verification on ARM.

### Steam Game Recording

If you notice frame rate drops while recording in the background, open **Steam → Settings → Game Recording**, select **Off / Don’t record** and compare the same scene. See [Steam’s Game Recording FAQ](https://help.steampowered.com/en/faqs/view/23B7-49AD-4A28-9590).

## Build Notes

This repository contains the patched Wine sources. Hedera Launcher is built and packaged separately.

The ARM64 build uses Xcode Command Line Tools, ARM Homebrew under `/opt/homebrew`, Bison, Flex, pkg-config and [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) with i386, x86_64, aarch64 and arm64ec targets.

<details>
<summary>Build Wine from the source directory on macOS</summary>

Run these commands from the root of the source tree. Adjust the toolchain paths for your installation. This example uses a macOS 26.4 deployment target.

```sh
set -eu
src="$PWD"
build="$(mktemp -d)"
cd "$build"
export PATH="$HOME/llvm-mingw/bin:/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/flex/bin:/opt/homebrew/bin:$PATH"
export MACOSX_DEPLOYMENT_TARGET=26.4
export PKG_CONFIG=/opt/homebrew/bin/pkg-config
export CC=/usr/bin/clang CXX=/usr/bin/clang++
export OBJC=/usr/bin/clang OBJCXX=/usr/bin/clang++
export CFLAGS="-arch arm64 -O2 -ffixed-x24 -D__WINE_DARWIN_CUSTOM_X18 -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET"
export CXXFLAGS="$CFLAGS" OBJCFLAGS="$CFLAGS" OBJCXXFLAGS="$CFLAGS"
export LDFLAGS="-arch arm64 -mmacosx-version-min=$MACOSX_DEPLOYMENT_TARGET -L/opt/homebrew/lib -Wl,-rpath,/opt/homebrew/lib"
export CROSSCFLAGS=-O2 CROSSCXXFLAGS=-O2

for arch in i386 x86_64 aarch64 arm64ec; do
  target="$arch"
  if [ "$arch" = i386 ]; then target=i686; fi
  export "${arch}_CC=${target}-w64-mingw32-clang"
  export "${arch}_CXX=${target}-w64-mingw32-clang++"
done

"$src/configure" --prefix="$build/runtime" --build=aarch64-apple-darwin \
  --enable-archs=i386,x86_64,aarch64,arm64ec --enable-arm-early-reserve \
  --with-mingw --disable-winemenubuilder --disable-tests \
  --without-x --without-wayland --without-opengl \
  --without-alsa --without-capi --with-coreaudio --with-cups \
  --without-dbus --with-ffmpeg --without-fontconfig --with-freetype \
  --with-gettext --without-gettextpo --without-gphoto --with-gnutls \
  --without-gssapi --without-inotify --without-krb5 \
  --without-netapi --with-opencl --without-oss --with-pcap \
  --without-pcsclite --with-pthread --without-pulse --without-sane \
  --with-sdl --without-udev --without-usb --without-v4l2
make -j"$(sysctl -n hw.ncpu)" CODESIGN_IDENTITY=-
```

This compiles Wine with ad hoc signing. Running the ARM64 loader on macOS requires the appropriate signature and provisioning profile. Runtime assembly also installs the CPU translators and graphics packages.

</details>

## Runtime Notes

**Source identity**

```text
wine-12.0-rc2 (Hedera 0.7)
```

Wine uses the x64 translator registered in the bottle unless you set `WINE_X64_TRANSLATOR` to `box64ec` or `apple`. For Apple CrossArchitecture, point `CROSSARCH_RUNTIME_DIR` at the absolute path to the toolkit’s `redist/lib` directory. Choosing D3DMetal alone leaves the CPU translator unchanged.

The [ARM64EC dispatcher](dlls/ntdll/crossarchitecture.c) and [Darwin suspend handler](dlls/ntdll/unix/crossarchitecture.c) handle interrupted XMM restores and keep AVX state separate from the suspend flag on a recognized CrossArchitecture build. The [context probes](https://github.com/Alien4042x/hedera-patches/tree/main/scripts/crossarchitecture) exercise this path without running a game or Steam.

`BOX64_*` settings and `.box64rc` profiles apply to Box64EC and WowBox64. Apple CrossArchitecture ignores them. A 32-bit process still uses WowBox64 when you select Apple for x64.

## Graphics Backends

Choose a backend for each bottle or game in Hedera Launcher, or set `GRAPHICS_BACKEND` before starting a process from Terminal.

| Backend | Direct3D 10 and 11 | Direct3D 12 | Terminal setting |
| --- | --- | --- | --- |
| [DXMT](https://github.com/3Shain/dxmt) | x86 and x64 | — | `dxmt` |
| Mullion | x86 and x64 | x64 | `mullion` |
| D3DMetal | D3D11 on x64 | x64 | `d3dmetal` |

For 32-bit Direct3D applications, use DXMT or Mullion.

The [graphics loader](dlls/ntdll/unix/graphics_runtime.c) loads each backend’s Windows DLLs and matching Unix libraries from the same package. [Hedera Metal](dlls/winemac.drv/hedera_metal.c) connects Metal to [Wine’s window surfaces](dlls/winemac.drv/hedera_host.c) inside `winemac.so`.

### WFDXCompat

[WFDXCompat](https://github.com/Alien4042x/WFDXCompat) adds Direct3D compatibility helpers for selected D3DMetal processes. Wine uses the launcher helper for Rockstar Games Launcher, Social Club and specific Epic self-update operations. Games use D3DMetal’s D3D12 implementation directly unless you enable the optional D3D12 helper with `WFDXCOMPAT_D3D12=1`.

The assembled ARM runtime uses this layout.

```text
lib/wfdxcompat/aarch64-windows/
  wfdx-launchers-v1.dll
  wfdx-d3d12.dll
```

## Running a Local Build

Run these examples from an assembled Hedera Wine runtime containing `bin/wine`. Replace the example paths with your own. Each command starts a new process in the same bottle.

```sh
export WINEPREFIX="$HOME/.wine-hedera-test"

# DXMT with Box64EC for x64 and WowBox64 for x86
GRAPHICS_BACKEND=dxmt WINE_X64_TRANSLATOR=box64ec \
  ./bin/wine "/path/to/Launcher.exe"

# Mullion with the bottle’s configured x64 translator
GRAPHICS_BACKEND=mullion ./bin/wine "/path/to/Game.exe"

# D3DMetal and Apple CrossArchitecture for an x64 game
GPTK="/path/to/redist/lib"
GRAPHICS_BACKEND=d3dmetal D3DMETAL_RUNTIME_DIR="$GPTK" \
  WINE_X64_TRANSLATOR=apple CROSSARCH_RUNTIME_DIR="$GPTK" \
  ./bin/wine "/path/to/Game.exe"
```

A game started by a running store client normally inherits its environment. Use a game profile for a different backend. Fully quit and reopen the client when changing its own settings.

## Supported Launchers

These are the steps verified on Apple Silicon. Game compatibility and anti-cheat requirements vary by title.

### Steam

Windows Steam launched **Kingdom Come: Deliverance II** with Apple CrossArchitecture. **Shift+Tab** opened and closed the overlay on D3DMetal and Mullion. On D3DMetal it worked with VSync on and off, with occasional stutter in the main menu while the overlay was open. The DXMT overlay still needs a D3D11 game test.

### Epic Games Launcher

Classic updated to 20.3.12. Keep `mscoree` enabled for Epic Online Services. Its installer completed with Wine Mono 11.3.0 ARM64.

Preview 0.135.0 completed migration and displayed its interface with x64 WebView2. The ARM64 WebView2 build of the same version failed during startup. Sign-in and gameplay in Preview remain unverified.

### EA App

The EA app installed and displayed a responsive sign-in form with D3DMetal. The form still worked after switching to another macOS application and back.

### Rockstar Games Launcher

Rockstar Games Launcher updated itself, restarted and opened the Social Club sign-in screen with D3DMetal and WFDXCompat.

### Battle.net

Sign-in and library access worked with WowBox64 and DXMT after a full restart with `--js-flags=--jitless`. That flag was specific to the test.

### Ubisoft Connect

Ubisoft Connect updated to build 13459. If the sign-in window stays hidden after the update, fully quit the client and reopen it. Sign-in and library access worked after that restart with WowBox64 and DXMT.

## USync 6

[USync 6](https://github.com/Alien4042x/USync) is Hedera’s opt-in userspace synchronization backend for macOS. It keeps supported synchronization state in shared memory and uses atomic operations for fast acquisition.

- Fast paths for events, semaphores and mutexes, including WaitAny and atomic WaitAll for supported combinations.
- Fewer unnecessary wake calls on uncontended operations, with native macOS wait and wake primitives for blocked threads.
- Wine server handling for unsupported waits and operations that require it.

Enable USync before starting the bottle.

```sh
WINEUSYNC=1 ./bin/wine "/path/to/application.exe"
```

To disable it, unset `WINEUSYNC` or set it to `0` before the next Wine server start. USync handles thread waits independently of the graphics backend.

## Contributing

Contributions are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.

Hedera prioritizes upstream compatibility, stability and small, focused changes. Contributions should explain the underlying problem, follow documented Windows API behavior and include tests appropriate to the change.

For bug reports, include the Wine revision, macOS version, Mac model, executable architecture, CPU translator, graphics backend and steps to reproduce the issue. Remove account data and private paths from logs.

## Credits

Thank you to the [Wine authors](AUTHORS) and the developers of Box64, DXMT, Mullion and the Apple Game Porting Toolkit.

## License

Hedera Wine retains Wine’s GNU Lesser General Public License, version 2.1 or later. See [LICENSE](LICENSE), [COPYING.LIB](COPYING.LIB) and [third-party notices](NOTICES.md).

The Apple Game Porting Toolkit is supplied separately from these sources. The non-commercial Hedera Launcher beta includes D3DMetal with Apple’s original license and acknowledgements. For GPTK 4.0 beta 4, see sections 2A and 2C of the accompanying `License.rtf` for the terms covering development, testing, evaluation and non-commercial redistribution.

## Upstream

- [Wine](https://www.winehq.org/)
- [Wine source](https://gitlab.winehq.org/wine/wine)
- [Apple Game Porting Toolkit](https://developer.apple.com/games/game-porting-toolkit/)
- [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases)
