# Intelligent strings (1.0.0)

> **Read this first.** Written over several rounds, and later sections win over earlier ones. No longer true: entries softened by a rule (removed, [D14](DECISIONS.md)), `acAlive` as "the last parameter" that "no preset has yet" (many stand behind it, four presets use it), and "the notes of a Bowshots phrase carry no length" (those of the last 73 do). What holds now: [ENGINES.md](ENGINES.md).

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
| 1 to 35, pp | 150 to 95 ms | over the fingerboard | 2 dB less | hardly any, late |
| 36 to 75, mp and mf | 60 to 45 ms | natural | as set | as set, after Vibrato delay |
| 76 to 105, f | 38 to 28 ms | nearer the bridge | 2 dB more | deeper, sooner; a staccato is hammered |
| 106 to 127, ff | 22 to 16 ms | at the bridge | 4 dB more | deepest; a pluck snaps |

By what came before, in the same colour:

| | |
|---|---|
| The note overlaps the one before | A slur: no new bow, and the finger gets there quickly, as a finger that is put down or a hand that shifts: 20 ms for a semitone, 28 for a tone, 35 for a minor third, 60 for a fifth, 90 for an octave or more at Legato glide 50 % (a quartet 0.8 of that, a desk 0.6; twice that at 100 %, a finger that falls at 0 %). Over large intervals the bow lets up by up to a fifth, and the vibrato rests until the finger has arrived. With Human no two slides are alike: see below |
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
| Harmonic | A note of 1.2 s or more, from G5 up, with a key at velocity 15 or softer: the finger only touches the string |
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

Four more settle what Auto does, so that a sound can be made for one job (`ReadingParams` in
`AcousticReading.h`; they are the last four parameters):

| Control | What it settles | As it comes |
|---|---|---|
| **Short notes** | What a very short note is: plucked or bounced by its key, always plucked, always bounced, a staccato, or bowed like any note (then nothing is short, and a tap has the Release of the sound) | Pluck or bounce |
| **Short up to** | Where short ends, and long begins with it: the written limits (150 ms, 400 ms, 1.2 s) from half to three times | 400 ms |
| **Plain at** | The velocity that is read as the middle of the plain dynamic. The softest and the hardest key stay what they are. A note is as loud as its key was struck: only what the player does with it changes | Velocity 56 |
| **Tremolo** | Whether one pitch repeated more than six times a second becomes a tremolo | On |

FL Studio draws a note at 78 % (velocity 99), which the written bands read as an accent. A sound with
Plain at 99 plays such a note plainly and keeps the accent and the bite for the keys above it. With
Intelligent off none of the four changes a sample (render test 35 d).

## No two notes alike, and a change of stroke that is prepared

A player never plays a note twice the same way. With **Human** above nothing, every note that is
read differs a little from what the rules alone would give (`kNuance`, at Human 50 % and for a
soloist, the most either way): the bow's weight by 0.015 and its place by 0.012 of their controls
(a part of that stays from one note to the next, as the way a bow is held does), its noise by 6 %,
the level by 0.3 dB, the depth and the delay of the vibrato by 10 %, the time a note takes to come
in by 15 %, the Length of a short stroke by 0.03, the finger by 1.2 cents (not at Intonation
Perfect). A quartet has 0.8 of that and a desk half, for many players even out. Heard, the notes
of one violin lie up to about a decibel from where they would be. The draws come from a generator
of their own that begins anew with the song, so a song is played the same way every time.

A change of stroke is not thrown in (`NoteReading::poise`, the `kPoise` constants). The first note
of another kind of stroke in a colour, within two seconds of the last, is prepared: a tremolo grows
in over 300 ms more and a bowed note over 200 ms more, both from a bow that is 0.04 lighter, and a
short stroke or a pluck is 3 dB softer and 0.08 of Length longer. The notes of a chord share it,
the notes after it have none. A colour that comes in with another kind of stroke than the one that
was just being played by another colour, after resting for 0.4 s or more, gets half of it. The
kinds are: a drawn bow, a short bow, a plucked or struck string, a shaken bow. All of it follows
Human too, and is not there at Human 0. A bowed note under which its own pitch begins to shake
lets its bow leave over 90 ms, not 30.

A note that comes in under sounding notes of its own colour is not put on top of them (`kComesIn`):
a tremolo that gets another pitch, or a long bowed note added to a chord that is held, grows in over
600 ms more (at Human 50 %), from far below the others. The notes of one chord, short notes and
notes of another colour do not.

## A held note is not held still, and slides that are not alike

The owner's verdict on the forty sounds (25 December 2026) was that soloists and quartets still
played "like a MIDI file": the tone of a held note too constant, the slides too uniform. Three
things answer that, all with **Human** and none of them at Human 0.

- **The bow leans** (`kLean`, `kLeanDb`). A down-bow begins at the heavy end of the bow and ends
  at its tip: 0.05 of Bow heavier and 0.8 dB louder at its start, as much lighter and softer at
  its end. An up-bow goes the other way. A slurred note has no lean of its own.
- **The arm wanders** (`kMoves`, in `PerNoteVoice`). Every quarter to seven tenths of a second it
  finds another weight (0.06 of Bow either way), another place on the string (0.035 of Position)
  and another level (0.6 dB), and walks there in about 0.2 s. A generator of its own for every
  voice, seeded by the reading. Measured on one violin that holds a note for four seconds: the
  level moves by 1.0 dB (standard deviation of tenths of a second) against 0.3 dB at Human 0.
- **A line has a shape** (`kContour`): a note is 0.2 dB louder for every semitone it lies above
  where its colour has been playing, up to 1.2 dB either way.
- **Slides** (`StringReader::glides`, a generator of its own). One slide takes up to 30 % longer
  or shorter than the next. From a minor third on, some are carried over (`kCarried`: 12 in a
  hundred for a soloist at Legato glide 50 %, 0.7 of that for a quartet and 0.4 for a desk): 2.2
  times as long, leaving late and landing softly. And of the long notes after a rest only one in
  four slides in from below (`kSlideInOf`); at Human 0 every one does, as written.

The vibrato of a read note was made a quarter less deep (and less again since: see below): the owner found it too pronounced beside the plucks.

Seven sounds were changed after the same verdict (`PERFORMANCE`): Trap Dark Staccato (Knock 30 %,
a lighter bow), R&B Spiccato Riff (the orchestra's instruments and the settings of Film Ostinato,
lighter), Boom Bap Chamber Stabs (no mute, less saturation, the top open to 11 kHz), Disco Stabs
(the held chord no longer falls), Felt Quiet Quartet (less mute, nearer the bridge, more rosin,
the filter open), Modern Classical Sul Tasto (no slides in, a shorter glide) and Pop Vocal Pad
Strings (a shorter glide).

## How a bowed note begins, and demo phrases from real music

The owner's second verdict (25 December 2026, late) was about the start of a note: "focus on how
the initial sound is formed by a human player", "the start somehow feels too abrupt", "start at a
lower volume", "every stroke is unique", and the vibrato "too quick, pronounced, and uniform".

