# v127 (v0.6.1-status2)
- The log shows how long Papyrus took to run `DynamicHDT.ResetPhysics` (warning from 2 s), and a WAITING status while it has not.
  Reason: a user saw the change only after about a minute, but at once with `smp reset`, which does not go through Papyrus.
- Measuring only: the rebuild request itself is unchanged. Not tested in game.
