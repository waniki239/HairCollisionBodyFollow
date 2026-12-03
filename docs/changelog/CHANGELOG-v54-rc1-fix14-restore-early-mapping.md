# v0.2.16 RC1 Fix14 — restore early Body baseline and mapping

- Revert Fix13's provisional initial-Body confirmation gate.
- Publish the first valid live 3BA Body snapshot immediately and allow FSMP
  baseline capture/mapping to begin against that same initial Body state.
- Keep `NotifyBodyUpdated()` as a normal deformation refresh. It no longer
  retroactively promotes a post-morph Body shape to the initial baseline.
- Retain Fix12's live-Geometry lifecycle behavior: detach/replacement invalidates
  the Body snapshot and mapping, while preserving the FSMP baseline for remap.
- Add per-snapshot Body deformation metrics: mean, median, p95, max and counts
  above 0.1/0.5/1/2/5 units. These describe Body displacement from its selected
  baseline; they are not FSMP tracking error or final Bullet collision error.
- Existing FSMP mapping-distance and immediate setter/getter verification logs
  remain separate and explicitly scoped.
- Diagnostic INI remains enabled by default (`Diagnostics.Enabled=1`).
