# v116 (v0.4.1-rc2) - remap anchors on the unmorphed Body
- Reported in game with rc1: Xing hair sank into the body after hair A -> hair B -> body change -> hair A.
- Cause (since v0.3.0): the mapping kept per hair stores its anchors as live positions of the Body shape at that time. After the
  Body was morphed while another hair was worn, these old positions were projected onto the new shape. Log of the report:
  mode=remap-preserved-anchor median=0.5382 p95=2.6066 max=4.7353 (should be about 0 on the same Body mesh).
- Fix: every anchor also keeps its point on the unmorphed Body (restBodyPoint). When both Bodies have a validated rest shape,
  the remap runs between the rest shapes (mode=remap-rest-anchor), so the current morph does not matter. The live remap stays
  as a fallback for Bodies without a rest shape.
- Otherwise rc1 in game: Koralina, Xing (first use), KS VirtualHairCollision_1/_3/_4 and _HP2BcolWigFull followed without errors.
- Not tested in game yet.
