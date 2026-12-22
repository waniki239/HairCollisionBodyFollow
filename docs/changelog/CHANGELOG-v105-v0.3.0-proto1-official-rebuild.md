# v105 (v0.3.0-proto1-official-rebuild) - prototype: works with official FSMP
- New rebuild mode (src/detail/official_rebuild.inl) for FSMP builds without the pre-skinning API: HCBF deforms a
  private copy of the player's hair collision mesh and asks FSMP to rebuild the player's physics once through the public
  Papyrus function DynamicHDT.ResetPhysics(player, false). FSMP internals are never written.
- The mode is chosen automatically. The HCBF fork of FSMP keeps using the pre-skinning path unchanged.
- Fix: official FSMP 4.2 (development) reports Plugin API 2.2 like the fork's diagnostics build, but has different
  functions in the same vtable slots. HCBF would have called the wrong one. Such builds are now recognized.
- INI: [FSMP] ForceRebuildMode=0, RebuildDelayMs=400.
- Added a GitHub Actions build (feature/** and ci/** branches; artifact only, no release).
- THIRD-PARTY-NOTICES.txt: corrected the CommonLibSSE-NG license.
- Known limits: every body change causes one physics rebuild. proto1 wrongly skipped head-part hair stored as
  BSDynamicTriShape; use proto2 or later. Not yet tested in game.
