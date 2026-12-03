# v0.2.17-beta4-stage3a-diag3
- ini: values may carry a trailing comment (`ConfirmWithoutNotify=1 ; test`); previously such a value silently fell back to the default.
- Body-change probe: a different Body mesh (vertex count change, e.g. armor swap) is logged as "mesh replaced" and restarts the comparison instead of being reported as a morph change.
