# v0.2.17 Beta 4 — Stage 2a: Body baseline from the unmorphed NIF rest shape

- New `AssignBodyBaseline()` (rest_baseline_diag.inl) replaces every `baselineVertices = <live surface>` site in body_tracking.inl (new shape, skin replaced, preferred upgrade, topology change).
- The baseline is the 3BA vertex set of the worn slot-32 body NIF (`_1` is the authored reference, `_0` only a fallback), read through BSResourceNiBinaryStream and parsed by nif_rest_reader.inl.
- It is used only when it validates against the live Body: vertex count, triangle-list hash and edge-length ratio (median 0.5-2, p99 < 5). Otherwise the previous behavior (live first-seen surface) is kept and one WARN is logged per live topology.
- FSMP mapping, anchor carry-over across Geometry swaps, writeback and generation handling are unchanged. A loaded-with-weight save now maps the collision against the unmorphed 3BA, so the collision follows the morph from the first writeback.
- Add a single WARN when `WBVPNative.NotifyBodyUpdated` has not arrived 45 s after the first Body candidate (UI thread; reset on load/new game; never confirms automatically).
- `[WBVP][REST]` diagnostics from Stage 1 are kept.

## fix2

- Search every worn biped object (slot 32 first, addon and part models, `_1` then `_0`) for a NIF whose `3BA` shape validates against the live Body, instead of slot 32 only.
- Accept shapes with several skin partitions: only the shape-wide vertex buffer is used; validation then relies on vertex count and edge-length ratios (no triangle hash). Logged as `validation=weak(multi-partition,no triangle hash)`.

## fix3

- Do not log `not usable: open failed` / `shape not found` for worn pieces that are not body meshes (rings, lanterns, ...). Real parse failures are still logged.
