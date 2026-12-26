# v128 (v0.6.1-status3)
- v0.6.1-status2 checked in game: status lines correct, Papyrus ran the requests after 20-75 ms (441 ms right after a load).
- HCBF checks that `DynamicHDT.pex` has `ResetPhysics` before calling it. The game crashes on a call to a missing global function
  (found in the notes of Open Papyrus). Possible when an old `DynamicHDT.pex` overwrites FSMP's. No such report so far.
- Not tested in game.
