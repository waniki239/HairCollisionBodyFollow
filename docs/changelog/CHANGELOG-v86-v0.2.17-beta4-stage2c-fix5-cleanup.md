# v0.2.17-beta4-stage2c-fix5 (cleanup; no behavior change with diagnostics enabled)
- PublishBodySnapshot: the deformation-metrics pass (all vertices, sort, percentiles) runs only when diagnostics are enabled.
- Removed dead code: g_bodyGenerationChangedAtNs / MarkBodyGenerationChanged (their only readers were removed in fix4). Updated the stale nif_rest_reader comment (multi-partition is supported).
- Rest-candidate cache is bounded (64 entries; cleared when full) to cap memory in long sessions.
- Added tests/nif_rest_reader: offline self-check for the NIF reader (no game/Python; see README-JP.txt there).
- The ini default stays `[Diagnostics] Enabled=1` on purpose while the plugin is still being validated.
