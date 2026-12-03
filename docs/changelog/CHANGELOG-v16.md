# WBVP v0.2.0 — FSMP collision deformation integration

## Added

- Connect to FSMP Plugin API 2.1.0 via SKSE `MSG_STARTUP`.
- Register a pre-skinning listener and target the player's `colWigMid` body.
- Capture the compacted FSMP skin-position baseline after FSMP has completed body construction and vertex compaction.
- Capture Body surface triangles using `NiSkinPartition` local indices remapped through each partition's `vertexMap`.
- Build exact all-triangle nearest-surface / barycentric mappings on the worker thread (not a centroid shortlist).
- Publish immutable Body and mapping snapshots through a reader-counted, lock-free read-side snapshot store. The physics callback does not acquire a mutex or allocate.
- Apply each FSMP collision vertex as `captured baseline + interpolated Body displacement`; no cumulative delta is used.
- Export the runtime FSMP-to-Body triangle/barycentric mapping CSV for diagnosis.
- Log successful deformation callback pass counts from the background worker rather than from the physics callback.
- Track Body topology generation, FSMP body instance identity, owner FormID, and bounding-sphere mode.
- Prefer `Body [..Ovl0..]` as the displacement source and use `3BA` only as a fallback.

## Preserved

- Existing v15 topology/partition diagnostics and CSV exports.
- Existing polling and transform logging.
- Official FSMP 2.0.x compatibility is not silently emulated; deformation is disabled unless API 2.1.0 or later within major version 2 is available.

## Not yet verified

- Full MSVC / Windows CMake build.
- Actual FSMP 2.1.0 DLL and WBVP DLL loading together in Skyrim.
- In-game verification of the first captured `colWigMid` vertex baseline and deformation response.
