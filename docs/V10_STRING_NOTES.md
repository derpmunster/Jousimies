# Intelligent strings (1.0.0)

A string player does not change instruments to pluck a note. They read what is written and change
their hands. With **Intelligent** on (`acIntelligent`, the picture "Notes" of the Acoustic panel) every
note of the Acoustic engine is read before it is played, and gets the stroke, the frill and the
intonation that its place in the music asks for. No key switches, one sound: "Intelligent Strings".

With the switch off nothing of this is there. The 1,234 sounds of 0.8.0 render the samples they did
(`tools/bench/hash_presets.cpp`), and the colours and the new controls change no sample (render test 34 o).

## Where it is

| | |
|---|---|
| `Source/DSP/AcousticReading.h` | The decision logic, every constant, and the reader (`StringReader`). No sound in it: it turns a key going down into a `NoteReading`. Its head is the documentation of the rules |
| `Source/DSP/JousimiesEngine.h` | `startVoice` asks the reader, `joinLine` looks at the notes of the same colour that sound (slur, turned bow, tremolo on the ringing string, grace note), `graceLetGo`, the wheel and expression of a colour |
| `Source/DSP/PerNoteVoice.h` | A voice keeps its reading and plays by it: the bow, the left hand, the slide, the bend as a finger with weight, the end of a note that nobody knew the length of |
| `Source/DSP/Acoustic.h` | What the model was given for it, all neutral where a note is not read: `vibAfter`, `vibGrows`, `vibDeep`, `vibUnder`, `tuned`, `settles`, `turnTime`, `turnDeep`, `bowLasts`, `bowGoes` |
| `Source/DSP/AcousticScore.h` | Seventeen bars of test phrases |
| `Source/Midi/MidiExpressionRouter.h`, `Source/FL/Jousimies_FL.cpp` | The colour of a note: its MIDI channel, or FL Studio's note colour |
| `Source/Plugin/AcousticView.*` | The panel |

The reader knows nothing of strings beyond the names of the strokes, so another engine can be read the
same way.

## What was there, and what is missing

Strokes the engine had, each with a model of its own: sustained bow, staccato, spiccato, marcato,
pizzicato, snap pizzicato (Bartók), tremolo, harmonics, col legno. Sul tasto and sul ponticello are
the Position of the bow, vibrato is per player. Détaché has no name of its own: it is a turned bow for
every note. Nothing was invented for this version, and three things are **missing and not faked**:

- **[MISSING - needs model] Martelé** as a stroke of its own. A hammered stroke presses the string before
  the bow moves and stops dead. A firm staccato, a tenth longer than a plain one, stands in for it
  from velocity 76 on.
- **[MISSING - needs model] The rub of a fingertip that slides.** A slide is the pitch alone, and the
  bow lets up on the way.
