# v0.2.17-beta4-stage3a-diag1 — body-change probe (diagnostic only)
Purpose: find out whether RaceMenu / OBody morph edits are visible in the live Body vertex data and whether WBVPNative.NotifyBodyUpdated accompanies them, before designing generic "follow any body change" tracking.
- New `[BodyChange] ProbeIntervalMs` (default 1000, 100-60000, 0 = off; needs `[Diagnostics] Enabled=1`).
- Every interval (driven by the existing throttled FSMP-event scan, spacing never longer than 1 s) the selected Body's live vertices are read under the skin lock and hashed. When the hash differs from the previous probe a `[WBVP][BODYCHANGE]` line is logged: changed vertex count and mean/max displacement vs the previous probe, vs the tracked state (nonzero = a change WBVP has not picked up), partition-pointer change, time since the last change, time since the last NotifyBodyUpdated (-1 = never) and probe cost (us).
- Log-only: the probe never updates tracked state, publishes snapshots or touches FSMP. Tracking behavior is unchanged.
- Reset on game load / new game.
