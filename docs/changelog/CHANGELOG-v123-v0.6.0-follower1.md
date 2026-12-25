# v123 (v0.6.0-follower1)
- Followers: living female teammates within 4096 units (kept up to 5120) are tracked like the player, up to `[Followers] Max` (4).
  `[Followers] Enabled=0` turns it off. Other NPCs are never touched.
- All per-actor state moved into `ActorTrack` (`actor_track.inl`); the player is the default track, so its path is unchanged.
- Physics rebuilds: one actor at a time, the player first, at least 1 s before a follower's rebuild.
- Log: lines of a follower start with `<name>`. New `[HCBF][TIMING]` line: longest frame after a rebuild.
- Not tested in game. v0.6.0 (wigs only) was not released.