- **Build-up.** On a violin the tone takes 70 to 130 ms to reach nine tenths of what it will be,
  a clean attack about 120 ms, and only two to five attacks in ten are clean (Guettler and
  Askenfelt, "Acceptance limits for the duration of pre-Helmholtz transients in bowed string
  attacks", J. Acoust. Soc. Am. 101, 1997). The reading brought notes in faster than that. The
  bow now takes 60 to 45 ms at mp and mf, 38 to 28 at f and 22 to 16 at ff on top of the Attack of
  the sound (`Dynamics::kAttackMs`), and with Human a note begins low and grows into itself
  (`NoteReading::late`, `kLate`: the attack curve is bent under a straight line). Measured on the
  violins of Pop Octave Hook: within 3 dB of its level after about 115 ms, from 10 dB lower in the
  first hundredths of a second than before.
- **Every stroke its own** (`kNuance`, now three times the bow weight, twice the place and the
  level, twice the spread of the build-up time: 30 % either way).
- **Vibrato** (`kVibratoSlower`, `kMoves.vibrato`): 8 % slower than the players' own speed, 6 %
  faster or slower from note to note, another seventh less deep (11 cents either way at velocity
  60 and Vibrato 50 %), and its depth and speed wander within the note with the arm, by up to
  30 % and 4 %. Measured vibrato of cellists: 5.3 to 6.5 Hz, 10 to 17 cents either way, smaller
  at the ends of a phrase.
- **Phrases from real music**, all long out of copyright (`Tests/PerformancePhrases.h`):
  "Greensleeves" for Indie Close Violin, "The Irish Washerwoman" for Folk Fiddle Slides, the
  beginning of Pachelbel's Canon for All-Round Quartet (a colour for each of its four parts), and
  the first four bars of Mozart's "Eine kleine Nachtmusik" for All-Round Solo Violin, All-Round
  Chamber Strings and "Intelligent Strings". Disco Stabs has a run up the scale into its held
  chord, which falls again (Frill amount 35 %), and the tremolo of Trance Run and Tremolo comes in
  under the hammered note.
- Indie Close Violin counts a note as short only under 200 ms, and Folk Fiddle Slides bows every
  note: a tune is sung on the string.

## Slides as hands make them, and how the bow catches the string

A hand that shifts does not rub the whole way along the string as a pitch wheel bends a note: the
finger is light on the way, lands just short of the note and rolls into it (what string players
call a portamento, a slide at one end of the interval). So of a slurred leap only the landing is
heard (`glideHeard`): of a tone 1.3 semitones, of a fifth 1.7, of an octave 2; of a slide that is
carried up to twice as much, never more than a fourth. The time is as before. While the finger
slides the bow is lighter and the tone duller, and a carried slide begins with the lightest bow
(its level dips by up to 45 %). A slide by the pitch wheel lightens the bow too.

No two catches of the string are alike (`kBite`, a generator of its own): for a soloist at Human
50 % about 45 of 100 bowed starts were clean at first (now 58, see "Every player a person"); in 30 the string slips for a moment under a bow that
is too light (airy, the note a little later), in 25 it creaks under one that is too heavy, for 35
to 80 ms. After Guettler and Askenfelt, who found that only 20 to 50 % of a player's bowed attacks
are clean ones. At Human 0 every catch is the same clean one.

A note that comes in under its colour now grows in over a second more (`kComesIn`) and keeps its
level back longer; and a colour that has rested for a second and comes in with a held note or a
tremolo while another colour plays is an entry, which grows in 0.7 times as far (`kEnters`).

The demo phrases of the sounds that were sent back are new, four of them from real music written
down from memory: the theme of Haydn's quartet op. 76 no. 3 (Pop Verse Quartet), the beginning of
Vivaldi's "Spring" (All-Round Chamber Strings, Intelligent Strings), of Bach's Air (Indie Warm
Pizzicato: the bass plucked, the tune bowed) and of Saint-Saens' "The Swan" (Indie Solo Cello).

## Every player a person

Until here every note was drawn anew: a desk's third player was heavy-handed on one note and
light on the next. Now a note that is read is played by persons (`AcousticParams::persons`,
`AcousticNote::asPersons`, `personTrait`). What is drawn for a note is brought most of the way to
what the player on that chair always does: how heavy the bow is, where on the string it sits, how
loud the player is, how fast, wide and late the vibrato, how quick the bow, how late the start.
And a person has what a note has not: the tilt of the bow (less hair, less grip, a softer tone),
how straight the bow is drawn (a crooked bow wanders along the string as it travels, so the tone
changes within the stroke), how the instrument rests on the player (it sways, two or three times
in ten seconds, and level, bow weight and contact point sway with it), and a box of the player's
own. A person is a row of fixed numbers, not a generator: the same player sits on the same chair
in every song. Measured cellists do keep a contact point, a bow speed and a bow force of their own
whatever they play (Chudy, Dixon and Perez 2013: means of 4.5 to 7.4 cm from the bridge between
six players in one scale).

Who plays a note is settled by the reader (`StringReader::down`): a colour has four chairs, a line
by itself stays with its player whatever it leaps, and where several notes of a colour sound at
once each goes to the free chair whose last note was nearest, so that four parts written in one
colour keep their four players. At Human 0 nobody is anybody.

The bowed short strokes of one to three players get more of the bow's overtones
(`kStrokeBright`, `ShortStroke::Plan::crisp`): measured on one violin, a staccato G4 had its second
to fifth overtone 12 to 16 dB lower than the same G4 held, which made short notes of a soloist
sound like a pipe. With it they lie within a few dB of the held note's.

Also: fewer and softer creaks (11 of 100 starts, never with more than 0.6 times more bow noise), a
note that comes in grows over 1.6 s more and an entry as far, and with Frills at 90 % or more a
note that is leant on is lifted into from below as a fiddler does (a scoop by the playing finger,
not a glide from the note before).

What is not there: the families do not yet differ in more than they did (vibrato rate, catch time,
string and box are their own; bow weight, hold and shifting habits are still one rule for all),
and bow speed and pressure are not yet separate quantities in the held-note model: both act
through the bow's weight and the level.

## How a short stroke begins

A staccato, a bounced bow, a marcato and a pluck of a note that is read get a beginning of their
own (`AcousticParams::Begins`, `kLands` in `AcousticReading.h`, a generator of its own). The stroke
as it is written in `AcousticStrokes.h` is not changed: where nothing is read, and at Human 0,
every figure is multiplied by one, and the older sounds keep every sample. With Human, for a
soloist at 50 %: the bow takes 1.25 times as long to bite and half an octave less or more from
stroke to stroke (`rise`), it leans in 0.88 times as hard, 12 % more or less (`accent`), it
scratches and rubs up to 40 and 35 % more or less, and the box knocks 0.8 times as much, 40 % more
or less. A bow is set down, not dropped, and never twice the same way. Of what makes held notes
unlike each other (bow weight, place, level) a short stroke gets a third. Measured on one violin,
eight staccatos are loudest 54 ms after their start against 52 ms: the difference is small on
purpose, and the level from stroke to stroke already differs by the players' own Human.

What is not there: the players of a desk still slide as one (shorter, but together), a soloist's
notes still begin exactly where they are written, and what the owner hears as "not strings" in a
sound (a tone like a voice, an organ or a filter) is the model's tone, which these changes do not
touch.

## A slur however short, and pieces played from their scores

A slur is drawn as two notes that overlap. Until here that only held for notes long enough to be
bowed: in a sound whose short notes are staccato, the fast notes of a slurred run were all separate
strokes. Now a note that begins while the note before it in its color is nearly over (it stays for
20 to 300 ms yet, and has been held for longer than that already) is bowed on, however short it is
(`JousimiesEngine::isSlurredTo`, the `under` of `StringReader::down`). The notes of a chord begin
together and stay the strokes they are; notes that only touch do too. Where a slur begins on a short
stroke, which no bow can go on from, the bow takes the next note up within 30 ms without a start of
its own (`kBowTakesUp`). Render test 35 p.

This reaches two of the sounds the owner had approved, where their phrases have short notes drawn
overlapping: Folk Uneven Quartet (2 notes) and All-Round Full Section. The other approved sounds
play their phrases sample for sample as before.

Five sounds now call a note short only under 200 ms, not 400 (`upto=.5`: Pop Verse Quartet, Indie
Solo Cello and the All-Round soloist, quartet and chamber strings), so that the eighths of a slow
movement and the sixteenths of a Bach prelude are bowed and a note has to be drawn short to be short.

`Tests/PerformanceScores.h` holds bars of eleven pieces note for note: every part, slurs as
overlaps, staccato dots as half the note, dynamics as velocities (pp 0.35, p 0.5, mp 0.64, mf 0.78,
f 0.9, ff 1; an accent 0.12 more). It is written by `tools/bench/scores/gen.py` from the MIDI files
and LilyPond sources of the Mutopia Project, which are not kept here: the program reads the notes of
a part in order from the engraving (`ly.py`) and takes them only where they agree, onset by onset,
with the MIDI file of the same edition. Not in there: hairpins (except in Grieg and Gounod, whose
MIDI files carry them), trills, figured bass.

| Sound | Piece |
|---|---|
| Pop Verse Quartet | Haydn, quartet op. 76 no. 3, second movement, bars 1 to 8 |
| Trap Dark Staccato | Vivaldi, "Winter", first movement, bars 1 to 7 |
| R&B Spiccato Riff | Mozart, Eine kleine Nachtmusik, Rondo, bars 1 to 16 |
| Soul Section Slides | Gounod, "Ave Maria", the violin's first eight bars |
| Boom Bap Chamber Stabs | Beethoven, symphony no. 7, Allegretto, bars 3 to 18 |
| Trance Run and Tremolo | Vivaldi, "Summer", third movement, bars 1 to 19 |
| Film Legato Violins, Film Legato Cellos | Grieg, "Aase's Death", bars 1 to 8 |
| Indie Solo Cello | Bach, cello suite no. 1, Prelude, bars 1 to 8 |
| Indie Warm Pizzicato | Bach, Air (BWV 1068), bars 1 to 6: first violin and bass |
| All-Round Solo Violin | Bach, partita no. 3, Gavotte en rondeau, bars 1 to 8 |
| All-Round Chamber Strings | Mozart, Eine kleine Nachtmusik, first movement, bars 1 to 10 |
| Intelligent Strings | Vivaldi, "Spring", first movement, bars 1 to 13, then the Mozart |

Still written from memory: Pachelbel's Canon (All-Round Quartet) and "The Irish Washerwoman" (Folk
Fiddle Slides), whose leant-on notes now get a cut, a step up for a twentieth of a second. The two
disco sounds play new parts inside the idiom (circle of fifths, octave stabs on the off-beat
sixteenths, a pentatonic run that ends on the last sixteenth before the bar, a held octave that
falls): no record is copied.

## Performance Strings: sounds made for one job

Forty sounds of the category Performance Strings come after "Intelligent Strings" in the bank
(rows of `PERFORMANCE` in `tools/make_presets.py`). Each is made for one job in one kind of track
and uses two to four strokes, not all ten: colour 1 is the job, at most two more colours are named
in the description, and every colour after those plays as colour 1, so that a pattern whose notes
happen to be coloured does not change its stroke. All of them have Plain at 99. Players are the
players of a note and the ones behind them (Section). The phrase is the one the sound is tried
with, at its tempo (`Tests/PerformancePhrases.h`; `tools/bench/phrases.cpp` renders and measures
them, render test 35 f plays them).

**Pop and ballad**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| Pop Vocal Pad Strings | The pad under the vocal. Every note is bowed, overlapping notes slur, soft keys swell in. | Orchestra, 4 + 8 | Auto: very short notes bowed | none | "pad" at 96 |
| Pop Chorus Lift | A full section for the chorus. Long notes sing, short ones are clean staccato. Colour 2 is a tremolo. | Orchestra, 6 + 12 | Auto: very short notes staccato, short up to 400 ms | 2 Tremolo | "lift" at 110 |
| Pop Verse Quartet | A quartet for the verse, one player to a note. Close and dry. | Orchestra, 1 | Auto: very short notes staccato, short up to 400 ms | none | "quartet" at 84 |
| Pop Octave Hook | Violins for the hook, bright enough to cut. Play it in octaves. | Violins, 4 + 6 | Auto: very short notes staccato, short up to 340 ms | none | "hook" at 118 |
| Ballad Swell Strings | Slow, wide swells for a ballad. Soft keys take their time, hard keys lean in. | Orchestra, 5 + 10 | Auto: very short notes bowed | none | "pad" at 68 |
| Pop Pizzicato Bounce | Plucked strings that bounce along. Colour 2 bows a long note over them. | Orchestra, 4 + 4 | Pizzicato | 2 Bowed | "bounce" at 108 |

