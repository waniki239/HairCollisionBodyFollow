# v0.2.17-beta4-stage2c-fix3
- Multi-partition rest baseline: vertices outside partition 0 (~2.4%, found to sit in the chest region where the morph is largest, mean ~3 units at weight 100) are no longer taken from the live surface. Their morph displacement is estimated from the 8 nearest known vertices (inverse-distance weighted by live position) and subtracted from the live position.
- Offline hold-out on 3BA (16469 verts): estimate error mean 0.3 / p95 ~0.8 vs 2-3 for the previous live fill.
- Found from test log: 71 of 447 chest-band collision anchors sat on triangles with unknown vertices (carried the morph into the baseline).
