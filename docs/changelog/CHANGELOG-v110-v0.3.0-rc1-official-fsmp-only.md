# v110 (v0.3.0-rc1) - official FSMP only
- proto5 confirmed in game with official FSMP 4.1.1 (Plugin API 2.0.0): load, body changes, armor swap, hair change in RaceMenu.
- Removed everything that needed the FSMP fork: pre-skinning capture and writeback, post-skinning diagnostics, the
  read-back check, HCBF_ANALYSIS_ONLY, [Mapping] SkipUnchangedWriteback, [FSMP] ForceRebuildMode, FSMP packaging.
  The last version with both methods is the branch fsmp-fork-4.1.1.
- include/FSMP/PluginAPI.h is now the unmodified official 4.1.1 header, so there is no fork detection and no vtable risk.
- Renamed official_rebuild.inl to collision_rebuild.inl. Its logic is unchanged.
- Documentation rewritten for official FSMP.
