# v0.2.16 RC1 Fix5 – exact FSMP hair target registry

- Refactored the existing ColWigMid target checks into one exact-name registry.
- Restricted recognized FSMP hair collision bodies to the nine requested HP2, HP2B, and BDO names. Substring matches no longer qualify.
- Routed enabled targets through the same existing baseline capture, Body mapping, snapshot validation, barycentric displacement, and `setSkinPosition` callback.
- Kept the six HP2/HP2B targets and BDO Full writeback-enabled; BDO Mid/Mini remain analysis-only pending target-specific runtime checks.
- Left the deformation formula, mapping algorithm, lifecycle logic, and single-active-mapping architecture unchanged.
