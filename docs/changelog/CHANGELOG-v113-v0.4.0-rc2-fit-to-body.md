# v113 (v0.4.0-rc2) - fit collision meshes built for another body shape
- collision_fit.inl, used for a new mapping when the median distance to the unmorphed body is above 0.3; result cached.
- Detection distance 3 -> 6 units while FitToBody=1, so such meshes are found too. New [Hair] FitToBody (default 1).
- Checked offline with the real 3BA, KS Hairdos SMP and Koralina meshes only; not tested in game yet.
