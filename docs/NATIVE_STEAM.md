# Native Steam bridge

This document covers the Wine components only. The native hook and overlay shim belong to WineForge-Steam. A compatible host application owns Steam installation and game-profile management.

## Components

`dlls/ntdll/steam_bridge.c` implements the opt-in PE export forwarding. Normal Windows Steam loading keeps its existing path when the opt-in is absent. Unsupported PE machines use the existing loader behavior.

`dlls/lsteamclient` contains the Valve bridge and the retained macOS adaptations. Its Unix library links against libc++. Missing native client initialization returns a recoverable failure instead of using the fatal assertion macro for that operation.

`programs/steam.exe` contains the Windows helper. It checks the bridge before changing Steam registration and preserves child arguments and exit codes. It must not overwrite the real Windows Steam executable in a user bottle.

## Environment and private DLL paths

A game environment lives under `NotProton/<AppID>` in the selected Hedera storage folder. The environment name is NotProton.

Within that environment, Steam client DLLs are placed in `drive_c/WineForge/NativeSteam`. Windows sees this internal directory as `C:\WineForge\NativeSteam`.

```text
NotProton/<AppID>/
  drive_c/WineForge/NativeSteam/
    steamclient.dll
    steamclient64.dll
```

The Windows helper, private deployment code and registry paths currently use this internal DLL directory. Renaming it requires a coordinated code and migration change. Documentation must match the existing runtime.

## Focused build and packaging

Use the configured Wine build tree and its matching PE toolchain.

```sh
make dlls/lsteamclient/all
make programs/steam.exe/x86_64-windows/steam.exe
```

The Wine loader change must also be included in the matching ntdll build. Keep the ARM64X, x64 and x86 DLLs and the ARM64 Unix library together from the same Wine build.

The app runtime expects these bridge artifacts in addition to the matching Wine runtime.

| Runtime path | Build output |
| --- | --- |
| `lib/wine/aarch64-windows/lsteamclient.dll` | `dlls/lsteamclient/aarch64-windows/lsteamclient.dll` |
| `lib/wine/x86_64-windows/lsteamclient.dll` | `dlls/lsteamclient/x86_64-windows/lsteamclient.dll` |
| `lib/wine/i386-windows/lsteamclient.dll` | `dlls/lsteamclient/i386-windows/lsteamclient.dll` |
| `lib/wine/aarch64-unix/lsteamclient.so` | `dlls/lsteamclient/lsteamclient.so` |
| `libexec/wineforge-native-steam/steam.exe` | `programs/steam.exe/x86_64-windows/steam.exe` |

The packaging layer copies the helper to the private libexec path. A plain Wine build does not create the complete app integration or its validation receipt. Native hook and overlay-shim builds remain outside this Wine source tree.

The host application owns per-game prefixes, private Valve PE deployment, registry registration, graphics selection for DXMT, Mullion or D3DMetal, synchronization settings and HUD settings. The loader bridge is enabled only for that native Steam launch route.

USync 6 is included in the Wine source and is enabled for a native Steam game
by setting `WINEUSYNC=1` in that game's Wine environment. The native Steam
bridge remains enabled separately with `WINEFORGE_STEAM_BRIDGE=1`. Unset
`WINEUSYNC` or set it to `0` to use Wine's standard synchronization paths.
Launchers migrating from WFUSync must replace `WINEWFUSYNC` with `WINEUSYNC`.
The old variable no longer enables the backend.

## Source provenance

The Valve lsteamclient input is pinned to Proton commit `164e0ccd2ea2b1ec2e5d08dc97f65b184c2539ca`. The macOS adaptations and helper inputs come from [NotProton](https://github.com/NotProtonNot/NotProton) v1.1.0 at commit [05a27874798ffbffb8e64a37595bde6f16d5320a](https://github.com/NotProtonNot/NotProton/commit/05a27874798ffbffb8e64a37595bde6f16d5320a).

The helper's OpenVR headers are pinned to `f51d87ecf8f7903e859b0aa4d617ff1e5f33db5a`. Its Wine header input is pinned to `015230dc0f78a543032dea0907f6c97304b25ca3`. Original per-file notices and component license files are preserved.

## Validation on Apple Silicon

In an earlier ARM64 build, the x64 and x86 Steam API tests connected to the native client, returned the expected AppID and preserved arguments and exit codes. A connected test applies only to the exact runtime files it checked. The updated Hedera 0.7 runtime still needs that check.

Launching a game from the native Steam library and using the native overlay remain unverified. For the Windows client, see [Steam](../README.md#steam).
