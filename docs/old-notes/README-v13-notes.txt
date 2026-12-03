WBVP v13 notes

This revision fixes CopyPositions() to iterate every NiSkinPartition::Partition.
For each partition it reads exactly part.vertices records from that partition's
rawVertexData and remaps local vertex indices through part.vertexMap into the
shape-wide index space represented by NiSkinPartition::vertexCount.

The function now fails closed if a partition lacks raw vertex data or vertexMap,
if a vertexMap entry is out of range, or if the partition maps do not cover the
full shape-wide vertex count. It logs per-partition vertex/triangle counts and
reports duplicate vertex-map entries whose positions disagree by more than
0.001 game units.

This is a source update only. It has not been compiled or run in the user's
Windows Skyrim environment. A new in-game capture is required before using any
Body displacement statistics; prior v12 CSVs should be treated as unverified.
