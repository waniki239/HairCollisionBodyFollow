# v0.7.0-armor4 (prototype, separate branch)

- Fixed: after an outfit change the hair collision (or the body) could no longer be found although it was still there, so the hair kept passing through the body. When a node of the character had an empty slot, its last children were skipped.
- The hair collision is also looked up directly on the head.
