# v112 (v0.4.0-rc1) - automatic detection of the hair collision mesh
- hair_detect.inl: judges the shapes on the player's face node by bones, FSMP XML and distance to the unmorphed body.
  Thresholds come from in-game surveys of HP2, KS Hairdos SMP and the Xing pack (values in docs/HOW-IT-WORKS.md).
- KS Hairdos SMP (VirtualHairCollision_<n>, BSDynamicTriShape) confirmed in game with the build v0.4.0-survey2.
- New [Hair] AutoDetect / Include / Exclude; warning when the collision mesh does not match the unmorphed body.
- The detection itself has not been tested in game yet.
