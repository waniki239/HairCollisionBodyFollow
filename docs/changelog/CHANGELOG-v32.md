# WBVP v0.2.16 — shape-wide Body triangle indices

## Evidence

The v0.2.15 in-game diagnostic archive for `_HP2colWigMid` contains 1,702 raw
triangles across three partitions. For each partition, every distinct raw
`triList` index is present in that partition's `vertexMap`-derived
`shape_index` set, and every raw index is below the shape-wide
`NiSkinPartition::vertexCount` (898). Many raw indices exceed the corresponding
`part.vertices` count (553, 368, and 36). This establishes that the observed
`triList` values are shape-wide indices for this mesh, not partition-local
slots.

## Changes

- `CopyTriangles` now treats each raw `triList` entry as a shape-wide index.
- Validate each index against `NiSkinPartition::vertexCount`.
- Build a per-partition membership table from `vertexMap` and require each
  triangle index to be represented by that partition.
- Copy the raw shape-wide indices directly into the Body triangle list. Do not
  apply `vertexMap` a second time.
- Update the diagnostic `triangles.csv` export to resolve local slots from the
  inverse `vertexMap` only for its `local_*` columns.
- Keep `triangles_raw.csv` unchanged for before/after comparison.
- No FSMP callback, event, Papyrus, baseline, mapping, deformation, or
  scheduling behavior is changed.

## Expected result

For the tested `_HP2colWigMid` mesh, all 1,702 raw triangles should pass
shape-wide range and partition-membership validation. This is an expected
result derived from the supplied diagnostic CSVs, not yet an in-game result.

## Verification status

- Source and diagnostic CSV cross-check completed.
- Offline validation of all 1,702 triangles against the per-partition
  `vertexMap` sets completed.
- Windows/MSVC compilation and in-game verification have not been performed
  in this environment. Build and test before treating the runtime result as
  confirmed.
