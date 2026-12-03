# v92 — v0.2.17-beta4-stage3a-diag6

- New `[Mapping] SkipUnchangedWriteback` (default 0 = unchanged behaviour). When 1, the full
  per-vertex collision writeback is skipped while the mapping/Body identity (pointers, tracking
  epoch, generation, revision) is unchanged, and
  - the last full write is younger than 1 s (a full rewrite always happens at least once a second),
  - the body's events were not absent for more than 250 ms (pause/resume, load, no collision pairs),
  - 12 evenly spread sample vertices still hold the values written last time.
  Any failed check rewrites every vertex. After 8 sample mismatches (FSMP does not retain the written
  positions) the skipping disables itself for the session (WARN `[WBVP][WRITEBACK] ... auto-disabled`).
  The first verification write (`g_writebackVerificationState`) is always a full write.
- New diagnostic log `[WBVP][WRITEBACK]` every ~10 s (diagnostics only, both modes): counts per second,
  average/max microseconds of full writes and skips, restores, and total cost in ms per second.
  Statistics are atomics updated in the PreSkinning callback and printed from the lifecycle UI task
  (the callback itself never logs).
- Per-body skip state lives in 8 fixed slots keyed by FSMP body id (no allocation, no lock).
- Everything else unchanged. `[Diagnostics] Enabled=1` and `ConfirmWithoutNotify=1` defaults kept.
