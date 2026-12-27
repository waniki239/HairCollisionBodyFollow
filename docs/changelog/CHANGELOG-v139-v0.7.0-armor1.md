# v0.7.0-armor1 (prototype, separate branch)

- The hair collision is raised to the outside of the worn armor, so that hair rests on it (`[Armor] Enabled`, `Limit`).
- Reads the meshes as they are in the game, in every slot below the head. Parts that swing (SMP capes and skirts), bare skin, weapons and shields are left out.
- Known limits: the raised parts still move with the body, not with the armor. Hair that starts below the raised surface may be pushed out; this test is meant to show whether that is a problem.
