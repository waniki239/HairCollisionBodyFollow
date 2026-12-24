# v119 (v0.5.0-bhunp2) - BHUNP checked offline, multi-partition bodies fixed
- BHUNP meshes read (Ver 1 to 4, Nevernude, built ygnord body): shape "BaseShape", one partition, torso bones present, rest
  shape readable. Hands ("Hands") and feet ("Feet") are not mistaken for the body.
- Fixed: a body with several skin partitions (many bikini-type 3BA outfits) was read in the wrong vertex order, about 84 % of
  the vertices. The vertex data is one shape-wide buffer; vertexMap only lists what a partition uses. The old code placed the
  buffer through vertexMap, in the live mesh and in the NIF, so both agreed with each other and the check passed.
  Calculated for one real morph: collision error up to 1.6 (KS) and 2.0 (Koralina). The fit was worse too (median 0.40
  instead of 0.16). Single-partition bodies were never affected.
- The separate estimate for vertices outside partition 0 is gone; the NIF gives all of them.
- Fit: a mesh also counts as built for another shape when the 90th percentile distance is above 0.5, not only the median above
  0.3. Hair built for 3BA can match most of BHUNP but not the breasts. `[HCBF][FIT]` logs both.
- Offline fit to BHUNP Ver 4 (median / 90th percentile): KS built on 3BA 0.374 -> 0.046 / 2.401 -> 0.079, Koralina
  0.813 -> 0.121 / 1.892 -> 0.317, no flipped triangles.
- Not tested in game yet.
