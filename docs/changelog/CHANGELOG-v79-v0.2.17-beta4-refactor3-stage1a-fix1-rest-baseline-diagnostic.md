# v0.2.17 Beta 4 — Refactor 3 / Stage 1a fix1: rest-baseline NIF diagnostic

- Add `src/detail/nif_rest_reader.inl`: engine-independent, bounds-checked reader for the unmorphed vertices/triangles of a skinned BSTriShape (Skyrim SE NIF, BS stream 100).
- Add `src/detail/rest_baseline_diag.inl`: resolve the worn slot-32 ArmorAddon model (`PlayerCharacter::GetActorRuntimeData().biped`), read the `_1`/`_0` NIFs through `BSResourceNiBinaryStream`, parse shape `3BA`, and compare with the live Body (vertex count, triangle hash, edge-length ratio, displacement). Logged with the `[WBVP][REST]` prefix, once per live geometry, on the UI thread.
- Diagnostic only: baseline, mapping and writeback behavior are unchanged.
- fix1: use `GetActorRuntimeData().biped` (biped is not a direct PlayerCharacter member in this CommonLibSSE-NG).
- Log a build tag at load; `package.bat` ZIP names carry `-refactor3` after the version.txt label (`v0.2.17-beta4-stage1a-fix1`).
