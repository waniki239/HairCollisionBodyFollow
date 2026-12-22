# v106 (v0.3.0-proto2-headpart-hair)
- Rebuild mode now handles hair chosen in RaceMenu (face-gen head parts): positions are written to dynamicData for
  BSDynamicTriShape and to a private skin partition copy for BSTriShape, the same buffers FSMP reads.
- If the game rewrites the mesh after HCBF, it is restored; at most five times per body change.
- Not yet tested in game.
