# v100 — v0.2.17-beta4-stage3a-diag14-fsmp-hcbf-branches

Documentation and packaging only. No plugin code change.

- FSMP fork renamed on GitHub: `waniki239/hdtSMP64-WBVP` -> `waniki239/hdtSMP64-HCBF`.
- New clean branches in that repository (both based on upstream `dev` e52ad96):
  - `hcbf-integration` — product branch, Plugin API 2.1.0 (`PreSkinningEvent` only).
  - `hcbf-diagnostics` — diagnostics branch, Plugin API 2.2.0 (adds `PostSkinningEvent`).
- Old branches `wbvp-integration`, `wbvp-pluginapi-2.2.0-final-collision-diagnostics`,
  `diag/hp2b-miniwig-trace`, `diag/broadphase-sphere-audit` are preserved as `archive/*` tags.
- `fsmp-patch/` removed (superseded by the `hcbf-diagnostics` branch). README, HCBF-FSMP-*.md,
  RELEASE-MANIFEST.md, BUILD-WINDOWS.md and README-FIRST-JP.txt now point to the new repository/branches.
- `scripts/HCBFNative.pex` is now the user-supplied compiled PEX (629 B) instead of the string-patched one
  mentioned in v99.
