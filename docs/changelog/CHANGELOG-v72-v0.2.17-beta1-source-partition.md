# v0.2.17 Beta 1 — source organization

## Release identity

- Removed the `RC1` designation and use the `beta1` release label.
- Set `version.txt` to `v0.2.17-beta1`; `package.bat` continues to derive the runtime ZIP name from this file.
- Historical changelog entries retain their original RC1 labels for traceability.

## Source organization

- Split the former `src/detail/fsmp_runtime.inl` at the existing function boundary before `IsFsmpSender`.
- The pre-skinning event listener and its diagnostic stage handling remain in `fsmp_runtime.inl`.
- FSMP startup handling, deferred integration work, and threadpool bridge callbacks now live in `fsmp_integration.inl`.
- `main.cpp` includes the new partition immediately after `fsmp_runtime.inl`, preserving the original textual implementation order and shared private-namespace scope.
- Existing implementation text was moved without changing function bodies, constants, state, synchronization, logging, mapping, or writeback behavior.

## Explicitly unchanged

- Fix17 tracking algorithm and absolute-position writeback.
- FSMP target allowlist and target selection.
- Body lifecycle, generation/epoch handling, mapping, and diagnostics behavior.
- Runtime configuration and package contents.
- `package.bat` is carried forward unchanged from Fix5.

## Verification

- Source partition reconstruction check confirms the moved implementation text is preserved in its original order.
- Windows/MSVC build and in-game verification must be performed by the user; they are not available in this environment.
