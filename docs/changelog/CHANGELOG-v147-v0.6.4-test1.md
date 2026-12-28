# v0.6.4-test1

- Fixed: hair chosen in RaceMenu stretched more and more, froze and snapped (reported with FSMP 4.2.x beta). After each physics rebuild the collision mesh was replaced by a copy (what does it is not known); HCBF took its own result for the authored shape, deformed it again and rebuilt again, about once per second. HCBF now remembers what it has written and recognises such a copy, so nothing is deformed or rebuilt twice. Worn wigs were rebuilt again and again for the same reason, without changing shape.
- Safety net: after 12 physics rebuilds without a change of the Body, HCBF waits 30 s before the next one and warns in the log (`[HCBF][CHECK]`).
