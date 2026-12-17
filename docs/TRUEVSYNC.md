# TrueVsync

Use the game’s VSync setting to control display synchronization. TrueVsync follows the game’s DXGI presentation requests on supported ARM64EC D3DMetal windows. It sets no fixed frame rate limit. DXMT, Mullion and 32-bit applications keep their own presentation paths.

## How it works

For a swapchain associated with a Metal layer, the DXGI adapter handles `Present` and `Present1` as follows.

| Game request | Display synchronization | Interval sent to D3DMetal |
| --- | --- | --- |
| Interval 0 | Off | 0 |
| Interval 1 without flags | On | 0, since Metal handles synchronization |
| Interval 1 with other flags, or intervals 2–4 | On | Original interval |
| `DXGI_PRESENT_TEST` | Unchanged | Original interval |

If Wine cannot match the request to the layer, the adapter forwards the original interval. USync handles thread waits independently.

## Integration

Runtime assembly builds `hedera-dxgi.dll` and `hedera-d3d11.dll` from the [DXGI adapter sources](../dlls/dxgi/truevsync/). The [presentation code](../dlls/dxgi/truevsync/dxgi.cpp) coordinates changes to the layer with the [swapchain state](../dlls/dxgi/truevsync/state.h).

When the Windows Steam overlay uses the system DXGI path, a named factory import by the game can still use TrueVsync. A game that resolves its factory dynamically may use the provider’s own synchronization instead.

[Fullscreen support](FULLSCREEN.md) · [Hedera](../README.md)
