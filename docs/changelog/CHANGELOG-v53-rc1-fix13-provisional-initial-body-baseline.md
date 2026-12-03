# v0.2.16 RC1 Fix13 — provisional initial Body baseline confirmation

- Treat the first discovered exact `3BA` Geometry as a provisional candidate.
- Do not publish the initial Body snapshot or start FSMP mapping before the first
  `WBVPNative.NotifyBodyUpdated()` notification.
- On that notification's UI task, sample the currently selected live Geometry and
  establish its current vertices as the formal initial baseline.
- If the provisional candidate detached before confirmation, rediscover the
  current live `3BA` candidate before confirming.
- After confirmation, retain Fix12 live-Geometry/Skin replacement handling and
  the existing deformation and FSMP writeback algorithms unchanged.
- This requires the morph/body MOD to notify WBVP after its initial visual setup,
  not only after later user-triggered weight changes.
