# v0.2.16 RC1 — source structure refactor (Fix10 baseline)

This is a behavior-preserving source organization pass based on the Fix10 source.
No Body selection, topology recovery, projection, FSMP capture, mapping, or
writeback algorithms were intentionally changed.

`src/main.cpp` now acts as the top-level plugin composition/initialization unit
and includes focused implementation partitions from `src/detail/`:

- `fsmp_runtime.inl`
- `diagnostics.inl`
- `body_tracking.inl`
- `body_scan.inl`
- `body_lifecycle.inl`

The partitions remain in the same translation unit and private namespace to
preserve existing symbol visibility, initialization order, and shared-state
semantics. This avoids introducing cross-translation-unit lifetime or linkage
changes during the first refactor pass.

No runtime feature changes are included. The startup stabilization wait,
normal-aware surface projection, and additional diagnostics discussed for a
future Fix11 are deliberately not included in this refactor-only package.
