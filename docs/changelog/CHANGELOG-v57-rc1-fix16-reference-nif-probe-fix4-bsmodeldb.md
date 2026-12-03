# v0.2.16 RC1 Fix16 Reference NIF Probe Fix4 — BSModelDB loading

- Replaced the manually fabricated `BSStream` object and `Load3()` call with `RE::BSModelDB::Demand()`.
- The engine model database now owns NIF stream construction, resource resolution, block linking, and model creation.
- Traverse the returned `NiNode` scene graph and select the largest `BSTriShape` as the reference body candidate.
- Keep the fixed reference path at `meshes\\actors\\character\\character assets\\femalebody_0.nif`; `_1.nif` is not used.
- This remains a diagnostic-only probe. Existing live Body tracking and FSMP writeback behavior are unchanged.
- Runtime behavior and compilation have not been verified in this environment; build and in-game validation are required.
