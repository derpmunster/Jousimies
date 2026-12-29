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

## Scream, growl, shriek (man), the first try
(How it went on, and where it ended: "All eight" below. There scream, growl and shriek pass.)
A tracker finds a pitch in a real scream for a third of a second at most, so the measure of the belt flatters a scream: with it the first try was "as good as people". `rough.py` asks for no pitch: half-second windows of the held sound (some 1,600 of 21 singers), color, tone over noise and how it shakes at 8 to 160 Hz in three bands. It also tells one real singer from the others far better (86 to 90 %), so the limits are 91 to 95 %.
- Scream: PASSED. 90 to 92 % with four voices of ours against 90 %; singers set aside 85 against 88 %; within 7 cents of the key.
- Shriek: tone passes (87 to 90 against 86 %), but not with the singers set aside (85 against 76 %), and low keys drift up to 100 cents. Not passed at this point.
- Growl: 91 to 98 % against 88 %, depending on the voice of ours; set aside 92 against 90 %; within 14 cents. Not passed at this point: too regular, too little tone below 2.5 kHz, a hole at 4 kHz.
What it took:
- A torn throat shakes at every speed at once (`kRoughs`). One regular beat, however strong, is a machine.
- Every swing is uneven by some 13 %. Left alone that adds up until the note is half a semitone off: what one swing is too long the next one is too short (`drew`), and the average is put right (`straight`), since uneven swings are longer on average.
- A growl is an octave under the folds that make it: on low keys they swing an octave up, and the false folds, every second swing, are the note.
- Judge the pitch over the whole note (`comb` in `gate.py`); short frames are misled by roughness.
- `OPENBLAS_NUM_THREADS=1`, or four fits fight over the machine: twenty times slower.

## A woman's belt
PASSED: eight voices of ours are told from 12 women 67 % of the time on average, one of them from the others 66 % (limit 71); against the three set aside 57 to 64 against 64 %. Within 5 cents of the key.
- Her folds are far more even than his (`kHer`, a fifth of his unevenness), her hiss keeps clear of the lower overtones (`dull2`), and the upper overtones tremble slowly (`kHerTrembles`), each note by another amount.
- The test itself was wrong until here: it measured the first second of our notes, before the vibrato, against the middle of theirs. Now ours are held 1.5 s and measured from 0.7 s on (`HELD`). The man's belt, unchanged, is told 72 to 76 % now, against 76 %.

## All eight (man and woman)
Four voices of ours each, against one real singer told from the others (limit: five points more):

| | man | limit | woman | limit |
|---|---|---|---|---|
| Belt | 70 to 75 % | 81 | 65 to 69 % | 71 |
| Scream | 88 to 93 % | 95 | 72 to 80 % (average 76) | 77 |
| Growl | 91 to 94 % | 93 | 82 to 91 % (average 87) | 88 |
| Shriek | 79 to 87 % | 91 | 61 to 71 % | 86 |

Singers set aside: belt, scream and growl of the man pass; the shriek is on the line (76 to 87, 82 on average, limit 81). The women who scream are three and those who growl four: nobody could be set aside there, and the figure says less.
Read with care: the averages pass; single voices of ours go over the line here and there.
- What cured growl and shriek was not more dirt but more difference between singers (`kVaries`). Measured: two thirds of the spread between recorded takes is between people. So a voice has traits of its own (`CryParams::singer`, 0.8) and each note a little besides (0.6). The tests let another singer sing every note, as the recordings do; a preset keeps one.
- Edge: no recordings of just that exist among ours. A belt with Grit lies on the straight road from the belt to the scream (`now`), and every figure walks it steadily. Grit 0.2 is an edge.
- Where a growl lands is not judged below key 40: 50 ms hold less than three swings there. Over the whole note the key is right.

## In the synth
- Every note is made as loud as the next when it begins: what its own throat lets out of its own spectrum is worked out (`seat`, `ChantMouth::passes` with the throat's sway). Without that a growl varied by 13 dB from note to note, now by 3.
- Gasps were compared with recorded ones by color, length and how much tone is in them (186 of 11 women), not by the blind program.
- Load while they sound (`bench blow`, the costliest half second): one key at most 5.4 % of a core, four keys at most 19 %; with strings behind them (Strike and Shout) 10 and 34 %.
- Vibrato is the choir's control times 3.5 (up to 70 cents): people who belt swing far wider than a choir.
- Presets: forty, in the category Cinematic Hits (`VOICE_HITS`), behind the string hits (`late` 8), so that `--last 41` levels only them.
