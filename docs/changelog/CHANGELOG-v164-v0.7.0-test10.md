# v0.7.0-test10

- A body that is the only shape of its model is recognised: the game renames it, so HCBF now takes the name from the file. This is how the naked body of UBE is built; it was reported as `NOT WORKING`.
- The naked body is also used when its mesh has several skin partitions (UBE), so the hole fix works for UBE outfits.
- `[HCBF][BODY]` lists the names from the file, which can be used in `[Body] Shapes`.
