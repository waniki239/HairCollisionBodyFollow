# v0.2.16 RC1 Fix16 Reference NIF Probe Fix5 — CommonLibSSE CMake linkage

- Added the documented `CommonLibSSE::CommonLibSSE` target link to `CMakeLists.txt`.
- This propagates CommonLibSSE-NG's public include directories and link dependencies to the plugin target.
- Kept `RE/B/BSModelDB.h` and the engine-owned `RE::BSModelDB::Demand()` loader; the header/API are present in the upstream CommonLibSSE-NG source.
- No custom header, copied ABI declaration, or manually constructed stream object was added.
- Reference remains `meshes\actors\character\character assets\femalebody_0.nif` only.
- Diagnostic-only; existing live Body tracking and FSMP writeback behavior remain unchanged.
- Compilation and in-game behavior have not been verified in this environment.
