# v0.2.16 RC1 Fix15 — defer initial mapping without losing the initial deformation

- Keep Fix13's initial mapping gate: no Body deformation snapshot or FSMP mapping is published until the morph owner calls `WBVPNative.NotifyBodyUpdated()` after initial body setup.
- Change the confirmation semantics: `NotifyBodyUpdated()` confirms readiness but does **not** overwrite the first-seen Body baseline with the current morphed vertices. This preserves the initial deformation delta instead of absorbing it.
- Retain the CPU-side Body baseline across selected Geometry detach/replacement. If the new Body has identical vertex count and triangle topology, restore the baseline by index.
- If topology changes, project the retained baseline surface onto the new live Body vertices using the existing BVH nearest-surface projection, subject to conservative mean/median/p95/max limits. If transfer is rejected, log the rejection and keep the new live mesh baseline rather than inventing a displacement field.
- Apply the same transfer path to selected Skin replacement, preferred Body upgrade, and in-place topology changes.
- Add Body deformation magnitude statistics (mean/median/p95/max and threshold counts) at snapshot publication. These are Body displacement metrics, not final FSMP/Bullet tracking error.
- Keep FSMP mapping-distance statistics and immediate setter/getter verification as separate metrics.
- Diagnostic INI remains enabled (`Diagnostics.Enabled=1`).

## Intended evaluation

This is an experimental merge of Fix13's deferred initial mapping and Fix10's baseline transfer, while retaining Fix12's live-Geometry lifecycle. It must pass both independent checks: initial FSMP-to-Body mapping quality and post-morph tracking behavior. A rejected surface transfer is explicitly visible in the log and must not be counted as a successful tracking result.
