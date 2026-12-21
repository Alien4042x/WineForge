# TrueVsync

Use the game’s VSync setting to control display synchronization. TrueVsync follows the game’s DXGI presentation requests on supported ARM64EC D3DMetal windows. It sets no fixed frame rate limit. DXMT, Mullion and 32-bit applications keep their own presentation paths.

## How it works

For a swapchain associated with a Metal layer, Wine’s Mac driver handles `Present` and `Present1` as follows.

| Game request | Display synchronization | Interval sent to D3DMetal |
| --- | --- | --- |
| Interval 0 | Off | 0 |
| Interval 1 without flags | On | 0, since Metal handles synchronization |
| Interval 1 with other flags, or intervals 2–4 | On | Original interval |
| `DXGI_PRESENT_TEST` | Unchanged | Original interval |

If Wine cannot match the request to the layer, the driver forwards the original interval. USync handles thread waits independently.

## Integration

The [Wine loader](../dlls/ntdll/truevsync.h) routes eligible DXGI factory and D3D11 device-and-swapchain calls to the ARM64EC part of `winemac.drv`. D3DMetal creates the device and swapchain. The [Mac driver](../dlls/winemac.drv/truevsync.cpp) tracks [swapchain state](../dlls/winemac.drv/truevsync/state.h) and exposes x64-callable presentation and resize methods.

Build and install `ntdll` and `winemac.drv` together. Omit the old `hedera-dxgi.dll` and `hedera-d3d11.dll` from the runtime. Existing bottles can keep their copies. Wine still honors [per-application disable overrides](../dlls/ntdll/unix/graphics_runtime.c) for those names.

When the Windows Steam overlay uses the system DXGI path, a named factory import by the game can still use TrueVsync. Direct factory imports by the overlay and dynamic factory lookups use the original provider in this mode.

[Fullscreen support](FULLSCREEN.md) · [Hedera](../README.md)
