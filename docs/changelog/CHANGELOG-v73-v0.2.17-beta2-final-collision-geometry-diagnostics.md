# v0.2.17 Beta 2 — final collision geometry diagnostics

- Adds an FSMP Plugin API 2.2.0 read-only post-skinning event. The FSMP project version remains 3.0.0; this is an interface-version increment only.
- Aligns the WBVP source folder and build documentation with `v0.2.17-beta2`; `version.txt` is the full package version, while CMake and vcpkg retain numeric `0.2.17`.
- FSMP maintains an atomic post-skinning listener count. If no plugin has registered, the candidate-body notification loop and event construction/dispatch are skipped entirely; no diagnostic-specific per-body work is performed on the normal FSMP path.
- WBVP registers its post-skinning listener only when `[Diagnostics] Enabled=1`. Setting it to `0` keeps WBVP's deformation listener active but opts out of final-collision diagnostic notifications.
- The event is emitted by `CollisionDispatcher::dispatchAllCollisionPairs()` after candidate bodies have updated `m_vpos` and triangle collider AABBs, and after any companion point-collider shapes required by triangle-vs-triangle pairs have updated, immediately before FSMP continues its BVH/narrowphase checks. The event is emitted only for bodies in broadphase-selected candidate pairs; no event is emitted when the body is not being processed by narrowphase that frame. Bodies not selected for a collision pair are not emitted for that frame because their exact narrowphase shape is not consumed.
- WBVP captures the final collision vertex positions, point colliders, triangle colliders, effective margins/penetration, and per-collider AABBs into fixed buffers on the physics callback. CSV writing and summary logging occur later on the SKSE task thread.
- Vertex accuracy compares the actual final collision position against the expected Body-surface-plus-offset position transformed through the same FSMP bone weights/transforms.
- No FSMP collision algorithm, WBVP tracking/writeback algorithm, or physics behavior is changed. The patch only exposes read-only snapshots at the existing post-update boundary.
- Contact-result diagnostics (contact points/depths/manifolds) are explicitly out of scope.
- Requires the companion FSMP source patch `FSMP-PluginAPI-2.2.0-collision-geometry-diagnostics.patch` and a matching FSMP build. With FSMP API 2.1, WBVP deformation remains enabled but final geometry diagnostics are unavailable.

## Verification

Static source checks and archive validation only. Windows/MSVC build and in-game verification remain required.
