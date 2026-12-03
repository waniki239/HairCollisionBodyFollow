# WBVP v0.2.15 — raw skin-partition triangle diagnostics

## Purpose

The v0.2.14 topology export reported 848 invalid local triangles for `_HP2colWigMid`, but the export discarded those raw index triples. That did not provide enough evidence to distinguish an invalid `triList` from an incorrect assumption about its index domain.

## Changes

- Keep the existing partition-local interpretation and safety checks unchanged.
- Add `WBVP_<shape>_triangles_raw.csv`, which exports every raw `triList` triangle before filtering.
- For each triangle, record `part.vertices`, `NiSkinPartition::vertexCount`, all three raw indices, whether all three fit the partition-local range, whether all three fit the whole-partition vertex range, and the `vertexMap` results when safe to read.
- Record whether `buffData->rawIndexData` is present, without dereferencing it or assuming its layout.
- Log aggregate counts for the two candidate index ranges.
- No mapping, deformation, callback, or scheduling behavior is changed. No index reinterpretation is introduced.

## Verification status

- Source-level review completed.
- Windows/MSVC compilation and in-game verification have not been performed in this environment.
- The next in-game run should provide the raw CSV needed to establish the actual index domain before any functional topology change is made.