**Hip-hop, trap and R&B**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| Trap Dark Staccato | Dark low stabs for trap. Every note is short, hard keys hammer. Colour 2 holds a note, colour 3 shakes. | Cellos, 5 + 6 | Staccato | 2 Bowed, 3 Tremolo | "dark riff" at 140 |
| Trap Pizzicato Melody | A plucked melody that stays plucked, whatever its length. Hard keys snap. | Violins, 3 + 2 | Pizzicato | 2 Snap pizzicato | "trap melody" at 140 |
| R&B Spiccato Riff | Light bounced bows for a riff of sixteenths. Colour 2 bows an answer. | Orchestra, 4 + 4 | Spiccato | 2 Bowed | "riff" at 92 |
| Soul Section Slides | A seventies soul section. Overlapping notes slide into each other, long ones slide in from below. | Orchestra, 4 + 6 | Auto: very short notes staccato, short up to 400 ms | none | "soul" at 88 |
| Trap Tremolo Tension | Shaking bows for tension. Soft keys shiver, hard keys bite. Colour 2 holds, colour 3 stabs. | Orchestra, 4 + 8 | Tremolo | 2 Bowed, 3 Staccato | "tension" at 130 |
| Boom Bap Chamber Stabs | Dusty chamber chords, as cut from a record. Notes up to a beat are stabs, longer ones are bowed. | Orchestra, 3 + 3 | Auto: very short notes staccato, short up to 800 ms | none | "chops" at 90 |

**House, disco and trance**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| Disco Stabs | Disco stabs: every note short and bright. Colour 2 holds a chord and lets it fall. | Violins, 6 + 10 | Staccato | 2 Bowed | "disco" at 122 |
| House Off-Beat Staccato | Tight chords for the off-beat. Colour 2 bounces lighter, for a run. | Orchestra, 5 + 6 | Staccato | 2 Spiccato | "off-beat" at 124 |
| Breakdown Pad Strings | A long, filtered pad for the breakdown. The mod wheel opens it. | Orchestra, 6 + 16 | Auto: very short notes bowed | none | "pad" at 128 |
| Trance Run and Tremolo | Runs into the drop: fast notes bounce, a repeated note shakes. Colour 2 is a tremolo to hold. | Violins, 6 + 10 | Auto: very short notes bounced, short up to 400 ms, a repeated pitch shakes | 2 Tremolo | "run" at 138 |
| Trance Pluck Arp | A pluck for arpeggios, with an echo in time. Colour 2 is a bounced bow. | Violins, 4 + 4 | Pizzicato | 2 Spiccato | "arp" at 138 |
| Disco Lush Section | High, sweeping lines over the groove. Overlap the notes and they glide. | Violins, 6 + 12 | Auto: very short notes staccato, short up to 400 ms | none | "sweep" at 120 |

**Film, game and trailer**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| Film Ostinato Low | A driving low ostinato: bounced bows, hard keys dig in. Colour 2 is staccato, colour 3 marcato. | Orchestra, 6 + 8 | Spiccato | 2 Staccato, 3 Marcato | "ostinato" at 120 |
| Film Ostinato High | The ostinato for violins and violas. Colour 2 is staccato, colour 3 a tremolo. | Orchestra, 6 + 8 | Spiccato | 2 Staccato, 3 Tremolo | "ostinato" at 126 |
| Film Legato Violins | A theme for the violins. Overlap the notes for legato: the finger slides. | Violins, 6 + 12 | Auto: very short notes bowed | none | "theme" at 72 |
| Film Legato Cellos | The theme for the cellos, warm and close to the voice. | Cellos, 5 + 8 | Auto: very short notes bowed | none | "theme" at 66 |
| Film Sul Tasto Bed | A soft bed, bowed over the fingerboard. Barely there under dialogue. | Orchestra, 6 + 12 | Auto: very short notes bowed | none | "bed" at 60 |
| Film Suspense Tremolo | Tremolo near the bridge, for suspense. Colour 2 is harmonics for the top, colour 3 holds a bass. | Orchestra, 5 + 10 | Tremolo | 2 Harmonics, 3 Bowed | "suspense" at 80 |
| Trailer Marcato Hits | Hard hits for a trailer: every chord lands and holds. Colour 2 is staccato, colour 3 a tremolo. | Orchestra, 6 + 16 | Marcato | 2 Staccato, 3 Tremolo | "hits" at 100 |
| Action Col Legno | The wood of the bow for action cues. Colour 2 snaps a pluck, colour 3 bounces. | Orchestra, 6 + 6 | Col legno | 2 Snap pizzicato, 3 Spiccato | "action" at 132 |

**Indie, folk and singer-songwriter**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| Indie Close Violin | One violin, close to the microphone. It sings: only a tap is short, and it slurs and slides by itself. | Violins, 1 | Auto: very short notes staccato, short up to 200 ms | none | "greensleeves" at 84 |
| Indie Solo Cello | One cello, close and woody. Made for a line under a voice. | Cellos, 1 | Auto: very short notes staccato, short up to 400 ms | none | "tune" at 80 |
| Folk Uneven Quartet | Four players who do not quite agree, on gut strings. Short soft notes are plucked. | Orchestra, 1 | Auto: very short notes plucked or bounced by the key, short up to 400 ms | none | "quartet" at 92 |
| Folk Fiddle Slides | A fiddle: hardly any vibrato, every note on the string, a repeated note shakes. | Violins, 1 | Auto: very short notes bowed, a repeated pitch shakes | none | "washerwoman" at 112 |
| Indie Warm Pizzicato | A warm pluck on gut strings, left to ring. Colour 2 bows. | Orchestra, 2 | Pizzicato | 2 Bowed | "bounce" at 96 |

**Ambient and modern classical**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| Ambient Harmonics | Glassy harmonics that hang in the air. Colour 2 bows a low note under them. | Orchestra, 4 + 8 | Harmonics | 2 Bowed | "glass" at 60 |
| Ambient Slow Swell | A very slow swell: hold a chord and wait for it. | Orchestra, 6 + 16 | Auto: very short notes bowed | none | "bed" at 50 |
| Felt Quiet Quartet | A muted quartet, as quiet as felt. Nothing is ever short. | Orchestra, 1 | Auto: very short notes bowed | none | "quartet" at 60 |
| Ambient Tremolo Shimmer | A high shimmer of quiet tremolo. Colour 2 is glass above it. | Violins, 6 + 12 | Tremolo | 2 Harmonics | "shimmer" at 60 |
| Modern Classical Sul Tasto | A small section without vibrato, over the fingerboard. Still and exact. | Orchestra, 2 + 2 | Auto: very short notes bowed | none | "bed" at 66 |

**Ensembles by size**

| Sound | Its job | Players | Colour 1 | Other colours | Phrase |
|---|---|---|---|---|---|
| All-Round Solo Violin | One violin for anything: short notes short, long notes sung. | Violins, 1 | Auto: very short notes staccato, short up to 400 ms | none | "nachtmusik solo" at 132 |
| All-Round Quartet | A string quartet for anything: short notes short, long notes sung. | Orchestra, 1 | Auto: very short notes staccato, short up to 400 ms | none | "canon" at 72 |
| All-Round Chamber Strings | A chamber section for anything: short notes short, long notes sung. | Orchestra, 3 + 3 | Auto: very short notes staccato, short up to 400 ms | none | "nachtmusik" at 132 |
| All-Round Full Section | A full section for anything: short notes short, long notes sung. | Orchestra, 6 + 14 | Auto: very short notes staccato, short up to 400 ms | none | "all-round" at 104 |

What a sound of the kind is tried for: its phrase without a restart, nothing over full level, no
step between two samples over 0.3 of full level, its loudest second between -32 and -12 dB, and 24 dB
or more gone three seconds after the last key.

## "Intelligent Strings", the one sound for everything: how dependable it is

It is set for a whole arrangement in a piano roll: a very short note is a staccato (never a pluck
by accident), a repeated pitch is not turned into a tremolo, and FL Studio's usual velocity is
plain. Colours 2 to 10 keep their strokes, so a pluck, a tremolo or a bounced bow is there when it
is asked for by colour. With its own phrase (chords, a line, short notes over them) it reads 19
notes as bowed and 37 as staccato, and nothing else.

Where it falls short, plainly:

- It is dependable where the length of a note is known before it sounds: FL Studio's piano roll.
  Played by hand, or in a host that sends plain MIDI, every note begins with the bow, and only
  its end is shaped. A fast run played live is bowed, not bounced.
- A pattern that already has coloured notes changes strokes with it, because colours 2 to 10 are
  strokes here. The Performance Strings do not do that.
- One sound cannot sit in every mix. It is a middle-sized section in a middle-sized room. A close
  quartet, a wall of film strings or a dark low stab are other sounds: take the Performance
  Strings for those.
- Bounced bows and plucks never come by themselves here. That is the price of no surprises.

So: a dependable first choice for sketching a whole arrangement in FL Studio, and the place to
learn the colours. For a finished track the sound made for the job is the better one.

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
- Render test 35: what a sound settles about Auto (a to d), the forty Performance Strings in the
  bank (e), every one of them with its phrase (f), notes that are never alike (g, i) and a change
  of stroke that is prepared (h), slides (j), a held note that is not held still (k), a note that
  comes in under its colour (l), how a short stroke begins (m), how the bow
  catches the string (n), every player a person (o).
- MIDI test 7: channels as colours, with bend, mod wheel and expression of one channel.
- The stand-in FL host: 334 parameters with the first 309 where 0.8.0 has them, the names of the
  colours, a length from the piano roll, the seventeen bars.

## How a bowed note starts, the noise of the bow, and the fingers of a player alone

Measured first, on the recorded solo violin that is here (fifteen notes soft and fifteen loud; measured only, never
heard in the plugin), against one violin of ours. Figures are medians. "Tone to noise" is the level of the overtones
against everything between them.

| | Recorded, soft | Ours before | Ours now | Recorded, loud | Ours before | Ours now |
|---|---|---|---|---|---|---|
| Half of the level after | 185 ms | 283 ms | 285 ms | 25 ms | 45 ms | 11 ms |
| Nine tenths after | 454 ms | 379 ms | 380 ms | 67 ms | 111 ms | 69 ms |
| Tone to noise, first 60 ms | 7 dB | 12 dB | 9.5 dB | 0.4 dB | 11 dB | 0 dB |
| Tone to noise, held | 23 dB | 34 dB | 33 dB | 26 dB | 16 dB | 27 dB |

