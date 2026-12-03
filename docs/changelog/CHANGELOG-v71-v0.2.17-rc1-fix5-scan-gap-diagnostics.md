# v0.2.17 RC1 Fix5 — lifecycle scan and FSMP gap diagnostics

- After initial Body confirmation, throttled FSMP lifecycle checks no longer copy all skinned meshes on every retry. They verify that the selected Geometry remains attached and compare its current Skin/partition identity; the unchanged path performs no vertex/triangle copy. A full tree scan remains available for initial discovery and detach/recovery.
- If the selected Geometry remains attached but its Skin or partition identity changes, only that selected Geometry is refreshed.
- Expanded the one-shot FSMP-GAP comparison to cover a missing/stale Body snapshot, tracking-epoch mismatch, owner mismatch, and Body-generation mismatch when the previous mapping for the exact FSMP body is still available. The log now identifies the gap reason. This remains diagnostic only and does not reset or write positions. If no previous mapping/baseline exists, retained-position comparison is not possible.
- Removed unused `directxtk` and `rapidcsv` manifest dependencies after confirming there are no source includes or symbol references; retained `directxmath` for CommonLib/RE header compatibility.
- Clarified that the morph owner must notify after initial setup, every morph update, and every load/new-game initialization once Body visuals are ready.
- Added `package.bat /release` to produce an install ZIP with diagnostics disabled (`Enabled=0`). Plain `package.bat` retains the development diagnostic profile (`Enabled=1`).
- No change to the Body-to-FSMP mapping algorithm, triangle/barycentric correspondence, offsets, or normal writeback formula.

Build/game verification has not been performed in this environment.
