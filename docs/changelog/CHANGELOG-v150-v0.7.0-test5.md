# v0.7.0-test5

- Fixed: after changing into an outfit whose body mesh leaves out what the outfit covers, hair collision vertices over such a hole were pulled onto its edge (the shape was right again after loading a save). They now keep their place, the same as after loading. Present since v0.3.0. `tests/follow` covers it.
