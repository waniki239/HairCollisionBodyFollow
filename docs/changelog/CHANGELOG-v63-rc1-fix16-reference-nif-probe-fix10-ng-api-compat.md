# Fix10 - CommonLibSSE-NG API/layout compatibility

- Fixed Windows `min`/`max` macro leakage by defining `NOMINMAX` before the CommonLibSSE FetchContent subproject and before PCH compilation.
- Restricted the CommonLibSSE runtime build to Skyrim SE/AE (VR disabled). WBVP's supported game target is flat SE/AE; VR has a different `NiSkinInstance` layout and does not expose the flat critical-section member.
- Defined `EXCLUSIVE_SKYRIM_FLAT` before FetchContent so both CommonLibSSE and WBVP compile against the same flat `NiSkinInstance` layout.
- Updated `BSTriShape` vertex/triangle count reads to the current `GetTrishapeRuntimeData()` accessor rather than removed direct member names.
- Kept the `BSModelDB::Demand()` reference NIF load and `femalebody_0.nif` path unchanged.
- Kept diagnostic-only behavior (`WBVP_ANALYSIS_ONLY=ON`) and the Fix8/Fix9 `package.bat` baseline unchanged.

This is a source correction based on the exact CommonLibSSE-NG commit pinned by Fix9. The DLL has not been compiled or tested in-game in this environment; the user must rebuild to confirm.
