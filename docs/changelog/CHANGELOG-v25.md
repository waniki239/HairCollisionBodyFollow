# WBVP v0.2.9 — FSMP pre-skinning writeback verification

## Changed

- Added a one-shot verification on the first successful mapped FSMP deformation pass.
- After each `setSkinPosition()` call in that pass, WBVP immediately calls `getSkinPosition()` and compares the returned position with the exact position supplied to the setter.
- Aggregated write count, finite readback count, mean error, RMS error, maximum error, and count above `1e-5` are reported by the existing worker thread. No logging, allocation, or blocking was added to the physics callback.
- Existing Body sampling, mapping, deformation formula, baseline handling, and Papyrus notification flow are unchanged.

## Scope / limitation

This verifies that FSMP's pre-skinning `m_skinPos` input buffer accepts the positions written by WBVP. In the matching FSMP integration source, `getSkinPosition` reads `m_vertices[index].m_skinPos`, while `setSkinPosition` writes that same field; the callback is then invoked immediately before FSMP performs normal bone skinning. Therefore this is a writeback/API-path check, not an independent measurement of the final post-skinning Bullet collision vertices. A separate post-skinning observation point would be required for that stronger end-to-end measurement.

## Verification

- Source-level inspection completed against FSMP integration commit `50f513003a2295f659fd739640475ce7841ca4c1`.
- Windows/MSVC build and in-game runtime measurement have not been run here.