(Ours: velocity 35 % and 95 %, four notes each. At 70 % the first 60 ms went from 12.6 to 2.5 dB and the held note
stayed at 31 dB. A cello of ours: first 60 ms 2.4, 3.2 and 4.7 dB before, 2.0, 1.6 and 2.1 dB now; held 30, 28.5 and
26 dB before, 29, 29 and 28 dB now. No recorded solo cello is here to set against it.)

What that says, and what was done:

- **The landing.** A recorded loud note is as much noise as tone for its first few hundredths of a second: the hair
  meets the string before the string speaks. Ours was all tone from the first moment. Now the hair lands
  (`Dynamics::kStartHiss`, `AcousticParams::Begins::hiss`): a burst of noise that does not wait for the tone, an
  octave and more below the hiss of the rosin, gone when the string has caught. Much of it on a loud note, hardly
  any on a soft one, none on a note inside a slur or on a bow that only turns, and a quick note has only as much as
  its length carries (`kLandsFull`). A loud note is also a few dB over its level at first (`kLandsDb`,
  `NoteReading::lands`). No two landings are alike (`landDice`).
- **The steady noise.** Ours grew with the dynamic and the recorded one falls: a firm bow holds the string. The row
  `Dynamics::kRosin` now falls from mf on. The short strokes keep their own row (`kRosinStroke`): their scratch is
  the stroke's and was fitted by ear.
- **A hiss that was a wrong reading.** A long soft note from G5 up was played as a harmonic whenever its key, as
  read, was under velocity 24. A melody marked piano got there. Now only the very softest keys do (velocity 15 at
  Frills 50 %). On the G5 of "Soul Section Slides" the noise between the overtones fell by 19 dB.
- **A slur of a player alone** is a finger put down or another string taken. A shift is made with a finger as
  light as for a harmonic, so nothing of the way is heard (Dounis, quoted by The Strad). What is left is the finger
  arriving: a seventh of a semitone at most, in 25 ms (`kFingerFalls`, `kFingerTakes`). Only a slide that is meant is
  heard: carried, onto a note of a quarter of a second or more, a sixth away at most. Desks slide as they did.
- **A fiddle** (Frills from 90 % on) ornaments with the fingers on the bow that is going: a cut, the finger above
  flicked for about 28 ms, before a repeated note and about a third of the others; and a roll round a note of 0.3 to
  0.9 s: the note, a cut, the note, a tap of the finger below, the note (`NoteReading::flicks`, `rollDice`).
- **A part that comes in** takes up to 3.2 s longer, never more than three quarters of a note whose length is
  known, and stays low for most of that (`NoteReading::enters`).
- **A tremolo that is read** comes in 5 to 8 dB under itself and is there after a quarter of a second; its strokes
  die away about two thirds as far, the first is not knocked, and no stroke is as deep as the last
  (`Begins::shake`, `shakeDice`, the engine's `rng8`).

Looked up: how fiddlers play cuts, rolls and slides (violinspiration.com, "Ornamentation in Irish music"); shifting
and the two ways of a portamento, on the old finger or on the new one (The Strad, "How to shift correctly on the
violin"; violinlounge.com, "Shifting vs glissando vs portamento"); the idioms of disco strings (vi-control.net,
"What are the idioms and techniques behind funk / disco strings": stabs, falls repeated on the beats, runs that are
mostly five-note scales and end on the last sixteenth before the bar, slow legato lines with a fall now and then,
answers in the gaps of the vocal). The demo of "Disco Lush Section" is a new part made of those habits. For soul
slides the sources found name the arrangers (Gene Page, Paul Riser, the Philadelphia arrangers) and not their
technique: what is used here is what the string sources say of a slide (it sits at one end of the interval, the
bow is light at its start, the vibrato comes after the landing).

For the Bowshots, when their time comes: soul lines want a slide into the long note of a phrase and a fall off its
last one; trap lines in the spirit of Vivaldi's "Winter" are repeated staccato chords that build by adding parts;
riffs in the spirit of Mozart's Rondo are bounced eighths with slurred pairs; an octave hook wants an answer.

Missing, and not faked: a recorded solo cello to fit the cello's start to; the bow's speed and its weight as two
things in a held note; a string crossing that is heard as one; a fiddler's bowed triplet; double stops with a drone
string under a tune.

## The flute in the held tone, and a fiddle's slides

Held notes of one player were heard as a flute or an organ. Measured on the recorded solo violin against one violin
of ours (seven notes each, the level of every overtone against the strongest of the first three, medians):

| Overtone | 6 | 7 | 8 | 9 |
|---|---|---|---|---|
| Recorded, soft | -17 | -17 | -22 | -22 |
| Ours before, soft | -29 | -24 | -29 | -30 |
| Ours now, soft | -17 | -19 | -25 | -26 |
| Ours before, medium | -25 | -28 | -33 | -30 |
| Ours now, medium | -18 | -17 | -24 | -24 |

The low overtones were as strong as the fundamental and the row above them fell away: the shape of a flute. What
decides it in the model is where the bow sits. A player alone bows nearer the bridge than the middle of a section
does: `StringReader::kForward` puts a held note of one player 0.38 of Position further, of two or three 0.25, of a
desk 0.1, and half of that at the loudest, where the tone was right (a recorded section lay only 2 to 6 dB over
ours). Still open: from the tenth overtone on ours is 3 to 5 dB under the recording at every dynamic, and the
overtones of the recording move by 2.5 to 3.4 dB within a note where ours move by 1 to 2.5: that is the vibrato in
the body, and more vibrato was heard as too much.

Also: a loud landing has a quarter less noise and level; a quick bowed note comes in in as little as three tenths
of the time a long one takes, so that it does not trail a section; a tremolo's strokes die away half as far and
differ more in depth, weight and length (`rng8`); a carried slide of a soloist is three tenths quicker.

A fiddle's slides (Frills from 90 % on), after violinspiration.com, meadowlarkviolin.com ("Trills, turns,
mordents, slides and grace notes") and dummies.com ("How to slide on the fiddle"): the same finger starts a half
step below and slides up while the bow is going (`NoteReading::slideFrom`); quick on a quick note and slower on a
long one (`kSlideShare`: 22 % of the note, 35 to 140 ms); never in a straight line, it hurries at its start or at
its end (`slideCurve`); on most leaned-on notes and one in eight of the others; and one in five of the longer notes
ends with a downslide of a half step that is done when the bow is (`fallAt`, `fallFor`).

On the disco records themselves (Bee Gees, ABBA, Boney M) nothing was found that describes their string writing
bar by bar: the two disco parts follow the habits the general sources name (stabs, pushed sixteenths, answers in
the gaps, runs into the bar, a held top note).

## What is measured on the clip itself, and where a section sits

Several changes of the rounds before were made in the reader and proved in tests, and were not in the demo the
owner listened to: the bowed entry of "Pop Pizzicato Bounce" counted as an entry only while a key of another
color was down, and plucks are not held, so it rose in half a second in three versions running; and "Folk Fiddle
Slides" had one slide in twelve seconds, because only hard keys were slid into. So a fault that is heard is now
measured on the rendered phrase, at the place it was heard, before and after. `tools/bench/phrases.cpp` lists a
phrase's notes (`NOTES=1`) and plays chosen colors alone (`COLOURS=1`) for that.

Recorded players measured this time (never heard in the plugin): the bowed cello of the University of Iowa
Musical Instrument Samples (pp, mf, ff on three strings), and the section tremolos of violins and cellos of the
VSCO 2 Community Edition.

| What was heard | Measured | Recorded | Before | Now |
|---|---|---|---|---|
| The bowed entry under plucks does not grow | time to reach its level, inside the mix | (a hairpin over bars) | 0.4 s | 3.4 s, from more than 30 dB under |
| Woodwind hiss in a soft section | overtones from 2.5 kHz up of a soft A4, against the whole note | -14 dB | -27 dB | -18 dB |
| .. | the noise between them, against those overtones | 18 dB under | 12 dB under | 24 dB under |
| A tremolo that drones | the band from 1.5 to 4 kHz against the band below it, soft / medium / loud | -4 to -6 dB | -20 / -14 / -10 | -8 / -5 / -3 |
| Bow noise of the solo cello | noise between overtones 6 to 12, against the note | -32 to -40 dB | -27 / -23 / -25 | -35 / -31 / -32 |
| The loud cello's start | time to half its level, and how far over its level it goes | 54 to 92 ms, never over | 24 ms, 2 dB over | 50 ms, 1.7 dB over |
| Fast notes that are not together | how clear a written start is, against the level between starts ("All-Round Chamber Strings") | 17 to 43 in the fast sounds that were approved | 1.2 | 2.5: better, not solved |
| A fiddle without slides | slides heard in the demo | | 1 in 12 s | 8 into the long notes |

What was done for each:

- An entry (`kEntersAmong`): others play when one of them struck a note within 1.5 s, held or not.
- The hiss was not too much noise but too little string. A soft note is not bowed with a weak arm: a soft held
  note keeps so much of Bow (`kFirm`: 0.25 for one player, 0.45 for more), a loud one gets none of it. Bow weight
  raises the overtones by 8 dB and lowers the noise by 3; Position, the lever of the round before, raises both.
  A heavier bow is also a louder one: `NoteReading::evens` takes that back, so that the note is as loud as its key.
  Two players are still 5 to 7 dB short of the recorded section on those overtones.
- A read tremolo is brighter (`kShakeBright`, through `ShortStroke::Plan::crisp`, twice that at its softest) and is
  turned down as much as that makes it louder (`kShakeLess`); a soft one begins 7 dB further under itself and
  takes a third of a second longer to be there (`kShakeSoftDb`, `kShakeSoftFor`), as the recorded soft tremolos
  do (half their level after 0.2 to 0.7 s). Still open: above 4 kHz a soft tremolo is 15 dB under the recording.
- The lowest held notes of one to three players have 70 % less of the bow's noise (`kLowHush`: all of it from G4
  up), nothing of the landing's overshoot and begin 3 dB under their level (`kLowUnder`), and a loud one takes
  40 ms longer (`kLowTakes`). Half of the cello's roughness came from Human, not from Rosin: the sound "Indie Solo
  Cello" has Human at 42 %.
