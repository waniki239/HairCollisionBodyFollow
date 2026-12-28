# v0.7.0-test6

- Corrects test5, which kept the naked shape wherever the outfit's body has another shape (e.g. a chest of its own). Only vertices whose nearest surface is an open edge of the body mesh, i.e. over a real hole, keep their place now; all others follow the outfit's body as in test4. Both cases are in `tests/follow`.
