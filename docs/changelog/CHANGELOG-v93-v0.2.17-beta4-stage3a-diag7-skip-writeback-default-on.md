# v93 — v0.2.17-beta4-stage3a-diag7

- `[Mapping] SkipUnchangedWriteback` now defaults to 1 (ini, auto-generated ini and built-in default).
  diag6 measurements (about 50 PreSkinning events/s): writeback cost 10-11.6 ms/s -> 0.2-0.33 ms/s,
  restores=0, no auto-disable, post-update vertexError unchanged (~2e-6).
- Set `SkipUnchangedWriteback=0` to write every vertex on every step again. Nothing else changed.
