# v137 (v0.6.3-calc1)
- The calculations that follow the body moved from main.cpp and collision_rebuild.inl to files of their own: mesh_types.inl,
  mesh_math.inl and body_mapping.inl. Moved only; no line was changed.
- New test `tests/follow`: uses these files with a made-up torso, without the game. It runs on GitHub before every build.
