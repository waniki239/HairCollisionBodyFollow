# v121 (v0.6.0-wig1)
- Player wigs: equipment worn in the hair, long hair, head, circlet or ears slot is examined like RaceMenu hair. KS wigs keep
  their collision in a separate armor addon (slot 41, shape `VirtualBody`, shared `VirtualCollision.xml`).
- The addon worn in the body slot is never examined. A wig shape must be listed in an FSMP XML and be invisible.
- RaceMenu can morph a wig's collision itself (BODYTRI), so its unmorphed positions are read from its NIF.
- `[Hair] Wigs=0` turns this off.
- Checked offline: all four KS wig collisions (default build) lie on the unmorphed 3BA (100 % within 3 units).
- Not tested in game yet.
