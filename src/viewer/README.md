# Collision viewer (developer tool)

Lives only on the branch `tool/collision-viewer`. **Never merge it into `main` or a `feature/` branch, and never release it.**

Key (`[Viewer] Key=` in the INI, default ScrollLock): front faces, all faces, the shape without HCBF, off. Colour: distance to the Body (0 green, 1 yellow, 3 or more red).
FSMP adds the shape's margin, which is not shown.

Branches: `feature/v0.8.0` holds the plugin itself, `tool/collision-viewer` is the same plus this folder. Merge from feature to tool,
never the other way round. The build of `feature/**` stops when it finds the viewer or a hook.
