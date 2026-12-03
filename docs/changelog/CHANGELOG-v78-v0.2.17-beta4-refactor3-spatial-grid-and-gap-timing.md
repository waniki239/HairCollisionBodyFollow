# v0.2.17 Beta 4 — Refactor 3: exact Body triangle spatial grid and lifecycle timing

- Add a uniform spatial grid over Body triangle AABBs for nearest-point mapping construction.
- Keep the existing Ericson closest-point-on-triangle calculation as the narrow phase.
- Expand grid-cell shells until the lower bound to every unvisited cell is strictly greater than the best exact distance; preserve the exhaustive scan's lowest-triangle-index tie break.
- Route oversized triangles through a conservative always-tested list. Fall back to the exhaustive reference scan for invalid grid coordinates or queries that exceed the bounded shell search.
- Keep same-generation barycentric reuse unchanged; build/query the grid only for initial mapping or preserved-anchor remapping.
- Add timing diagnostics for grid construction, nearest-triangle search, mapping worker queue/start/publish, Body-generation-change-to-publish, Body-snapshot-to-publish, and first writeback after mapping publication.
- Timing instrumentation is observational only; it does not change writeback eligibility or lifecycle behavior.
- Update `package.bat` so distribution ZIP names carry `-refactor3`.

## Offline validation

- Actual `spatial_grid.inl` compiled in a standalone C++23 harness using the same closest-point routine and exact source helper.
- Initial mapping test: 1,446 FSMP points against 19,910 Body triangles. Exhaustive and grid results matched for all 1,446 triangle IDs, all squared distances, and all closest points. Native benchmark: 0.6478 s exhaustive vs 0.0010 s grid construction + 0.0184 s query (33.3x total speedup).
- Preserved-anchor remap test: same 1,446 anchors against replacement Body positions/topology. All 1,446 triangle IDs, squared distances, and closest points matched. Native benchmark: 0.6000 s exhaustive vs 0.0011 s grid construction + 0.0155 s query (36.1x total speedup).
- Grid construction was approximately 1 ms in the standalone benchmark. Timing is hardware/compiler dependent and is not a Windows/MSVC plugin benchmark.
- Python prototype results were also checked, but the C++ harness compiling the actual source helper is the primary correctness/performance validation.
- Windows/MSVC plugin build and Skyrim in-game testing were not performed in this environment.
