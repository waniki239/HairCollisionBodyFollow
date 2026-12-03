# WBVP v0.2.2 — capture identity and mapping validation

## Changed

- FSMP baseline capture suppression now keys on the FSMP body identity metadata: `bodyId`, `ownerFormId`, `vertexCount`, `usesBoundingSphere`, and the bounded body name. A same-`bodyId` event with changed metadata can trigger a fresh baseline capture.
- Mapping construction rejects non-finite Body baseline coordinates and FSMP baseline positions, out-of-range Body triangle indices, invalid final closest-point results, invalid barycentric weights, and incomplete mappings. Invalid per-triangle candidates are skipped and counted in the mapping summary.
- The exact all-triangle closest-point search and barycentric interpolation algorithm are unchanged.
- Mapping summary logs now include mean, median, p95, maximum surface distance, and counts above 1, 2, 5, and 10 distance units.
- The pre-skinning callback checks the mapped triangle, barycentric weights, Body displacement values, and final output. If an individual mapped vertex encounters invalid data, it is restored to its captured FSMP baseline instead of writing a non-finite coordinate. A warning is queued atomically and emitted only once by the worker thread; the physics callback does not perform log I/O.

## Compatibility and behavior

- No FSMP API changes. This still requires the matching WBVP-enabled FSMP Plugin API 2.1.0 fork.
- The one-active-mapping architecture is unchanged. This update does not add concurrent per-body mapping support.
- Normal finite inputs follow the same baseline-plus-interpolated-displacement path as v17.

## Verification status

- Source-level review and whitespace/diff checks completed.
- Windows/MSVC build and in-game regression testing are still required.
