# WBVP v0.2.11 — preferred Body source promotion

## Changed

- Re-evaluate Body source priority when an already-known `NiSkinInstance` is observed under a new Body shape name.
- Promote `Body [Ovl0]` / `Body [SOvl0]` over the `3BA` fallback even when the Skin instance was first registered as `3BA`.
- Preserve a selected preferred Body Geometry when a lower-priority alias for the same Skin instance is encountered.
- On preferred-source promotion, establish a fresh baseline from the preferred geometry, invalidate the old FSMP mapping, and request a rebuild through the existing event-driven integration path. This prevents the coordinate difference between the fallback and preferred geometry from being interpreted as weight-change displacement.
- Add diagnostics for observed Body geometry pointers and source-selection reasons (`new-skin` / `preferred-upgrade`).
- No periodic scan, polling loop, or permanent worker has been reintroduced.

## Verification status

- Source-level edit only.
- Windows/MSVC build and in-game verification have not been run.
