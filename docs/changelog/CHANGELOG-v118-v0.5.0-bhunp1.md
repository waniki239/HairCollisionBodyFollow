# v118 (v0.5.0-bhunp1) - experimental BHUNP support
- A body shape named "BaseShape" is followed too. `[Body] BHUNP=0` turns it off. 3BA is preferred when both are worn.
- "BaseShape" is a common name, so the shape must carry torso bones (Spine2 and Pelvis or breast bones).
  Plain CBBE may use the same name and may then be followed as well; that is not tested or supported.
- The rest shape is read from the worn NIF under the live shape's own name (was: always "3BA").
- `[HCBF][BODY]` logs the torso shapes that were found when no supported body is worn.
- Not tested in game. No BHUNP mesh was available, so the name comes from the documentation of Dynamic Clipping Fix.
