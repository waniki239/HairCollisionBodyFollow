# v94 — v0.2.17-beta4-stage3a-diag8

- After the initial Body is confirmed, the FSMP-event-triggered selected-Body identity check may run
  every 250 ms instead of 1000 ms (`kConfirmedScanIntervalMs`). Before confirmation the 1000 ms spacing
  for the discovery scan is unchanged. This shortens the delay before a rebuilt Body (weight change) or
  replaced Body (armor swap) is noticed from at most ~1 s to ~0.25 s.
- `TreeContains` (used by that check) now first walks the selected Geometry's parent chain up to the
  player root (a few pointer reads) and only falls back to the full tree walk when the chain does not
  reach the root. Result is unchanged; the common attached case no longer allocates or traverses the
  player's whole 3D tree on the game thread, which pays for the 4x higher check rate.
- Log text "initial Body tracking confirmed after NotifyBodyUpdated" is now
  "initial Body tracking confirmed" (it also appears when ConfirmWithoutNotify confirmed it).
- Diagnostics note: a [FINAL] export with a large vertexError right before the first-writeback line of a
  newly created FSMP body is a capture-ordering artifact (mapping published between PreSkinning and
  PostSkinning of the same step), not a collision error.
