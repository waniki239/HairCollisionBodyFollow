# v0.2.16 RC1 Fix5 — BDO spatial mapping diagnostics

- Extended the diagnostic FSMP mapping CSV with the captured FSMP vertex position, the closest point on the Body surface, and the XYZ residual vector.
- Retained the existing nearest-triangle search, barycentric mapping, capture path, lifecycle checks, and analysis-only behavior.
- No FSMP vertex writeback or deformation is enabled by this diagnostic build.
- The additional coordinates allow mapping-distance outliers to be plotted in the hair-collision body's coordinate space and checked for spatial clustering or coordinate-frame anomalies.
- `package.bat` is retained unchanged from the Fix5 BDO analysis source package.
