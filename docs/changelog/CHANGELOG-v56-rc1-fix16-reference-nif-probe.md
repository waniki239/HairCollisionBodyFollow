# v0.2.16 RC1 Fix16 — fixed reference NIF probe

- Added one-time loading of `meshes\actors\character\character assets\femalebody_0.nif` through Skyrim `BSStream`.
- Copies the largest BSTriShape's positions and triangles into plugin-owned storage, preferring its skin partition and falling back to BSGraphics CPU buffers.
- Logs whether the fixed NIF can be read and whether the live 3BA Body has matching vertex count/topology; when counts match, logs indexwise delta statistics.
- This is diagnostic-only. Existing Fix15 baseline selection, mapping and FSMP writeback behavior are unchanged until the NIF/live correspondence is validated in-game.
- `diag=1` remains the default.

## Fix2 - NiStream header compatibility

- Replaced stack-allocated `RE::BSStream` with its `RE::NiStream` base for reference NIF parsing. The installed CommonLibSSE header only forward-declares `BSNodeReferences`; instantiating `BSStream` forces `NiPointer<BSNodeReferences>` cleanup code to compile while that type is incomplete. `NiStream` exposes the same `Load3`, object list, and error fields used by this diagnostic path, without that incomplete member. Runtime loading of the target Skyrim NIF must still be confirmed in-game.
