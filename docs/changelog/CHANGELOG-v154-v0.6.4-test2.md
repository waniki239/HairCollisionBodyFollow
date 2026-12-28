# v0.6.4-test2

Includes v0.6.4-test1 (confirmed by the reporter). New:

- A collision mesh seen for the first time with an outfit on is tied to the naked body (skin of the NPC or race) first and carried over to the outfit's body from there. So loading a save gives the same shape as putting the outfit on. The log names the file (`naked=`) and shows two `FSMP mapping complete` lines. Skipped when the outfit's body is of another kind.
- When the body mesh changes, vertices over a real hole of the new one (nearest surface is an open edge) keep their place.
- Hair verdicts belong to one Body mesh and are cleared on load; the skin partition is read under its lock.
- Followers without a supported body come last.
- The mapping calculations are in files of their own and tested by `tests/follow` on every build.
