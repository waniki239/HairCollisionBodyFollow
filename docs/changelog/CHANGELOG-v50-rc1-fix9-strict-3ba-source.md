# v0.2.16 RC1 Fix9 — strict 3BA source selection

- Restrict Body-source recognition to the exact Geometry name `3BA`.
- Make `3BA` the only preferred Body source. `Body [Ovl0]` and `Body [SOvl0]` can no longer win initial selection or act as fallback sources.
- Emit a diagnostic log when a RaceMenu `Body [...]` alias is encountered and rejected as a deformation source.
- Update README runtime behavior and document why Fix8 did not solve the initial-selection issue.
- Leave FSMP event capture, mapping generation, barycentric displacement, and mapped writeback logic unchanged.
- Based on diag12: Fix8 selected `Body [Ovl0]` at generation 1 even though a separate `3BA` Geometry was subsequently detected. No detach/rebuild event was present in that capture.