- **[MISSING - needs model] Intonation by the chord that sounds.** The key is heard from what has been
  played (Krumhansl and Kessler's key profiles), not from the notes that sound together.

## The colours

In FL Studio the colour of a note in the piano roll, elsewhere its MIDI channel. A note without a
colour reads by itself.

| Colour | Plays | | Colour | Plays |
|---|---|---|---|---|
| 1 | Auto | | 6 | Tremolo |
| 2 | Bowed | | 7 | Marcato |
| 3 | Staccato | | 8 | Harmonics |
| 4 | Spiccato | | 9 | Snap pizzicato |
| 5 | Pizzicato | | 10 | Col legno |
| | | | 11 to 16 | Auto, parts of their own |

The first colour is FL Studio's own green and MIDI channel 1, where everything arrives that knows
nothing of colours. Every colour can be given another stroke on the panel (`acLane1` to `acLane16`,
each with room for 32 strokes so that the list can grow at its end). FL Studio shows the names in its
colour picker (`FPN_VoiceColor`).

Rules that hold whatever the map is:

- A colour is a row of desks of its own. Notes of different colours never slur into each other and
  never stop each other (divisi). A colour stops only its own string when it plays a pitch again.
- Velocity, length and bend shape the stroke in every colour: a forced pluck snaps from velocity 106,
  a forced staccato is as long as its note and hammered by a hard key, a forced bow goes from the
  fingerboard to the bridge.
- Bend, mod wheel and expression belong to a note or to its colour, never to the whole instrument. In
  FL Studio everything is per note anyway. Elsewhere MPE rests while Intelligent is on, as it does for
  the words of a chant, and pitch bend, controller 1 and controller 11 belong to their MIDI channel.
- Every colour has a bow of its own (down and up in turn) and a middle of its own, up to 4 cents off
  at Natural: no two desks agree to the cent.

## Velocity x length x bend: the stroke in Auto

By length, where the host says it:

| Length | Stroke |
|---|---|
| under 150 ms, or under a sixteenth of the song up to 250 ms | pizzicato below Stroke sensitivity (velocity 64 at 50 %), spiccato above |
| under 400 ms | staccato, as long as the note |
| under 1.2 s | bowed, a new bow for every note, a slight vibrato after 300 ms |
| longer | bowed with the whole bow: a soft key swells in twice as slowly, the vibrato grows for 0.9 s, the bow gains weight into the note |
| the same pitch again within a sixth of a second | tremolo from the second note on, bowed on the string that still rings |

By velocity, in every colour (each figure runs from the soft end of its dynamic to the loud one, and
goes over into the next within seven velocities, so one step harder is never another instrument):

| Velocity | The bow comes in over | Where it sits | Rosin | Vibrato |
|---|---|---|---|---|
| 1 to 35, pp | 150 to 86 ms | over the fingerboard | 2 dB less | hardly any, late |
| 36 to 75, mp and mf | 38 to 21 ms | natural | as set | as set, after Vibrato delay |
| 76 to 105, f | 14 to 6 ms | nearer the bridge | 2 dB more | deeper, sooner; a staccato is hammered |
| 106 to 127, ff | 5 to 3 ms | at the bridge | 4 dB more | deepest; a pluck snaps |

By what came before, in the same colour:

| | |
|---|---|
| The note overlaps the one before | A slur: no new bow, and the finger slides. 40 ms for a semitone, 50 for a tone, 60 for a minor third, 120 for a fifth, 180 for an octave or more at Legato glide 50 %; twice that at 100 %, a finger that falls at 0 %. Over large intervals the bow lets up by up to a fifth |
| It touches, or leaves under 60 ms | The same players, a turned bow (détaché) |
| A longer gap | A new note. Down-bow and up-bow in turn, the up-bow 1.5 dB softer; after 0.9 s of rest down-bow again. The notes of a chord are one stroke |
| The one before stays for more than 0.3 s beside it | Somebody else's note: a chord, or a held note under a tune. Nothing slides |

By its bend (a slide note of FL Studio is a bend of the note it slides): the bend is a finger with
weight (a follower of the second order, 12 Hz, damping 0.8).

| | |
|---|---|
| Small and slow (up to a quarter tone, under four semitones a second) | No slide: the hand leans into the note, and its vibrato is up to half as wide again |
| Medium and smooth | A slide; the bow lets up while the finger moves fast |
| Large and fast | There within 60 ms, a hundredth of the way past the place (12 cents after an octave), settled within 150 ms |

## Two ways of knowing how long a note is

A plugin does not know at note-on how long the note will be. There are two answers.

**The piano roll tells.** FL Studio gives the length of every piano roll note when it starts
(`FPV_GetLength`). That is all the looking ahead there is, and it is enough: a short soft note is
plucked from its first moment, and a colour with a stroke of its own needs no length at all.

**The key going up tells.** On a played keyboard, and in hosts that do not say, a note in Auto begins
with the bow, with the start its velocity asks for, and the key going up decides what it was
(`NoteReading::endsAfter`). Only the end of the note is reshaped: there is no second voice and no late
pluck.

| Key up within | The string |
|---|---|
| 150 ms | rings on: as a plucked one after a soft key (0.45 s on violins to 1.1 s on basses), as a bounced bow leaves it after a hard one (0.22 to 0.36 s) |
| 400 ms | is stopped by the bow, in 60 to 100 ms |
| later | has the Release of the sound |

## How a voice changes its stroke without a click

A voice is one note with its players. It never changes the kind of sound it makes in the middle of a
note: the stroke is settled in its first block, from its reading.

- A note that goes on from another one (a slur, a turned bow) is a new voice that takes over the
  players of the old one, with their bows, their vibrato and their tuning (`goOnFrom`). The old voice
  is over. That is the join the soloist of 0.6.0 has.
- A tremolo that is played note by note does not start a voice for every stroke. The voice whose
  string still rings gets the key, and the stroke is bowed on that string. A bowed note that rings
  out on the same pitch makes way within 30 ms, and the tremolo begins beside it.
- A string that another note of its colour wants (the same pitch plucked again) is silent within
  30 ms.
- From a pluck to the bow a hand needs 150 ms. A bowed note that comes sooner in the same colour
  comes in softer by half of what is missing.
- Divisi: the reader keeps a state for each of the sixteen colours and for notes without one (when
  each pitch was last played, the pace, the bow, the rest). `joinLine` looks only at voices of the
  note's own colour.

## Frills (the Amount beside Frill; all of them at 50 %)

| | |
|---|---|
| Vibrato | Begins after Vibrato delay at mp (250 to 600 ms; a hard key sooner, a soft one later), at the players' own rates of 5.4 to 6.25 Hz, and grows to 15 cents either way at mf and Vibrato 50 %, 27 at f, never over 36. None on a pluck, a short bow or the wood |
| Grace note | A very short note a step away, up to 250 ms before a longer one of its colour. Its string is stopped and the finger falls from it onto the note in 50 ms |
| Bow change | A long note turns its bow after 2.3 to 3.6 s, in 30 to 50 ms, with a dip of 1.8 to 3 dB. Never two players at once |
| Harmonic | A note of 1.2 s or more, from G5 up, with a key at velocity 24 or softer: the finger only touches the string |
| Slide-in | A note of 1.2 s or more after half a second of rest, softer than velocity 76: the finger lands some 45 cents flat and rolls up in 78 ms |

A frill that a stroke cannot carry is dropped, as before.

## Intonation, in cents

| | Perfect, 0 % | Natural, 50 % | Expressive, 100 % |
|---|---|---|---|
| Leading note of the key, and the major third of a major key | 0 | +8 | +16 |
| Keynote, fifth, octave | 0 | 0 | 0 |
| A soloist (one player, nobody behind) | 0 | +4 | +8 |
| A fast run, from four notes a second, all of it at eight | 0 | up to 7.5 either way | up to 15 |
| How a note begins: a bowed one from below, a plucked one from above, settling in 50 to 90 ms | on the pitch | 7 to 17.5 off | 10 to 25 off |
| The players of a desk, off its middle (at Human 50 %) | 0 | 3 to 6 | 6 to 12 |
| The middle of a vibrato, under the note | 0 | 5 | 10 |
| The middle of each colour | 0 | up to 4 off | up to 6 off |

The same notes are played the same way every time. The one thing that is drawn is how far a fast
run strays, from a generator of its own.

## Controls

On the Notes part: the switch, the sixteen colours with their strokes, **Solo to section** (one
soloist to 22 players: it sets Players, Section and Solo), **Stroke sensitivity**, **Legato glide**,
**Vibrato delay**, **Intonation**, and **To piano roll**. Frills is the Amount beside Frill, Vibrato,
Bow and Rosin are where they were. While Intelligent is on, Articulation rests.

## Cost

Reading costs next to nothing by itself. Sixteen held notes in four colours with eight short ones a
second over them, played with "Intelligent Strings" as the plugin runs it, cost 21 % of one core on
the build machine, against 19 % with the switch off, where the short notes do not ring (render test
34 p). A voice is 95 kB, as before; nothing is sampled.

## Limits worth knowing

- A soft short tap on a played keyboard begins with the bow. A true pluck there needs the colour
  that plucks.
- The first note of a repeated run cannot know that it is the first of a tremolo. It is played as its
  length and velocity say.
- A grace note that is drawn in the piano roll has sounded as its own length and velocity said before
  the longer note shows that it was one.
- The notes of a Bowshots phrase carry no length and are read as played ones.
- Pitch is set every 16 samples (a third of a millisecond), not every sample. Nothing zips: the
  oscillators keep their phase (render test 34 k).
- A plugin cannot write slide notes into FL Studio's piano roll. The test phrases leave one note for
  the user to turn into a slide note. FL Studio slides only notes of the slide note's own colour.
- "Reset all controllers" (controller 121) lets go of the notes of its channel, as it did before.
- FL Studio's usual note velocity, 78 %, is in the f range.
- The swatches of the panel are a likeness of FL Studio's note colours (`docs/V06_LOOK_NOTES.md`).

## Test phrases

`AcousticScore.h` holds seventeen bars, written for 80 to 140 beats a minute. "To piano roll" puts
them into the open pattern in FL Studio; other hosts get them as a MIDI file to drag. To draw them
by hand:

1. **A melody in Auto** (bars 1 to 4, colour 1). Three notes that overlap by a tenth of a beat: one
   bow. Four notes of half a beat: staccato, the last two at velocity 72 % hammered. Eight notes of a
   fifth of a beat, four soft and four hard: plucked, then bounced. One pitch eight times in a beat:
   a tremolo. A very short note a semitone under a long soft one: a grace note.
2. **A colour for every stroke** (bars 5 to 9). In each of the colours 2 to 10 a soft note and a loud
   one. Under them a long low note in colour 11: it sounds on through all of it.
3. **Slides and slurs** (bars 10 to 13, colour 1). A long note, and a second one that begins inside
   it: make the second a slide note. Four notes a step apart that overlap. An octave that overlaps.
   Then the same two notes crossing in colours 1 and 11: each slurs its own.
4. **Short against long, soft against loud** (bars 14 to 17, colour 1). One pitch at a fifth of a
   beat, half a beat, a beat and a half and three and a half beats. Then one length at velocities
   20 %, 45 %, 72 % and 95 %.

## Tests

- Render test 34: what a note is read as (a to g), and what is heard of it (h to q).
- MIDI test 7: channels as colours, with bend, mod wheel and expression of one channel.
- The stand-in FL host: 330 parameters with the first 309 where 0.8.0 has them, the names of the
  colours, a length from the piano roll, the seventeen bars.
