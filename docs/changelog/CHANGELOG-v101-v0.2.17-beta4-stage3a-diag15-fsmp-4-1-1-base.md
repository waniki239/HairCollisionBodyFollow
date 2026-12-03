# v101 — v0.2.17-beta4-stage3a-diag15-fsmp-4-1-1-base

Documentation and packaging only. No plugin code change.

- The FSMP fork `waniki239/hdtSMP64-HCBF` is based on upstream FSMP 4.1.1 (commit 2215ec3). The only difference
  between that commit and the previous fork base (`e52ad96`) is the CMake project version (3.0.0 -> 4.1.1).
  Both `hcbf-integration` and `hcbf-diagnostics` now carry `project(VERSION 4.1.1)` and a README header saying so.
- Docs that said "FSMP project version 3.0.0" now say 4.1.1 (README, RELEASE-MANIFEST, BUILD-WINDOWS,
  HCBF-FSMP-API-BASE, README-FIRST-JP). Plugin API versions are unchanged (2.1.0 product / 2.2.0 diagnostics).
