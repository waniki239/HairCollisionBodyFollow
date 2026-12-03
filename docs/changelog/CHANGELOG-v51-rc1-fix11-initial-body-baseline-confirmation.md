# v0.2.16 RC1 Fix11 — initial Body baseline confirmation

- Treat the first 3BA Geometry discovered from FSMP startup events as provisional.
- Do not build FSMP-to-Body spatial mappings until the first post-morph
  `WBVPNative.NotifyBodyUpdated()` confirms the settled Body on the UI task.
- If the provisional Geometry is detached before confirmation, discard it as a
  recovery candidate; do not transfer its baseline across the new topology.
- On confirmation, snapshot the currently refreshed 3BA vertices as the formal
  initial baseline, advance the Body generation, invalidate stale mappings,
  and queue FSMP integration using the already captured FSMP baseline.
- If the notification arrives before a usable selected Body snapshot exists,
  retain the confirmation request for the next successful Body update.
- No change to the normal post-confirmation deformation or writeback algorithm.
