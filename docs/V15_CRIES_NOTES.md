# Cries: the voices of the hits (`Source/DSP/Cries.h`)

They take the place of `Shouts.h`, which the owner turned down ("sounds more like a crow", "these should be tonal sounds that can be played"). A key is a note here: the pitch is on the key within a tenth of a second and stays there.

## How they are judged
Recordings are measured, never heard and never shipped: 27 metal singers (EMVD), the belts and long notes of 20 singers (VocalSet), 50 people who are very loud (AVID), 22 packs of game voices. A voice is learned from all of them together, never from one.
- `tools/bench/cries/measure.py` the figures of a held note: noise between the overtones, half and third overtones, how the upper ones tremble, how the pitch strays, color.
- `near.py tell belt`: how often a program tells ours from people and vowels it has not met, against how often it tells one of them from the others. The gate is five points. `KEPT=1` asks the singers who were set aside (m7 m11 m4 m12 m17, f4 f9 f20), `VOICE=n` is another singer of ours.
- Two figures are left out of that program on purpose, how far the pitch strays and shakes: a voice for playing has to be in tune, people are 45 cents off. Tuning has a gate of its own, `gate.py` (15 cents, a scale, a slide, a triad, no clicks).

## The belt (man), passed on 29 Dec 2026
77 to 81 % with six voices of ours, against 76 % for a real singer; on the singers set aside 72 to 76 % against 72 %. In tune within 6 cents. The setting was picked among six with the set-aside singers in view, so the five voices tried afterwards are the honest check of it.
What it took:
- Jitter alone made all of the noise, and it falls off too slowly downwards: people have 24 dB more between the overtones at the top than at the bottom, jitter makes 15. Half the jitter, and a hiss from 4 kHz that comes in puffs with the voice.
- The upper overtones of a loud throat are never still (`kFlutter`, 20 to 160 Hz). On the shelf and the ring only: over the whole tone it is noise at the bottom.
- The ring near 3 kHz (`kRing`), and every note a little brighter or duller than the last (`kNotes`), in a mouth that is never quite the same (`kShapes`).
- Real belts have vibrato of 60 cents and more, which also blurs their overtones: compare like with like.
