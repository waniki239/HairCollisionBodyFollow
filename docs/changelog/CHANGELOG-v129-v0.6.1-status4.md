# v129 (v0.6.1-status4)
- Fixed a crash (v0.5.0 to v0.6.1-status3). While no supported body was worn, HCBF read the bone names of every other mesh of the
  actor for the `[HCBF][BODY]` log line. A mesh does not own its bones: a leftover RaceMenu overlay still listed a bone that was
  gone. Reported with v0.6.0 on Skyrim 1.7.104, map open with Skyrim Souls RE.
- Bones are now read only while they are part of the actor's current 3D, everywhere (body, hair detection, coordinate offset).
  Overlays are skipped for the log line.
- v0.6.1-status3 checked in game with FSMP 4.1.1 and 4.2.0 beta 2, two followers at once and a helmet put on and taken off.
- Not tested in game; the crash was not reproduced here.