- A quick bowed note (`kQuickNone` 0.12 s to `kQuickAll` 0.5 s): the shorter, the less of the slow start, of the
  slide and of the bow that lets up on the way; nobody carries a slide into a note under a quarter of a second;
  and the players of a desk are together on it (`NoteReading::apart`, `AcousticParams::apart`: a fifth of the 30
  to 55 ms they are apart on a long note). "All-Round Chamber Strings" plays notes under 0.4 s as short strokes
  again.
- A fiddle slides into the notes that have room for it (`kLiftLong` 0.5 s: seven in ten; from 0.28 s on one in
  three), whatever the velocity, in up to 0.2 s.
- A score says what is played, not how: `asPlayed` (Tests/PerformancePhrases.h) lets the part with the tune lead,
  plays a repeated note as a light pulse off the string, puts the weight on the beat and lets a line rise in
  level as it rises in pitch.

### Where a section sits (used for every phrase written here)

- Ranges that sound: violins G3 to about E6, at their best from D4 to A5; violas C3 to A5, best G3 to D5; cellos
  C2 to A4, best C2 to G4; basses E1 to G3. Above E6 a section is thin and exposed: a held top line belongs
  around E5 to A5.
- A stab is a chord of the whole group: cellos on the root, violas a fifth to an octave over it, violins on top in
  the octave over middle C, often in octaves. All its notes are the same length. In disco and soul the stab sits
  around A4, not an octave over it.
- Pop and soul pads: close voicing in the violas and second violins (thirds and sixths around middle C), the tune
  in the first violins an octave over it, cellos on roots and fifths, no doubled thirds below C3.
- Octave lines (disco, film): first violins on top, seconds an octave below, violas doubling the seconds.
- An accompaniment that repeats a note is played off the string and under the tune by a dynamic or two; the weight
  is on the beat.
- A part that comes in under others begins a dynamic or two under them and takes a bar or more to be there.
- Lengths: a stab at 90 to 125 beats a minute is 0.2 to 0.3 s; a detached eighth sounds 70 to 85 % of its place; a
  held note ends a little before the next bow, never into it.

The demos that changed: "Folk Fiddle Slides" plays a slow air ("Amazing Grace", the tune New Britain of 1829)
and then a few bars of the jig; "Boom Bap Chamber Stabs" a part of its own, eight bars of chamber stabs at 90;
"Disco Stabs" its part an octave lower with violas and cellos under it; "Pop Pizzicato Bounce" six bars, the held
note two bars long.

Load was measured old against new in turn: no difference beyond the scatter of the machine on that day (a sound
read between 5 and 8 % from one go to the next). It is to be measured again on a quiet machine before a build.

## The wooden body, measured

Single notes of the solo sounds were set against a recorded cello (soft, medium, loud; G2 to B3) and a recorded
violin (soft and loud; G3 to A5), in three ways: the long-term spectrum in third-octave bands, how unlike the
neighbouring overtones of a note are (the median difference between an overtone and the mean of its neighbours), and
how long a note rings after the bow has left.

| | recorded | before | with Body |
|---|---|---|---|
| Overtones of the cello, how unlike | 5.3 dB | 3.1 dB | 3.4 dB |
| Overtones of the fiddle (bright violin body) | 4.0 to 5.1 dB | 2.4 dB | 3.7 dB |
| Cello from 1.6 to 2 kHz, against the recording | | 6 dB short | level |
| Ring after a cello note | 380 ms | 215 ms | 330 ms (steel strings that ring along) |
| Bow noise of the fiddle, 2.5 to 5 kHz against the note | -38 to -49 dB | -32 dB | -40 dB (Rosin 20 %) |

Even overtones are the tone of an organ pipe. The bright violin body and the smooth low bodies had no small
resonances at all. `Body` (the parameter `acBody`, the slider on the instrument page) lets them go round in every
body, by up to a third more than built (beyond that the direct sound is gone and the tone is even again), and moves
the wide dip and hill of the cello's and the violin's body to where the recorded instruments have them
(`AcousticBodies::kBody`). At nothing every body is as it was, sample for sample. A group of six on gut strings
("Boom Bap Chamber Stabs") and "Intelligent Strings" hardly move by this measure: not solved there.

### The body fitted to a recorded instrument

Bands of a third of an octave say too little about a box. So every overtone of every recorded note was set against
the same overtone of ours at the same pitch (its level against the whole note), for the cello at three dynamics.
What stood at the same frequency soft, medium and loud is the box: the recorded cello had 8 to 15 dB more than ours
around 220 and 430 Hz, 5 dB more near 960 Hz and 1.8 kHz, and 4 to 15 dB less at 150, 380, 600 and 1080 Hz.
Nine resonances were then fitted by a search that brings all overtones of all notes as near the recorded ones as
nine can (`AcousticBodies::kBodyFit`, heard by as much as Body is turned up). After it the overtones are within
about 3 dB of the recording in most bands (the median miss of a single overtone fell from 5.3 to about 4.2 dB,
which is near what nine resonances can do: the rest is the fine structure), and neighbouring overtones are as
unlike each other as recorded at soft (4.6 dB against 4.6; medium 4.1 against 5.3, loud 3.4 against 6.0).
The violin was fitted the same way to one recorded violin, of which there are only eight usable notes: 0.7 of what
the search gave, and a gap that one note decided at a quarter. The basses and violas have no recording and stay.

A held note also stands too still: over 40 ms frames the level of a recorded cello note moves by 0.6 to 1.1 dB and
of a recorded violin note (with vibrato) by 1.3 to 2.5 dB; ours moved by 0.5 to 0.9. A player alone now wanders
1.9 times as far (`kMovesAlone`): the cello reads 0.6 to 0.8 dB, a violin 1.0 to 1.1. The recorded violin's vibrato
moves its tone more than that: not reached.

`Tremolo` (`acTremoloDepth`) is how hard a tremolo shakes: how far its strokes die away between the turns of the bow
and how bright they are. In the middle it is as it was.

A part that comes in grows over 1.6 times its usual time (`kComesIn`): the milder of the two the owner heard.

Not built and not faked: a recorded fiddler was not at hand (the search of Wikimedia Commons did not answer), so
the fiddle's slides follow the written sources only; the solo cello has no vibrato in the recordings, so its
vibrato is not measured; a soft tremolo's top band.

## Fast movements: marked notes, grace notes, and a slide in three parts

**Marked notes.** In a fast movement Auto read the eighths as staccato strokes and the quarters among them as plain
bowed notes, laid on the string like the notes of an adagio. Such a note has no start that can be heard among the
strokes, and it covers the strokes of the other parts: on ten bars of Mozart for four parts (*Eine kleine Nachtmusik*,
bars with running eighths), 38 of 56 written starts were not heard as starts in the rendering. With every note on one
lane of short strokes none was missed, so the reading was at fault and not the strokes. The list of what Auto plays for
short notes has a sixth choice at its end, **Staccato, marked**: short notes as Staccato has them, and a note that is
not slurred and lasts less than a second and a half (`kMarkedUpTo`) is a marcato, a stroke that goes on into the held
note. Longer notes and slurred ones are bowed as before. With it 23 of the 56 starts are not heard: better, not solved.
All-Round Chamber Strings and Intelligent Strings use it.

**Grace notes.** A grace note in a score is written with next to no length before its beat. Played as written it is a
bow stroke of a fiftieth of a second, which is heard as a stumble. `graces` in `Tests/PerformancePhrases.h` gives it
its time before the beat and lets it lead into its note.

**A slide in three parts.** A fiddler's upslide from a half step ran along one curve from the first moment of the note,
and most of it was over before the bow had the string: of a slide of 80 cents, 20 were heard. Now the finger waits low
for the first part of the slide and creeps (an eighth of the way), then goes, faster and faster, and slows down onto
the note (`NoteReading::slideCome`, `kSlideWaits`, `kSlideCreeps`). A slide that hurries at its start waits for a fifth
of its time, one that hurries at its end for two fifths. Measured on a quarter note: 85 cents low for 70 ms at the full
level of the note, on the note after 160 ms. A fiddle also rolls and cuts half as often as it did (`kRollOf`, `kCutOf`):
a flick of the finger on every other note is what a piper does.

## A finger flick is a hand at work

A fiddler's cut or roll was a change of pitch and nothing else, switched in 4 ms with the level untouched, which is
what a roll drawn in a piano roll sounds like. A finger that taps a bowed string does more: while it is down it damps
the string (`kFlickDipDb`, 5 dB) and the bow rides lighter (`kFlickLight`); when it lifts, the bow has to catch the
string again, and the rosin grips for a hundredth of a second (`kFlickCatch`); the finger is down in 8 ms, not 4
(`kFlickEdge`); and the two taps of a roll stray from their thirds of the note (`kFlickStrays`), drawn with the numbers
the roll already had.

A marked note (Staccato, marked) is marked from velocity 0.62 on (`kMarkedFrom`): the detached quarter of a soft
movement is bowed, not struck.

Not found by measurement: the owner hears a flute in the soft passages of Intelligent Strings. Held notes of that
sound, set against a recorded violin section at three velocities, have overtones 4 to 6 at -11 to -9 dB under the
strongest (recorded -13) and overtones 7 to 12 at -25 dB (recorded -25.5), the same as the approved section sounds. How
much the upper overtones move within a note is lower than recorded (1.6 to 2 dB against 2.6), and neither vibrato, Body,
Section, Human nor Movement changes that figure: the first lead for a next round.

## Test pieces that are played, not read out

The owner heard it before the measurements did: several sounds were sound, and what was wrong was how their test
pieces were sequenced. Two tools for that.

**The checker**, `tools/bench/played.py`, plays the piece of a sound once as it is and once for every part alone, and
says part by part: how many bow starts are heard when the part is alone (a slurred note has none, and a long note may
come in softly), which short notes are heard alone but covered in the full piece (that is the arrangement, not the
sound), how late the starts are, how far the parts are apart where they are meant together, the level of every part
against the one that leads, and what gives a machine away in the notes themselves: one velocity for a whole part, notes
that end exactly where the next begins. It lists the places with their time.

