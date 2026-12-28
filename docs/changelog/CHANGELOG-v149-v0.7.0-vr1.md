# v0.7.0-vr1

- One DLL for SE, AE and VR: CommonLibSSE-NG is built with VR support. Not run on VR yet.
- `SkinLockGuard` does nothing on VR, where `NiSkinInstance` has no lock (0x68 bytes instead of 0x88). Entering it would damage foreign memory.
- `BoneName` skips bone entries that are no node, which can happen on VR.
- The log names the game runtime. CI fails if the DLL depends on `openvr_api.dll`.
