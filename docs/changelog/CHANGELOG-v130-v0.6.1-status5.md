# v130 (v0.6.1-status5)
- v0.6.1-status4 was wrong for hair baked into a face file: its bones are not part of the actor's 3D, so the check called them
  gone. The coordinate offset was lost and the collision mesh ended up far off (Aela: moved by 68 units, fit took 58 s).
- The check is now used only where the crash happened, the `[HCBF][BODY]` log line. Hair detection, coordinate offset and body
  selection are the same code as in v0.6.1-status3.
- Not tested in game; the crash was not reproduced here.