**The performer**, `perform` in `Tests/PerformancePhrases.h`, does with a page what a group of players does: one part
leads and the others play under it; a phrase grows to a place past its middle and falls away; the bar has weight; a
line is louder where it is higher; time is taken at the end of a phrase by all parts alike; the parts are a few
thousandths of a second apart and wander; a bow gets room to turn before a note that is not slurred. Nothing is left to
chance that could not be played again.

What the checker found at once:

- Beethoven's Allegretto, as first written out: the theme 6 dB under each of the two parts that sing against it, 37 of
  its 38 starts covered, and all four parts to the sample together. Played: 8 covered, parts 12 ms apart.
- The disco stabs: violins, violas and cellos were one part, struck as by one hand. As three desks they are 8 ms apart.
- The soul section: a slur took 35 ms and one leap in seven was carried as a slide, whatever the notes were, so a sound
  called Slides hardly slid. A section whose Legato glide is over three quarters now means its slides (`kSlidesFrom`,
  `kSlidesAll`): from 85 % on every slur from a whole step on is carried, takes longer, and the bow stays on the string.
  A fourth: about 130 ms on an eased curve. A player alone, and any section up to three quarters, slurs as before.

Pieces that sounds approved by the owner play keep their old playing rules (`asPlayed`), so that they render as they
were approved.

What the owner's ear corrected in the performer: time taken at the end of every phrase and caught up afterwards put the
timing of a steady piece off, so a piece with a pulse takes none (`Playing::breath`), and the desks are 4 ms apart in
the middle, not 12. And a slide is made before the beat: in the soul line a note that is slid into begins early by the
time its slide takes and is on pitch at the beat, and only a long note is slid into.

## A piece as four people played it, and what a held note does

