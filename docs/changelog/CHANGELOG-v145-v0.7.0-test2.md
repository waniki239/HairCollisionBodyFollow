# v0.7.0-test2

- Includes v0.6.3.
- One tree walk for every search (`scene_walk.inl`), tested in `tests/follow` with stand-in nodes: empty child slots, changed outfit, hair removed and put back, two shapes with the same name.
- `[HCBF][CHECK]` warns when a known or formerly followed hair collision is on the character for 5 s without being followed.
- The shapes on the head and in the hair slots are listed when no collision mesh can be used.
- `[HCBF][BODY]` no longer needs the bones (the lookup found none in a test) and lists the largest shapes in the body slot.
