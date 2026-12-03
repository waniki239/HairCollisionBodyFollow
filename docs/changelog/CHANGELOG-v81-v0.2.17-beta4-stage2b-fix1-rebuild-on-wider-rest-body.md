# v0.2.17 Beta 4 — Stage 2b: rebuild the FSMP mapping on a wider rest body

- A mapping built while only a partial armor body mesh was available (e.g. a cuirass 3BA with 10,573 vertices) maps collision vertices outside its coverage onto the nearest edge. Those coarse anchors/offsets used to be carried over unchanged when the nude body (18,436 vertices) appeared.
- `FsmpMappingSnapshot` now records the surface its anchors were built on (`anchorBaselineIsRest`, `anchorBaselineVertexCount`); `BodyDeformationSnapshot`/`ShapeState` record `baselineIsRest`.
- `BuildFsmpMapping` does not carry anchors over when the new Body has a validated unmorphed NIF rest shape that is wider than the previous anchor surface (or the previous anchors were built on a fallback surface). It then maps the authored collision positions onto the new rest shape (log mode `rebuild-wider-rest-body`).
- A rebuilt mapping is never rebuilt again for the same or a narrower Body; carry-over for ordinary Geometry swaps is unchanged.
- `WeightBodyVertexProbe.ini`: `[Mapping] RebuildOnWiderRestBody=1` (default on; 0 restores the previous carry-over behavior). Logged at startup.

## fix2

- When anchors are carried over to a narrower Body (e.g. nude -> cuirass body mesh), the recorded anchor-surface width becomes the smaller of the two. Their original positions are lost for vertices outside the narrower Body's coverage, so returning to a wider validated rest Body now rebuilds the mapping instead of keeping the snapped anchors.