Three rounds of rules (who leads, a phrase's arc, time taken, desks apart) did not make a test piece sound played: the
owner still heard a file read out, "without movement or nuance". The rules were mine. So the yardstick for a whole
piece became what it already was for a single note: recorded players.

**The recording.** A string quartet playing Mozart's quartet K. 465 ("Dissonance"), second movement, in which every
player was recorded on a track of their own ("Streichquartett-Aufnahme zur Verwendung in der Virtuellen Akustik",
Hochschule Düsseldorf, zenodo.org/records/3601097, CC BY 4.0). It is measured and never heard: no sound of it is in the
plugin, the repository or a demo. The notes are those of the Mutopia Project's edition; bars 75 to 84 were proofread
note by note, with their rhythms and slurs, against the printed score the quartet played from.

**The tools**, in `tools/bench/scores/players/` (numpy only):

| Tool | What it does |
| --- | --- |
| `hear.py` | The pitch and the level of one player's track, a hundred times a second. |
| `follow.py` | Finds for every note of the part the moment it begins and ends on that track: the notes are known, so it only has to place them (the pitch must fit, a start is where the level rises, and a row of the same note is divided by its dips). Three passes; the second and third hold each start near the time of its beat. |
| `beats.py` | The time of every beat, from the starts of all four players that are sure. |
| `notes.py` | The piece as it was played (`piece.json`): start, length and loudness of every note. A slur is two notes that overlap, a note repeated is a new stroke, and players who have the same beat are kept within 35 ms of their middle (what remains of a measuring fault would be heard as a ragged ensemble). |
| `lines.py` | The dynamics line of every part: it plays the part alone in the plugin, compares its level with the player's, tenth of a second by tenth, and writes the expression that takes the difference away. Run two or three times. |
| `write.py` | Writes `Tests/PerformancePlayed.h`. |
| `check.py`, `held.py`, `joins.py` | What is heard against what was measured: note starts, the course of held notes, how a slur goes from note to note. |

A phrase can now carry these lines (`Level` in `Tests/PerformancePhrases.h`): the expression of a colour of notes, as a
controller sends it. Nothing in the engine changed for it. `FLAT=1` plays a piece without its lines.

**What was measured** on the ten bars (156 bow strokes):

| | The players | The plugin, notes only | The plugin, as played |
| --- | --- | --- | --- |
| Level inside a held note (0.8 s and longer, 34 of them): quietest to loudest moment of its middle | 8.8 dB | 4.4 dB | 7.8 dB |
| Its course: grows until two thirds of the note, then falls | yes | flat after the start | yes |
| Level of a part against its player's, over the piece (rms) | | 6 to 8 dB off | 1.1 to 1.8 dB |
| A note's start against the player's | | | 10 ms in the middle, 9 in 10 within 40 ms |
| Players who begin together: from their middle | 22 ms in the middle | | kept within 35 ms |
| A slur: the pitch is on its way for | 30 ms | 20 to 30 ms | |
| A slur: the level dips by | 2 to 4 dB | 2 to 3 dB | |
| Portato eighths sound for | 81 % of their time | | as measured |
| Bars of the Andante last | 3.1 to 3.7 s (48 to 58 to the minute) | | as measured |

Two things follow. **A held note is not held**: this is the movement that was missing, it is twice what a held key
gives, and it has a shape. And **the slur was right already**: recorded players go from one note to the next in about
30 ms with a small dip, as the plugin does; a slide is something else, and rare.

One thing was looked for and not found: the players' tone does not get brighter as they get louder in these bars (the
band above 2.5 kHz gains nothing on the whole, within 0.1 dB for every dB; the plugin's gains 0.2 to 0.3). So a
dynamics line moves the level and nothing was added to move the tone with it.

**The bow arm** (`bowArm` in `Tests/PerformancePhrases.h`) gives the held notes of a written test piece that measured
course, for pieces of which there is no recording: the soul line and the held line of the disco theme use it. It is
part of the test pieces, not of the plugin: whether held notes should do this by themselves in the plugin (with Human)
is an open question, because it would change every approved sound that holds a note.

**The other two pieces**, rewritten:

- "soul": nearly every note has a bow of its own, and three times in eight bars a long note is slid into (a fourth, a
  sixth, a third up to the highest note). Before, every slur of the line slid. Violas and cellos hold the chords with
  half the swell of the line. The slide itself is as it was (on its way for 80 to 110 ms, there on the beat): no free
  recording of a soul section with separate tracks was found to measure one on, so its length is still a rule.
- "disco": a new pop-disco theme on Am, F, C, G: a bar of stabs with one leant on and the last pushed ahead of the bar
  line, answered by a bar of four notes of which the last is held and falls; a run into a last stab; the high line
  that grows in over the last two bars.

All-Round Chamber Strings reads a note as short up to 300 ms now (400 before): portato eighths, which players hold for
four fifths of their time, are bowed notes and not staccato.

## Can a program tell the plugin from a player?

A distance in tone does not answer that: two violinists on the same note are 5.3 dB apart in tone, one player on the same note
twice 3.4 to 4.1 dB, and the plugin's player, set for it, 5.1 to 5.9 dB from a recorded one. What tells them apart is what a
note does. `tools/bench/scores/players/tell.py` measures some twenty figures of every note of four movements of Haydn's op. 76
no. 1 (every player recorded alone, in a room without any echo; measured, never heard), and how far each strays from the usual.
It draws a line between the plugin's notes and the players', and tries it on a player and a movement it has not met. 50 % right
is a guess.

| | All-Round Solo Violin as it is | set for it, with Alive |
|---|---|---|
| held notes (0.6 s and longer, 265) | 96 % | 60 % |
| joins between notes (1160) | 86 % | 66 % |
| short notes (52, with the Minuet's) | 83 % | 70 % |

Alive (`acAlive`, `kAlive...` in `Acoustic.h`) is what was lacking: overtones that come and go one by one, a pitch that is never
quite still, an uneven vibrato that is heard in the low overtones too, a bow that all but stops where it turns and brings the
treble back first, and a tone of its own for every stroke. No parameter of the plugin and no preset has it yet; at nothing no
sample is different. Set for it means: Texture 0, Position .5, Vibrato .45, Body .6, Soft starts 0, Attack 4 ms, Rosin .2, Bow .5, Note
lengths 0 (with the usual limits three notes in four of a quick part go to the short strokes, where a player stays on the string).

Found on the way: at one pitch a player's notes differ in brightness (overtones 6 to 20) by 6 to 10 dB, the plugin's by 3 to 5.
Loudness explains 1 to 4 dB of brightness for 10 dB of level. About half carries over from note to note.

The yardstick (`pairs.py`): the same kind of test tells the two recorded violinists apart at 50 % on held notes and 59 % at
joins, a violin from a viola at 63 to 64 %, a viola from a cello at 81 %. Three things brought the joins nearer. A bow that
turns stops first: the note before now ends within 10 ms instead of fading over the dip (dips 5 to 7 dB, players 7 to 8, before
under 4). A bow that eases off or leaves the string takes the top of the note first: the very bright starts of the players (12
dB and more over the rest of the note) are notes that fall 7 to 12 dB in 100 ms, and it is their end that is dark. And a third
of the violin's notes are short strokes, which have all of it now as well.

Last came the hair on the string: where a stroke begins a player's bow is heard between the overtones, 5 to 9 dB more than
ours was, and then it runs clean. More rosin all along the note brought the joins nearer and the held notes further away; the
same noise only at the start (`kAliveRubs`) did the first without the second. A short note's treble was there after 25 ms, a
player's after 11; with the shortest attack it takes 15.

What is not solved: how much the treble of a start differs from stroke to stroke; and the viola and the cello are too full between 0.9 and 2.5 kHz; without the color that stays, the cello's joins are told
apart at 58 %, the violins' at 64 to 67 % and the viola's at 71 %.
The figures of a note are ours, chosen by hand: 50 % would mean that nothing is left in them, not that an ear cannot tell. The
values were chosen on all four movements. The fair judge is therefore the Minuet of the same recording, fetched only when they
were settled: its joins (146) are told apart at 89 % as the sound is and at 73 % now, its notes of 0.35 s and longer (64) at
98 % and 73 %. A percentage from fewer than some hundred notes (the short ones here) moves by twenty for nothing. The
Mozart (K. 465) was recorded with the four in one room, so each microphone hears the others: it serves for tone, vibrato and
note starts, not for what the overtones do.

### A phaser, slides and landings

The first Alive sent the wave a second time from a wandering distance. Its held notes were told apart at 53 % and it sounded like a
phaser: the dips of such a pair lie at equal distances and travel together, and none of the figures asked for that.
`sweep.py` does: how regular the pattern of an overtone and its neighbors is (players 8.4 %, ours was 11.0 %, now 8.2 %). In its
place sixteen narrow bands drift each on their own. That costs some of the other figures (the table has the new ones).

`slides.py` looks for slides in thirty-four tracks of an orchestra (PHENICX-Anechoic, Mozart to Mahler) and the Haydn:
of 6,660 joins of a whole step and more 131 (2 %) are heard as a slide at all. They creep to about a fifth of the way, cross the middle in 40 ms
while the level drops by 6 dB, land near four fifths and settle; from 12 to 88 % in 50 to 100 ms, at the beat or just before it.
A slide of ours was one even sweep (85 ms in the middle half) that all players of a section made as one. Now every player in front goes
the recorded way at a moment of their own (`AcousticNote::slides`): 30 to 40 ms in the middle, 3 to 5 dB. Only a section with a Legato glide over 75 % does so.
None of these recordings is of a soul section, whose players slide more often: how often is taste, how is measured.

`startsort.py` tells detached notes of the Mozart apart by the course of eight bands around their start. The chamber sound was
told apart at 77 % (each part by itself), the two violinists from each other at 64 %, neighboring instruments at 65 to 79 %. A recorded bow lands: it is heard some 25 ms
before the beat and takes 60 to 70 ms to its full level, the treble as slowly as the rest; ours jumped in within 16 ms. With
`kAliveLands...`, one player to a part, and a hall that keeps its treble (between the notes ours was 10 dB too dark) it is 70 %: violins 71 and 66, viola 65, cello 76.
Six players on a part that one person recorded beat against each other, which is heard as a flutter in short notes (1.7 dB, the players 0.7).
The distance of `starts.py` (dB between the curves) did not show any of this: it was as good for the sound that jumped.

### A string under a bow

A sawtooth can be made to drift, dip and brighten like a recorded violin, and its joins were still told apart at 66 %: a turn of the
bow is a string that has to be caught again, and a slide is a string whose length changes under the bow. So the wave of an Alive
player now comes from `BowedString.h`: two waves that run from the bow to the finger and to the bridge, and a bow that sticks and slips
(Smith; McIntyre, Schumacher and Woodhouse). Three things had to be right before it was of use:

- **The string rolls.** Without its twist it scratched for 150 ms after every turn; with it (`kRoll`) it settles in 40.
- **The bow is heavy enough for its place.** Nearer the bridge it has to be heavier (`lightest`). A lighter one lets a low string slip
  twice a swing, which is 6 dB softer and thin: at the usual place that was so for many notes below the middle C. Render test 35 tries every key.
- **Not too far over the fingerboard** (`kFarthest`), where some keys fall into another swing, 5 dB louder.

What it gave: joins 60 % (two violinists 59), held notes 61 % on the four movements; on the Minuet, which no value was chosen on, joins
67 % (before 73) and held notes 74 % (77). A player's notes also stray by some 12 cents from note to note, ours did by 5 (`kAliveSets`).

**Slides** were measured on a violinist alone whose every note is written down (KRAISLER, zenodo 21082251, CC BY 4.0; `shifts.py`): of 384
leaps of 2.5 semitones and more 129 are heard as slides, and there are three of them. In two thirds the old finger slides part of
the way (from the tenth to the half of it, in 30 to 140 ms) and the next one falls; in a sixth one finger goes all the way (60 to 290 ms, the middle one 95);
in an eighth the next finger lands at 52 to 78 % and slides in. The bow gives way by 2 to 16 dB, the middle one by 7. `slides()` draws one of the three for
every slide; on the same notes ours take 75 ms (theirs 70) and 95 (95), and give way by 6. The desk mostly shares the first player's fingering.

`lines.py` with `STEP=.5` goes half the way at each run: the sound follows its line about twice as steeply as the program assumes.

**What it costs.** Written one string at a time it took three to four times the load of the drawn wave (eight keys twice a second: 27 to 40 % of a
core against 9). Now four strings are worked out in one go, with the filters after them, the sixteen drifting bands of a player eight at a time, and
a string takes only as much memory as its note is long (forty strings that each ran through 60 kB kept the processor waiting): 14 % for one player
to a part, 19 % for four with a section behind, 26 % for six. The blind tests give the same figures as before (joins 61 %, held notes 61 %).

**The hand in a long note.** On the long notes of the Mozart the four players shake the pitch by 7 cents after 0.3 s and by 11 after half a second;
ours came to 3 by then (a vibrato that waits 0.4 s and then grows over 0.9 s by the square), and what was left was the slow way of the pitch, heard
as a bend. With Alive the hand grows evenly and in half the time (`kAliveGrows`); the chamber sound was tried with Vibrato 60 % after 0.15 s.

## A section in unison, a drone under a tune, and long notes on a dance record

Three things found on the test phrases, by measurement.

- Players who share a note must not each stray as far as a player alone does. One player's notes lie some 9 cents from
  where they should (`kAliveSets`); several on the same note, each that far off, stood 11 to 20 cents apart on a held
  chord, and the part of the sound that is no tone rose by 6 dB at 2.5 to 5 kHz. With company a player strays 0.35 times
  as far (`kAliveSetsMany`), which takes about a third of that back. A real section of four measures higher still
  on this figure than one player, so it mostly shows that players are many: it is no proof that the sound is clean.
- In the soul phrase the violas held one note through six of eight bars. Its overtones stood as lines that never moved,
  under a tune that did. No voice of the held chord stays on a note from one bar to the next now. The saturation of
  that sound was ruled out (what it adds is 48 dB under the sound), and so was the room (the tail falls 45 dB in 1.5 s).
- The long notes of the disco phrase were sung as a slow movement sings them, with a swell and a fall. A long line on
  such a record is the violins in octaves, on the string at once, bright, climbing the chords a bar at a time and
  growing into the downbeat. A long note that overlaps the one before is read as slurred and comes in slowly: there
  each bar has a bow of its own.

Short bowed notes of the quartet movement, played with the bowed string, are brighter than the players' (the middle
overtones by 6 dB, the high ones by 10) and die sooner (88 ms to 10 dB down, theirs 126). That is measured on 32
notes and not mended.

A player alone strayed too far as well. In a piece for five soloists two violins on the same note stood 10 to 19 cents
apart, and single notes lay up to 34 cents off: the three draws behind `kAliveSets` reach three spreads. A soloist now
gets 0.4 of it (`kAliveSetsAlone`) and never more than 1.2 spreads (`kAliveSetsMost`), about 4 cents at most. Over the
piece the half seconds lay 10 cents apart (one spread) before and lie 7 apart now; the drawn wave without Alive: 6.
The bowed string itself plays 1 to 5 cents flat under the heaviest bow, which is left as it is.

## What the bowed string costs in use

Eight keys struck twice a second are the hardest case, not the usual one: there a section of six players a note has 48
strings under bows and takes 25 % of a core (9.6 without Alive), a section of four 18.5 % (9.7), eight soloists
12.8 % (10.8). In the three test phrases, played as written, the string adds 3 to 5 points of a core (Chamber 13.4
against 8.3, Soul 10.1 against 7.0, Disco 10.6 against 6.0; a plain program, so all of them read a little high).
Short strokes have a string of their own and do not use this one.

Where the time goes with six players a note (sampled): the string 30 %, the players behind 8 %, the sixteen drifting
bands 8 %, the rest of a note about 15 %. Tried and thrown out: stepping the string once a sample at 48 kHz. From
middle C up, and at some bow places on every key, overtones then lie 5 to 60 dB from where they are with two steps
(`ss.cpp` in the work folder of the bench): it is another sound. What was gained without changing a sample: the
sixteen bands of a player in one pass, four fours at a time (4 % of the whole). The string's own step is spread evenly
over its reads, the friction and its writes, with no single costly place.

## The bowed string in the window and in the bank

`acAlive` is the last parameter ("Acoustic Bowed String", 0 to 100 %, nothing by default) and has a slider of its own,
"Bowed string", on the Instrument page of the Acoustic panel, beside Body and Tremolo. At nothing the wave of a player
is drawn as before and not a sample of an older sound or song is different. Three of the Performance Strings are on
the string, with the settings the owner approved by ear: All-Round Chamber Strings (five soloists, no desks behind
them, Human 30 %, intervals as written, the vibrato from 150 ms on), Soul Section Slides and Disco Stabs (Texture at
nothing, Rosin 20 %). For the first of them Vibrato delay goes down to 150 ms now (it ended at 250).

## An entry is drawn, not decided

The reader had a rule for a part that comes in: a held note or a tremolo that joined sounding notes of its colour, or
a colour that came in after a rest while others played, began up to 18 dB under and grew in over a second or more
(`kComesIn`, `kEnters`, `NoteReading::enters`). It is gone. The owner's notes that asked for softer entries were
about how the test pieces were written, not about the sounds: how softly a part enters is the writer's to say, by
velocity or by the volume of the notes, and a sound that decides it takes that away from every song. The rule also
took parts that merely began a few milliseconds after another for entries, and held the first notes of whole phrases
down by 5 to 10 dB.

What it changes: 26 of the 41 phrases, where a part came in; nothing in a sound's own values, and no sound of 0.8.0.
Five phrases whose entry is meant to be soft now say so in their notes (`entersSoftly` in `Tests/PerformancePhrases.h`:
the level line of the colour begins 10 to 14 dB under and rises over two to six beats): the tremolo that ends Pop
Chorus Lift, the sung line of Pop Pizzicato Bounce, the high notes of Film Suspense Tremolo, the tremolo of Trailer
Marcato Hits, and the chord and the glass that join Ambient Tremolo Shimmer.

Soft starts (`acSoftStarts`) is another matter and stays: a setting of the sound, by which a soft key swells in. Nine
of the Performance Strings have it, all slow pads and swells, as they were made: Ambient Slow Swell, Ballad Swell
Strings, Film Sul Tasto Bed, Breakdown Pad Strings, Pop Vocal Pad Strings, Modern Classical Sul Tasto, Felt Quiet
Quartet, Film Legato Cellos and Film Legato Violins. How a single bowed note begins (`kLate`, the landing of the bow)
is unchanged too.

## Fifteen sounds changed after playing them, and two sliders

The owner played the Acoustic Strings of the first build of 1.0 one by one and wrote down what was wrong. Each note was
looked up by measurement before anything was changed, and every other sound of the bank renders sample for sample as
before (`tools/bench/hash_presets.cpp`; render test 25 holds the fifteen to what they are now and the other 888 of
0.6.0 to what they were).

**Crushed String Pad** ("too many artifacts"). Bitcrush at Drive 50 % has steps of 0.095 while the pad peaks at 0.37:
eight steps across the whole sound. Whatever is softer than half a step is silence, so the crushed half of the sound
was silent for 31 to 47 % of the first 200 ms after a key was let go and dead after that, which is heard as
sputtering. At Drive 25 % there are 23 steps and the crushed half follows the note down to 41 dB under its top.

**Disco Falls** ("more time before the drop, difficult to play on a keyboard"). The frill Fall began the moment the
key was up. `acFallAfter` ("Acoustic Fall After", the slider Hold, 0 to 800 ms) is the time a note keeps its pitch and
its bow after the key is up; the sound has 250 ms. At nothing not a sample is different.

**Frills by their own clock** ("are frills tempo synced?"). They are not: a scoop, a slide, a grace note, a fall, a
trill and a swell run in seconds, as a hand does them, and Amount set how far and how long together. `acFrillSpeed`
("Acoustic Frill Speed", the slider Speed) makes every frill take from twice to half its time (a trill from half to
twice its rate) and leaves how far it goes alone. In the middle not a sample is different. Frills in time with the
song are not built: a trill and a swell could follow it, a grace note or a scoop should not.

**Six orchestras that leaned left** (Fortepiano Orchestra, Marcato Orchestra, Orchestral Pizzicato, Orchestral
Staccato, Orchestral Tremolo, Widescreen Strings). It was not the effects: with the reverb off nothing changed. Each
had the key of a note sent to its place between left and right at -0.8 (Widescreen -1.0), on top of the seats of the
orchestra, so that a chord above the staff was 4.2 to 4.8 dB louder on the left. Now -0.3 (-0.4): 1.5 to 2.6 dB, the
seats alone being 1.5. Full String Orchestra has the same setting and leaned by 1.6 dB only: it is as it was.

**Ghost Violin** ("too much noise, and it is constant"). The hiss of the bow lay 10.7 dB under the tone above 1 kHz and
hardly moved: the slow wander was on the weight of the bow, which the hiss does not follow. Rosin .7 to .4, the bow at
.8 of the way to the bridge instead of on it, and the wander also on the bow's place: the hiss is 7.7 dB lower and
moves over 9.7 dB in twenty seconds (5.6 before). What the model cannot do is change the colour of the hiss itself:
there is no destination for it in the mod matrix, and a new one at the end of that list is left for later.

**Bowshots** (phrases of the library as it is; none was added). Loose Pizzicato Loop is now Boundless Pizzicato Loop and
plays Boundless Shuffle (`WAS_CALLED` in `tools/make_presets.py` keeps it at its place in the bank, where a host counts
programs). Plucked Trance Arp played 64 even sixteenths into an echo of a dotted eighth, which left no room for the
echo: it plays Rolling Arp, eighths over a bass note, and the echo fills in. Strolling Staccato plays Bright Riff,
Wood-Block Strings Dancing Riff, both an octave up.

**Diving Pizzicato** ("novelty, not sure how useful") dived a fifth in 0.4 s. It droops a whole step now (measured: 2.0
semitones under after 0.3 s), which a tune survives. **Flicked Riff Strings** ("too out of pitch"): every stroke of its
riff sounds for about 137 ms, and the grace note sat a whole step under it for 63 ms of those, nearly half. With Speed
at 200 % the finger falls after 35 ms. Both are reworked on a proposal, not on the owner's word for the cure: if they
are still of no use they are to be dropped, which moves the sounds after them one place up in the bank.

The balance between left and right of all 1,275 sounds was measured on three chords (low, middle, high; four seconds
each). After the change 64 are more than 3 dB to one side on one of them. 38 of those sweep from side to side by a slow
wave (an LFO on the place between left and right), and four seconds catch them on their way. The other 26 are 3.0 to
4.4 dB to one side on one chord only, high voices of a choir or the low strings of a section: where they stand on the
stage. None of them was changed without a note from the owner.

## A held note is played ahead

What a string section costs the processor was measured part by part (timers around every part of a note, a note
played as the plugin plays it). A third of it was what every player works out once per control block of sixteen
samples: where the bow is and how fast, the pressure, the vibrato, the pitch, how bright the wave is, some 1,900
instructions a player with a dozen sines and exponentials among them. No line of it stands out, so no line could be
made cheaper. Tried first, and thrown out, were three changes that leave every sample alone: the players' waves drawn
four at a time (5 % fewer instructions, 1.5 % less time), answers of repeated sines and exponentials kept (no time at
all: the library's calls are as cheap as a look-up), and resting an instance that is silent (the effects cannot be
skipped without the later samples changing).

What helps is to do that work less often. A note that is held (a sustained bow or harmonics, drawn waves) now works
its slow movements out once for four control blocks and plays those sixty-four samples into a store of its own, which
is handed out block by block (`AcousticNote::render`, `kSpan`). The pitch, which the ear follows most closely, runs
from its old value to its new one sample by sample in between. Where more happens the note looks twice as often, every
two blocks: in its first tenth of a second (`kQuick`), for as long after its key has gone up, and all along an
ornament of the pitch (scoop, slide, fall, grace note, trill). The players behind (Section) follow the same spans.
Short strokes, marcato and the bowed string are played block by block as before, and so are the string machine, the
choirs and the effects: of the 1,275 factory sounds 1,115 keep every sample, among them the three that use the bowed
string, and the 160 that change are the held sounds of the Acoustic and Performance Strings.

**Chance is still drawn once per control block.** A player's drift, wander, the life of the vibrato, the jitter and the
grain each take their numbers in the order they always did, before the players are worked out, and the bow noise of
the blocks in between is drawn there too. So a held chord is the same take as before: while the keys are down it
differs from 1.0 by 0.01 dB per third octave in the middle (95 % of all bands and moments within 0.08 dB; trills up to
2 dB). **After a key has gone up the take is another one**, as it is from one playing of a section to the next: the
bow noise shares a generator with the wander, and the old code let it run one block longer or shorter by a rounding
residue that cannot be brought back. From then on the players' small movements take another path (bands move by 1 to
7 dB from moment to moment; two playings of the old code differ by as much). The forty-one test phrases of the
Performance Strings show nothing that leans one way: thirteen keep every sample, the others are within 0.2 dB in
level, and band by band the mean over all of them is within 0.17 dB of the old.

