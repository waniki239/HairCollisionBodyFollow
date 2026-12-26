# v131 (v0.6.1)
- Release version of v0.6.1-status5. Only the version text and the documents changed.
- v0.6.1-status5 checked in game: player, Aela (baked hair, offset and mapping as in status3) and Abiona. The crash itself was
  not reproduced here.
- Later: read bones safely in hair detection and coordinate offset too (baked hair's bones are not in the actor's 3D); do not say
  OK when the mapped mesh is far from the body; on FSMP 4.2.0 use `reloadActorPhysics` instead of Papyrus; read rest NIFs on the
  worker thread; outfits with a partial body.
