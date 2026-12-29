# v138 (v0.7.0-test1)
- Collects everything since v0.6.2 (v135 to v137) for v0.7.0.
- A known body name may end with a number: `3BA1`, `BaseShape1`, `Softbody2`. Found in "Shattered Royal Armor", whose 3BA body is
  called `3BA1` and whose UBE body `BaseShape1`. An exact `3BA`, `Softbody` or `GTC` still wins when both are worn.
- `[Body] Shapes=` for other names; idea from the UBE fork of mb599041-dev. Names with a number and names from `Shapes` must have
  torso bones, like `BaseShape`.
- A follower without a supported body after 5 searches comes last for 2 minutes when places are given out.
- UBE: the body of UBE 2.0 is called `BaseShape` and can be read, so it should already be followed since v0.5.0. Not tested in game.
- Shape names are covered by tests/follow. Not tested in game.
