# v0.2.17-beta4-stage2c-fix2
- RunRestBaselineDiagnostic stops at the first acceptable candidate (slot 32 first), like TryBuildRestBaseline, so remaining worn slots' NIFs are not read when the body is found.
