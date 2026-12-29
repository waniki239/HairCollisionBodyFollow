# v0.7.0-test3

After an external review of v0.6.3:

- Hair detection: a "too far" verdict belongs to one Body generation instead of a vertex count, all verdicts are cleared on load, and a distance test that was started before the load drops its result.
- Hair detection reads the skin partition under the skin lock and keeps it alive while it is used.
- The check whether FSMP rebuilt the player's physics needs Bullet 3.x (the array layout is the same in 2.89, 3.17, 3.24 and 3.25).
