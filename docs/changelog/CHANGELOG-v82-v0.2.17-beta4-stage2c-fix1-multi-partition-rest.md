# v0.2.17-beta4-stage2c-fix1 — multi-partition 3BA rest baseline

- nif_rest_reader: NiSkinPartition with several partitions is now parsed (all partitions walked; must end exactly at block end). The file vertex buffer is partition-0 local order; it is reordered to shape-wide order via partition 0's vertexMap. Vertices outside partition 0 (~2%) are marked unknown (`known[]`, `knownCount`).
- Comparison: edges/displacement use only known vertices; requires known fraction >= 0.9 plus the existing vertex-count and edge-ratio checks (no triangle hash for multi-partition).
- Baseline: unknown vertices are filled from the live surface. Log shows `partial(multi-partition: known=N/M, no triangle hash)`.
- Diagnostic log gains `knownFraction=`.
- Offline-verified on 28 partitioned NIFs (checksum equals Python reference; truncated files rejected).
