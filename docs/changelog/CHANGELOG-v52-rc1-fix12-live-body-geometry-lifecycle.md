# v0.2.16 RC1 Fix12 — live Body Geometry lifecycle

- Treat the currently selected live 3BA Geometry as the sole Body reference,
  regardless of whether slot32 is equipped.
- Establish the baseline from the live Geometry when it is first selected.
- On selected Geometry detach, invalidate the Body snapshot and FSMP mapping;
  do not preserve or project the old Body baseline onto the replacement mesh.
- A newly selected Geometry, selected Skin replacement, preferred-source
  promotion, or same-Geometry topology/vertex-layout rebuild receives a fresh
  generation and a baseline copied from its current vertices.
- Keep the FSMP baseline capture across Body-only replacement so it can be
  spatially remapped to the new live Body; stale mapping workers are rejected
  by Body generation validation.
- Use throttled FSMP events to request a player-tree scan on the UI task, so
  equipment-driven Geometry/Skin replacement can be detected without a
  permanently polling worker. Scan retry remains rate-limited to one second.
- Remove initial NotifyBodyUpdated baseline confirmation gating and detached
  cross-topology baseline projection from the Body lifecycle.
- Papyrus NotifyBodyUpdated remains available for explicit morph/vertex refreshes.
