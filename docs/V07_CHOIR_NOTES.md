# The choir of the Voices engine (0.7.0)

The singers of 0.5.0 (`Source/DSP/Voices.h`) stand close to one microphone. A note has six of them at
most, all notes share the same places, and whatever is breath or shine sits in the middle. That is a small
group in one spot. The choir (`Source/DSP/VoicesChoir.h`) is many people who stand next to each other: four kinds
of voices, up to 22 singers on every note, places on a stage, and a nose. It is synthesis like everything
else in here: pulses, noise and resonators, no samples.

A song made with 0.6.0 keeps the singers it was made with, sample for sample. The choir sings where one of the
four new parameters asks for it: Section, Stage or Nose above nothing, or `voiceModel` 1, which the presets of 0.7.0
set and the window does not show.

## The signal path

```
note -> 1 to 6 SINGERS and up to 16 more BEHIND them (ChoirNote, four at a time)
          folds + breath -> throat (five formants) -> nose -> consonant
     -> whoever is close by: straight to left and right
     -> whoever is on the stage: 4 kinds of voices x 2 rows x 4 places (ChoirBus)
     -> two microphones in front of them, walls and ceiling (ChoirStage)
     -> into the choir layer, with no ensemble (a choir needs no chorus, it is one)
```

**A singer** is a pair of vocal folds (the slope of a pulse of air, band-limited where it snaps shut) whose tone
rounds off at 1.5 to 12 kHz with Effort, some breath, and five formants in series. Basses, tenors, altos and
sopranos have throats of their own (`kChoirThroats`), and between two of them a voice is a blend, so there is no key
at which the choir changes. By key a low C is sung by basses and a high one by sopranos. With Men, Women or Mixed a
man is somewhere between a bass and a tenor and a woman between an alto and a soprano, by how high the note is.

**Nobody holds still.** A held note wanders by about 5 cents below 1 Hz, 8 up to 3.5 Hz, 6 up to 8 Hz and 3
above (standard deviations), on top of the vibrato, and loudness and vowel move with it. Human sets how much, how far
the singers stand from the pitch and how late they come in. At nothing they are one voice.

**Louder is brighter.** What opens the filter of the string machine (pressure, Mod X, the CUTOFF slot of the
matrix) makes these singers sing louder: an octave of brightness is a fifth of the way of Effort. The level itself is
evened out over vowels, pitch and effort, as singers do without thinking. A crescendo that is to be heard as one
therefore needs the VOLUME slot or a slow attack as well.

### Section and Stage

- **Section** puts up to 16 more singers behind the ones you shape. Each is a whole person with folds, breath, a throat,
  a mouth and an entry of their own, a little softer than those in front. More singers are not louder. All notes
  together have 128 of them at most; more notes share them.
- **Stage** takes the singers in front from close by to their places. Each kind of voice has two rows of four places:
  basses and altos to the right of the middle, tenors and sopranos to the left, the low voices nearer to it. Two
  microphones stand in front, and the walls and the ceiling send back what they get (`Source/DSP/StagePlaces.h`, the
  same code as for the desks of the strings). Those behind are always heard from there.
- The places were searched for so that no octave gets thin when left and right are added up: a full choir loses 0.1 dB
  at 125 Hz and 2.4 dB at 4 kHz on one speaker.

### The nose

With the lips shut (the vowel MM, or a note that starts with M) or the tongue up (N) the nose is the only way
out. The mouth is a dead end then and takes a gap out of the voice, near 910 Hz for the lips and 1,650 Hz for the
tongue. As the mouth opens the gap wanders down onto a resonance and closes with it, so a hum turns into a vowel
without a seam. The Nose control opens the same way a little under every vowel.

### Words

A consonant is spoken by every singer in their own time, within 50 ms of each other at Human 50 %, so a stab starts
together but not at one instant. The mouth of a singer who is still speaking is small. How loud the note is follows the vowel and
not that small mouth, or a high note would burst out as the mouth opens (it did, by up to 20 dB).

### Lines

One or two singers without a Section have one breath: a note that follows another one, or overlaps it, is sung by the
same people if it is an octave away at most. The pitch is there after 110 ms and the level dips a little on the way. Notes that begin together are a
chord, words start every note anew, and from three singers on every key is a new start.

## Controls

Four parameters, appended after `acStage` (283 in all; the first 279 are where they were):

| | |
|---|---|
| `voiceSection` | 0 to 16 more singers a note |
| `voiceStage` | 0 close by .. 1 at their places |
| `voiceNose` | 0 shut .. 1 through the nose |
| `voiceModel` | 0 the singers of 0.5.0 unless one of these three asks for the choir, 1 the choir. Not in the window: switching the lamp of Voices on in a sound that never had any sets it. |

