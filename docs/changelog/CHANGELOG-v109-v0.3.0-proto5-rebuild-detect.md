# v109 (v0.3.0-proto5-rebuild-detect)
- Checked against official FSMP 4.1.1 (2215ec3): ResetPhysics(actor, false) -> softReloadMeshes -> createOrUpdateSystem ->
  generateMeshBody reads the vertices from the same buffers HCBF writes, for head parts too. The fork does not change this path.
- Found: in 4.1.1 ResetPhysics stops at the first skeleton owned by the actor. If that is the first-person skeleton, the
  hair is not rebuilt. FSMP 4.2.0-dev (a811a45) has removed that early exit.
- [REBUILD][VERIFY] now also reports "NOT REBUILT" when no new hair collision body appears within 3 s.
- A failed ResetPhysics call is retried every 10 s after the first 20 attempts instead of being given up.
