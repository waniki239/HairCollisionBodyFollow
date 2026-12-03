WeightBodyVertexProbe v11 notes

Changes from v10:
- Recognize both Body [Ovl0] and Body [SOvl0] names (plus 3BA).
- Export update CSVs only when vertex coordinates/count actually change. A partition pointer swap with identical vertex data is logged separately and does not create a duplicate displacement CSV.
- Keep independent update sequence counters for Body and colWigMid.
- Log partitionChanged and vertexDataChanged independently for diagnosis.

CSV output remains in the SKSE log directory. Initial baselines retain the existing naming convention.


WeightBodyVertexProbe v12 notes

Changes from v11:
- Keep the initial_preload Body CSV as the first-seen snapshot.
- Track the time of the most recent actual Body vertex-coordinate change.
- Export one additional WBVP_<BodyShape>_settled.csv after at least 3 seconds
  without a detected Body vertex-coordinate change.
- A partition pointer swap without coordinate changes does not reset the
  stability timer.
- The settled snapshot is emitted once per plugin session, preserving the
  first stable post-load Body state for the controlled test.

Sampling detail:
- Worker queues scans every 50 ms.
- Existing in-place vertex sampling runs every 10 scans, so stability is
  evaluated at approximately 500 ms intervals.
- The 3-second condition means no changes were observed by this sampler; it
  does not prove that all game loading or all unrelated morph systems have
  completed.
