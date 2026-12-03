# WBVP v0.2.8 — Direct Papyrus request flag

## Changed

- Simplified Papyrus notification handling: `NotifyBodyUpdated()` now increments its diagnostic counter and sets the existing `g_pendingBodySample` flag directly.
- Removed the redundant intermediate `g_papyrusBodyUpdatePending` flag and worker-side transfer.
- The existing worker still queues the existing SKSE UI task; scene graph access remains on that UI-task path.
- Retained the 500 ms full-tree fallback.
- Retained the existing Body snapshot, FSMP mapping, and pre-skinning deformation algorithms unchanged.
- Retained the Papyrus call at the end of `ApplyGrowthVisuals()`.

## Flow

`ApplyGrowthVisuals()` → `WBVPNative.NotifyBodyUpdated()` → atomic Body-sample request → worker queues UI task → Body vertices are sampled → updated displacement snapshot is published → existing FSMP pre-skinning callback applies it on the next FSMP update.

## Verification

- Source-level change only. Windows/MSVC build and in-game validation have not been run here.
