# WBVP v0.2.12 — FSMP capture-ready wakeup

## Root cause

The v0.2.11 event-driven pipeline consumed the FSMP baseline only when an SKSE integration task happened to run. That task was normally queued by `NotifyBodyUpdated()`. If the first matching `PreSkinningEvent` arrived after that task had already run, the callback stored the baseline but did not schedule any follow-up work. The capture therefore remained in state `2` indefinitely until another body-update notification. The callback also suppressed another capture for the same identity key. In that common timing order, no mapping was built and the collision vertices stayed at their original positions.

## Changed

- Added a pre-created Windows threadpool work item during SKSE post-post-load initialization.
- When `PreSkinningEvent` completes the fixed-buffer capture, it submits that already-created work item. The FSMP callback still performs no allocation, blocking, logging, mapping, or SKSE task creation while the FSMP dispatcher lock is held.
- The threadpool callback queues the existing SKSE integration task outside the FSMP callback. The existing one-shot background mapping builder and immutable snapshot publication remain unchanged.
- Added a coalescing flag and a post-callback ready-state recheck to avoid losing a capture notification during the work-item handoff.
- Updated project version to 0.2.12.

## Expected flow

`NotifyBodyUpdated()` refreshes/publishes the Body snapshot. The first matching FSMP `PreSkinningEvent` captures the compacted collision baseline and signals the pre-created work item. That work item queues the integration task, which consumes the capture and starts the existing background closest-triangle mapping. Later `PreSkinningEvent` calls apply the published displacement mapping. If capture precedes Body snapshot publication, the normal Body-update integration task can consume it once the snapshot exists.

## Verification

- Source-level inspection confirms the prior missed-wakeup path and the new callback-to-worker-to-SKSE-task handoff.
- Windows/MSVC compilation and in-game collision verification were not available in this environment and remain required.
