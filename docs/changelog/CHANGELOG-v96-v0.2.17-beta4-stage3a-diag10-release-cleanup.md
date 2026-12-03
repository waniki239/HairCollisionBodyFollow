# v96 — v0.2.17-beta4-stage3a-diag10-release-cleanup

Release cleanup (deferred review items 4-7). No tracking, mapping, writeback or skip logic changed.

- (6) Removed the experimental switches `[BodyChange] ApplyProbeChanges` and `IgnoreNotify` (code, parser, default INI,
  config log line). The body-change probe stays as a diagnostics-only, log-only tool. `ConfirmWithoutNotify` stays as the
  legacy switch. `NotifyBodyUpdated` always acts on a call now; it is kept as an optional compatibility native.
  An old INI that still has the removed keys gets the existing one-time "unknown key ... ignored" warning.
- (7) The 45 s "initial Body still unconfirmed" warning no longer blames a missing `NotifyBodyUpdated`; it prints
  `confirmWithoutNotify` and the matching hint (3 s fallback / legacy wait).
- (5) The build tag is generated from `version.txt` by CMake (`src/build_tag.h.in` -> `generated/wbvp_build_tag.h`,
  `CMAKE_CONFIGURE_DEPENDS` on version.txt, validated with the same character rule as read-version.ps1).
  main.cpp logs `[WBVP] build tag: <version.txt>`; if the header is missing it logs `unknown`.
- (4) README.md, README-FIRST-JP.txt, WBVP-FSMP-INTEGRATION.md, RELEASE-MANIFEST.md, BUILD-WINDOWS.md updated for
  notify-free operation; old Fix13/Fix15 text marked historical.
- INI default `[Diagnostics] Enabled=1` is unchanged (to be decided at the very end).
- Not compiled here (no MSVC). New C++ is limited to removed lines, one changed log call and an `#include`.
