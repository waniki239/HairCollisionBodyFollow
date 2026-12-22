# v107 (v0.3.0-proto3-readback-check)
- proto2 confirmed in game with ForceRebuildMode=1 (RaceMenu hair, _HP2colWigMid): load, armor swap, weight changes.
- Diagnostics: with the HCBF fork of FSMP, ForceRebuildMode=1 and Enabled=1, HCBF reads back once per rebuild what FSMP
  holds and logs the difference to the written positions ([REBUILD][VERIFY]).
- Fewer rebuilds right after a load: RebuildDelayMs also waits for the hair mesh to settle.