Quality changes the choir too: Eco has three singers in front and eight behind at most, High six in front.

## Set against recordings

453 files of four collections on Zenodo were measured: VocalSet (1442513, CC BY 4.0), the Choral Singing Dataset
(1286570, CC BY 4.0), the Dagstuhl ChoirSet (4618287, CC BY-NC-SA 4.0) and the ESMUC Choir Dataset (5848990, CC BY-NC
4.0). No recording and no part of one is in the synth, the presets or this repository: only numbers read off them.

- The formants of A, E, I, O and U, and how wide they are: this very voice was fitted to the level of every overtone of
  some two thousand sung notes, by twenty soloists and the sixteen singers of a choir.
- The four singers of one part stand 8 to 12 cents apart, come in 40 to 55 ms apart (standard deviations) and
  differ by 2 dB in level. A held note of theirs wanders by 4 to 6 cents below 1 Hz and 6 to 10 up to 3.5 Hz.
- The nose is that of four people who hummed.

The 137 presets that were voiced again, chords and single notes, the middle of all of them:

| | Recorded choirs | 0.6.0 | 0.7.0 |
|---|---|---|---|
| Left and right in common, 125 Hz | .80 | .90 | .72 |
| ... 500 Hz | .45 | .91 | .30 |
| ... 1 to 8 kHz (1 is one point in the middle) | about 0 | .90 to .94 | .38 to .20 |
| A tone an octave under a G3 | none | -13 dB | -67 dB |
| The largest swing in the first half second, cents | 39 to 60 | 11 | 29 |
| Colour outside what recorded choirs do | 0 dB | 1.9 dB | 1.7 dB |

The tone an octave under the note was the chest tone of 0.5.0: the rest of the drone that the owner had heard under
the first choirs. The basses have folds and throats of their own now, and nothing sounds below them.

**What is not nearer:** Satin Wow Hit, Requiem Ha Shout and Evolving Hey Hit are sung by one voice and are as narrow as
they were. Solar Monk Choir, Saga Bass Choir, Lumen Velvet Choir and Holiday Velvet Choir hold an "ooh", and are 1.5
to 3 dB further from the colour of the recorded choirs than before: those sing words, and a held "ooh" is darker than any
mixture of vowels.

**Heard:** the owner listened to fourteen pairs (0.6.0 and now, in the room and dry) and sixteen presets, and approved them
for 0.7.0. A later change to this engine keeps them as they are, or is heard again.

## Presets

137 of the 148 presets with sung voices sing with the choir under their old names, 40 new ones follow at the end of the
bank, and 11 vocoder, robot and talking choirs are as they were: see [PRESETS.md](PRESETS.md).

## Tests

Render test section 30 (`JousimiesRenderTests <dir> 30` runs it alone): who sings when, how loud and how wide a larger
choir is and what one speaker loses of it, nothing under or between the overtones, notes that begin on their pitch, words
that speak at once and do not jump out, a line on one breath, a hum that opens, every control thrown under held notes,
every sample rate, the presets, the cost. Section 25 holds 943 presets of 0.6.0 to be what they were, and the FL Studio
stand-in host the places of the first 279 parameters.

Some figures of the final code, at 48 kHz:

- Four singers and sixteen more are 1.1 dB louder than four at most.
- One still singer: noise between the overtones 40 dB under the voice, 24 to 30 dB in a whispered preset.
- With a D the first sound comes after 4 ms and the voice after 36. The loudest moment of any word is 5 dB over the
  held note.
- Eight notes cost 4.1 % of one core of a 2.1 GHz server with four singers each (8.9 % in 0.6.0; the string machine alone
  2.7 %) and 8.1 % with sixteen more on the stage: three times the string machine.

## Before changing it

- **`Voices.h` is the choir of older songs.** Nothing in it may change what a preset or a project of 0.6.0 plays.
  `tools/bench/hash_presets.cpp` on the bank of 0.6.0 proves it.
- **The throats are measured, not chosen.** Whoever moves a formant by ear or by eye moves it away from what twenty
  singers do.
- **One draw, one statement**, and a generator of its own for every new kind of chance, as in the Acoustic engine.
- **What a singer is late with, everybody is late with.** The entry, the consonant, the scoop and the opening of the
  mouth all run from the moment at which that singer comes in.
- **Work out the loudness from where the voice is going, not from where the consonant holds it.** See Words above.
- **Section moves under held notes.** Whoever joins then comes in from nothing, and whoever leaves fades: no step, no puff.
- **A pitch finder is lost with several singers.** Measure pitch with one still singer (Human, Variety, vibrato and
  Breath at nothing), and colour over chords.

## Left for later

- Whole words.
- A children's choir with throats of its own (Size makes small adults).
- Breathing between phrases.
