# WBVP v0.2.10 — event-driven Body update pipeline

## Changed

- Removed the permanent 50 ms monitor worker and its polling loop.
- Removed the 500 ms full-player-tree fallback scan.
- `WBVPNative.NotifyBodyUpdated()` now queues the SKSE UI task directly; Body sampling is driven by the weight-change MOD notification only.
- The first notification performs a one-time tree lookup to locate the supported Body shape. Later notifications refresh the retained Body Geometry directly without traversing the player tree.
- The initial lookup now ignores unrelated skinned geometries and retains only supported Body geometry.
- FSMP baseline capture remains in `PreSkinningEvent` using the fixed-size buffer. The callback does not allocate, log, queue tasks, or perform mapping work. The next weight-change notification consumes the capture.
- Replaced the permanent worker's FSMP integration polling with one-shot SKSE tasks. Expensive closest-triangle mapping is performed by a one-shot background thread, with generation checks before publishing.
- Removed periodic monitor statistics, settled-body timing diagnostics, and periodic logger flushing.
- Kept the existing deformation formula, immutable snapshot publication, and FSMP pre-skinning writeback behavior.

## Flow

`ApplyGrowthVisuals()` → `WBVPNative.NotifyBodyUpdated()` → SKSE UI task → refresh Body snapshot → one-shot integration task → one-shot mapping thread when needed → FSMP `PreSkinningEvent` applies the latest published displacement.

The FSMP baseline capture is consumed by the next weight-change notification task; if capture occurs after a notification, it waits for the next notification.

## Verification status

- Source-level edit only.
- Windows/MSVC build not run in this environment.
- In-game timing, task-queue safety from the FSMP callback context, and runtime behavior remain to be tested.