| eight keys struck twice a second, % of a core | 1.0 | now | |
|---|---|---|---|
| Performance Strings, in the middle | 12.9 | 11.6 | most sounds 10 to 17 % lighter, the best 24 % |
| Acoustic Strings, in the middle | 9.4 | 8.3 | held sounds 14 % lighter in the middle, a pad of one instrument up to 24 % |
| the heaviest held sound (Ambient Slow Swell) | 22.5 | 17.5 | |
| Disco Stabs (six players on the bowed string) | 33.5 | 33.2 | not changed |

All of the sounds of both categories together cost 13 % less (Performance Strings) and 9.5 % less (Acoustic Strings).
What is left is work per sample: the wooden bodies (about 18 %), the stage (about 19 %) and the waves themselves.

A host asks for as many samples at a time as it likes. A note that is played ahead no longer depends on that at all,
and render test 39 holds it: a chord held and let go, and a note that falls and one that trills, are the same samples
in blocks of 5, 23, 100, 256 or of changing length as in control blocks, and a stroke or the bowed string that takes a
note over in the middle of the store leaves no step.

## A quartet that droned

After 1.0 the owner heard in Felt Quiet Quartet "an insect-like monotonous drone" and asked for more of a human
player in the sound itself. `tools/bench/scores/players/drone.py` measures what a held note does: it takes the held
notes (0.8 s and longer) of the four players of the recorded quartet, lets a sound of the plugin play the same notes
one after another, and compares the middles of the notes.

| A held note, in the middle of all notes | The four players | The sound as it was | With the bowed string |
| --- | --- | --- | --- |
| Its overtones move against each other by | 1.7 to 3.1 dB | 0.3 dB | 1.3 dB |
| Its brightness moves by | 45 to 200 cents | 13 cents | 88 cents |
| Vibrato: wide, and fast | 8 to 15 cents, 5.2 to 5.4 a second | 2 cents, 5.5 | 6.5 cents, 5.2 |
| The pitch wanders by | 0.8 to 1.2 cents | 0.2 cents | 1.3 cents |
| What is not tone, 1 to 5 kHz | -15 to -27 dB | -25 dB | -28.5 dB |
| The level over the note | rises 6 to 10 dB until three quarters, then falls 2 to 4 | rises 13 dB to the end, every note alike | rises 11 dB, most of it in the first half |

On the drawn wave the overtones of a held note stand still against each other, whatever the note does as a whole:
that is the drone. Movement and Texture at 100 % and Human at 80 % bring them to 0.5 dB, no further. The bowed string
moves them, because there every overtone comes out of the same string slipping under the bow. So the four players of
this sound now play on it (`acAlive` 1, Texture 0), with Vibrato at 50 %, Vibrato delay at its shortest, Rosin 30 %
and Soft starts 25 % instead of 50. The string plays a vibrato a little faster than the knob says (`kAliveRate`), so
the knob stands at 3.8 Hz, which is heard as 5.2 a second, the speed of the recorded quartet in a slow movement. The
trim was set by hand so that its phrase is as loud as before; no other sound was levelled again.

It costs more: eight keys held take 15 % of one processor core instead of 9. Not done: a player's note falls by 2 to
4 dB at its end, and here it does not. That course is the bow arm of the written test pieces (`bowArm`) and is not in
the plugin.
