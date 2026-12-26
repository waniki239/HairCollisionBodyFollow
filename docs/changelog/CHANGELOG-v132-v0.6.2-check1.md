# v132 (v0.6.2-check1)
- FSMP 4.1.1 rebuilds only the first skeleton it registered for an actor. Both of the player's skeletons count as distance 0 when
  FSMP sorts, so the order stays as registered: if the first-person one came first, every rebuild misses the hair.
- HCBF now compares FSMP's objects before and after a rebuild of the player. If none was replaced, it runs `smp reset`, at most
  every 10 s. Only with Plugin API below 2.2; FSMP 4.2.0 rebuilds all skeletons.
- Seen in v0.6.1: hair floating in the old body shape, although the mesh was written and Papyrus had run the request.
- Not tested in game.
