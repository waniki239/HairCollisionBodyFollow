# v124 (v0.6.0-follower2)
- v0.6.0-follower1 checked in game with 3BA followers (skin-worn SMP hair, KS wig, body changes, outfit changes): no errors.
- Hair baked into an NPC's face file (checked offline with a face made by SMP Hair Auto 1.5.0):
  - names containing `VirtualHairCollision` are accepted (`SMPA_VirtualHairCollision_2`), except the male and UBE variants;
  - a mesh authored relative to the head is moved into the Body's coordinates through a shared bone and written back in its own.
    Offline: offset (0, -1.55, 120.34), then 0.0002 median distance to 3BA. Hair and wigs seen so far need no conversion;
  - the XML is read from the face file (Skyrim LE format too), and the bone test is relaxed for baked meshes.
- Not tested in game when built; see the end of this file.
- Checked in game afterwards: Aela with a face file made by SMP Hair Auto 1.5.0. Offset, mapping (0.0002) and one body change as
  computed offline; head, hair and head collider ignored. Documents updated for v0.6.0.
- Still open: two or more followers at once, SMP hoods and helmets.
