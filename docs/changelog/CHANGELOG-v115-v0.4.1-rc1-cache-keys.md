# v115 (v0.4.1-rc1) - cache keys
- Detection verdicts are kept per hair XML + shape name + vertex count (was: name + count). The XML files of all face shapes
  are used, because the collision mesh can be a head part without an XML of its own.
- Detection judges a mesh HCBF has already deformed by its authored positions.
- Fit cache also compares the hair and Body triangles. `[HCBF][FIT]` logs the largest vertex move.
- Not tested in game yet.
