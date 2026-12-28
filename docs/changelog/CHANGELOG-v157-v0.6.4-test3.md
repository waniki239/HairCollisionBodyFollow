# v0.6.4-test3

- Vertices over a hole in the outfit's body mesh moved with the nearest rim only, so the collision stayed inside the body where the Body change is larger than at the rim (seen in game with `wolf\bikini_1_1.nif`, which lacks the middle of both breasts). Their movement is now estimated from up to 150 body vertices around the hole (`hole_fill.inl`). With that mesh and a real body shape from an old diagnostic export, the error drops from 2.4 to 0.8 (95%). Holes larger than 16 units still follow the rim.
- The naked body tells a hole from a collision that reaches beyond the body, and is needed to do the same after loading.
