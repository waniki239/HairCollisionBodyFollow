# v106 — v0.2.18 (developed as v0.2.17-fix2-release-ini)

- `package.bat /release` now packs `HairCollisionBodyFollow.ini` from the source folder, the same
  file the default mode packs. It used to write its own two-line INI (`[Diagnostics]` /
  `Enabled=0`), left over from before `[Mapping]` and `[BodyChange]` existed, so release
  packages had an INI without the newer settings and their comments. The plugin does not add
  missing keys to an existing INI, so users could not see or change those settings.
- `/release` stops with an error if the source INI is missing or does not say `Enabled=0`.
- Plugin behavior is unchanged: the missing keys fell back to the same defaults
  (`RebuildOnWiderRestBody=1`, `SkipUnchangedWriteback=1`, `ProbeIntervalMs=1000`,
  `ConfirmWithoutNotify=1`).
- `RELEASE-CHECKLIST-JP.md` updated to match.
