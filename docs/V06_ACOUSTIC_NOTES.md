# The Acoustic engine (0.6.0)

A second engine for the strings: bowed and plucked players on wooden instruments. It takes the
place of the string machine when a preset asks for it (`stringEngine` 1, the lamp of Acoustic on
the Synth page), the way the Voices engine takes the place of the classic choir. The string machine
is untouched: with Acoustic off, all 900 older presets render as before, sample for sample.

The owner's wish: not a one-to-one copy of real strings, but a wide range of string sounds that
come closer to them, "from pads and ensembles to staccato, pizzicato, and frills", with presets to
match. Everything is synthesis: no samples and no recorded impulse responses.

## The signal path

```
note -> 1 to 6 PLAYERS (AcousticNote) -> the bus of their instrument (AcousticBus)
     -> the BODIES: a left and a right box per instrument (AcousticBodies)
     -> the STAGE: a few early reflections, not a reverb (AcousticStage)
     -> into the string layer after the ensemble (a section needs no chorus, it is one)

or, with Stage and Section, for held notes:

     -> their DESKS, with up to 16 MORE PLAYERS behind them (SectionPlayers)
     -> four desks per instrument, each with a box, a place and walls of its own (SectionStage)
     -> into the string layer as above
```

The held notes are in `Source/DSP/Acoustic.h`, the section behind them and its stage in
`Source/DSP/AcousticSection.h`, the short strokes in `Source/DSP/AcousticStrokes.h`. It
is a model of the signal, not of the friction between bow and string: cheaper, easier to control,
and in a section the difference is small. By key the
basses play below C2, cellos from C2, violas from G3 and violins from D4, and neighbours share the
few notes around each border; or one instrument plays the whole keyboard.

**A player** is a sawtooth-like pull of the string, rounded by the pressure of the bow and thinned
by where the bow sits, with the rosin's hiss on top; their own tuning, slow drift, vibrato (speed,
depth and onset) and entry; and a bow that travels. A stroke ends where the hair ends (1.5 to 2 s on
a violin, less on a bass), the tone thins toward the tip, rises a little into the turn, and no two
players turn at once. Louder is more bow: faster, firmer, nearer the bridge, so a swell opens the
tone and the hair runs out sooner.

**The strings** (Strings): Even is one ideal string for every note. Gut, Synthetic and Steel give
every instrument its four strings, each with a colour of its own, darker the higher up it is
stopped; a note lies on the highest string whose open note is below it. The open strings then ring
along with the notes that suit them (an A does, an E flat stays dry).

**The boxes** stand still while the notes move, so every note lights up another part of them and a
vibrato moves each overtone up and down its own slope. That is most of what tells an ear "a string"
from "a sawtooth". The violin's box is set against measured violin tones (Fletcher, Blackham and
Geertsen 1965) and also has the many small resonances that make some overtones swell by 10 dB under
a vibrato while others stand still (Fletcher and Sanders 1967). Violin offers three of them: Full,
Smooth (the same balance, overtones at rest) and Bright (less middle, more edge).

Violas, cellos and basses have two each (Low strings, since 0.8.0). Smooth is what they had: the big
resonances alone, scaled from published ones by size, and overtones at rest. Full is as complete as
the violins' Full: thirteen resonances set against recorded players, each family's own, and the many
small ones, so that a vibrato moves the overtones of a viola as it moves a violin's. It is for held
notes heard close by. On the stage every desk has a full box of its own, and so have the short strokes.
Smooth stays the default, so songs and presets of before sound as they did.

**Solo** gives one player the habits of a soloist: a held note blooms by 2 dB, the vibrato lives, the
first bow is saved, the turns are joined. Two players have half of it, three a quarter, four none.
A soloist also has only one bow and one left hand. A held note that overlaps the one before, or follows it
within 60 ms, goes on from it: the same person, a vibrato that goes on, and a new finger under the same bow.
The note before ends with its key and does not ring on for its Release. The bow turns with the new note where
its hair ends, on an accent, or when the same pitch comes again. Notes that begin together (within 80 ms) are a
chord on several strings, and all of them sound. Nothing slides from one note to the next: that is what the
ornaments and slide notes are for.

**Legato** (0.8.0) does the same for a desk, however many sit at it. With it on, a held note that overlaps the one
before or follows it within 60 ms goes on from it, and so do the players behind (Section). The note before ends
within a twentieth of a second, not with its Release.

- They follow the bow of their first player, as an orchestra bows together: where that bow's hair ends, on an
  accent, or when the same pitch comes again, everyone turns with the note.
- Every vibrato goes on: half as deep under the new finger, all of it a fifth of a second later.
- Under the same bow everyone leans a little into the new note. It sets out 2.5 dB under the note before and
  grows with the Attack. Movement says how much: nothing at 0 %, 6 dB at 100 %.
- From chord to chord every note goes on from the nearest one that is free. A note that is held on for a third
  of a second beside the one that went on from it is a part of its own, a held note under a tune, and ends with
  its own Release.
- Every colour of note is a part of its own, as where the words of a chant go by colour: in FL Studio's piano
  roll a tune in one colour keeps to itself over chords in another. Elsewhere every MIDI channel is a part,
  unless MPE is on, where a channel is one note's own and all notes are one part.
- What Solo joins already stays as it is: one to three soloists play the same samples with Legato on or off,
  and only the players behind them go on too.

It acts on held notes without a frill, and not while a choir sings along (the choir would lose its Release with
the strings). Off, as it is in every preset, every key is a new stroke.

**Soft starts** (0.8.0) is how a quiet note begins. Players bow it in slowly, and until now a soft key started as
quickly as a loud one. Held notes that were recorded soft and loud (65 notes of a violin, a bass and sections of
violins, violas and cellos) differ in this more than in anything else: a loud one is within 6 dB of its level
after a twentieth of a second, a soft one after a third of a second to a second, and it grows in a straight line.
With the control all the way up a key at 30 % or softer swells in over a second and a half more than its Attack,
a key at 50 % over half a second more, one at 65 % over a seventh, and a key at 80 % or harder starts as it
always did, sample for sample. Less of the control shortens all of that alike.

- The swell is a straight line, the straighter the more of the note's start it is. (The Bend of the Attack
  shapes the rest.)
- The bow gathers speed, and its weight and its place are those of the note it grows into: recorded quiet notes
  are as bright on their way in as when held. Without that the bow followed the loudness, as it does within a
  note, and the swell began up to 3 dB duller above 2 kHz.
- It is the same time for all four instruments. On the recordings the cellos took a third of a second and the
  bass hardly any, the violas and violins three quarters of a second and more. That is one set of players each,
  within each of them low notes take as long as high ones, and a quiet chord of an orchestra begins together.
- Not for a note that is its own start: a short stroke, a pluck, a marcato, a fortepiano. A note that goes on
  from another one under the same bow (Legato) is at its level already: it leans into the new note a little
  longer and does not swell in again.
- The string machine under the players (Machine) swells with them.

At nothing, as it is in every preset, a soft key starts as quickly as a loud one.

### The section and the stage

Four players through one pair of boxes are four players, and next to recorded sections they were a small
spot between the speakers. Between left and right a recorded section of violins has a correlation of 0.06
(1 is one point in the middle, 0 nothing in common). Four violins of this engine had 0.57 and chords of the
small sections up to 0.76. So there are two more controls, for held notes:

- **Section** puts up to 16 more players behind the ones you shape. They have the same strings, bow and
  vibrato, and no two of them agree: in pitch (8 cents), in the speed, depth and start of the vibrato, in
  how firm the bow is, and in when it sets in, so a section comes in one after the other and stops the same way.
  More players are not louder. Human at nothing has none of them, as they would all be the same player.
- **Stage** takes all of them from close by to their desks. Every instrument has four desks, each with a box
  of its own (48 resonances) and a place of its own. Left and right hear a desk at different moments, as
  two microphones two metres apart do, and floor, ceiling and walls answer each desk from other sides. Violins fill
  the space between the speakers, cellos and basses keep nearer to the middle. The section is always heard
  from there, whatever Stage says. A soloist stands in the middle, and players one to a part without Solo sit down as a
  quartet: the highest note at the first violin's chair on the left, the lowest at the cello's on the right.

At nothing both are gone and the engine plays as it did without them. The short strokes have a section and a
stage of their own, see below.

Held notes were set against recordings as the short strokes were: 131 notes of the VSCO 2 Community Edition
(sections of violins, violas and cellos, one violinist, one bass), only measured, nothing of them in here. A
held note of the violins now has a correlation of about 0.15, and chords on the presets that were voiced again
0.1 to 0.5, where they had 0.4 to 0.8. Overtones are 11 to 14 cents wide and move by 5.1 to 5.6 dB (recorded: 9 to
12 cents, 5 to 5.5 dB). The balance of the tone is within 1 to 3 dB of the recorded sections from 280 Hz to
14 kHz. That it takes six to nine violins, and microphones that hear different things, before listeners hear a
section is also what Ioannou and Kob found (ISMA 2019).

## Ways of playing

| Articulation | What happens |
|---|---|
| Sustain | A bow for as long as the key is down. |
| Staccato | A tenth of a second of bow, which then comes to rest on the string and stops it. The box rings on for a moment: 40 dB down after 0.15 s (violins) to 0.25 s (basses), however long the key is held. |
| Spiccato | Half as much bow, then the string rings by itself for as long as the key is down: 40 dB down after 0.4 s (violins) to 1.1 s (cellos). When the key is let go the finger leaves the string and stops it, in 0.2 to 0.3 s. |
| Marcato | A hard start, 5 to 6 dB over the held note that follows. |
| Pizzicato | A finger lands, pulls and lets go; the box answers with a knock and rings along. 40 dB down after 0.4 s (violins) to 1.3 s (basses). A key that is let go at once does not cut a violin's pluck, which rings for a fifth of a second whatever the key does. On a bass the key says how long the note is. |
| Snap pizzicato | The same, and the string slaps the fingerboard. On violins and violas it rings a little longer, 40 dB down after 0.5 s. |
| Tremolo | 10 to 13 strokes a second, every player at a speed of their own, dips of 4 to 12 dB. |
| Harmonics | The finger only touches the string: a flute of a tone in the air of the bow. |
| Col legno | The wood of the bow strikes the string, and the string sings: 30 dB down after 0.3 s on every instrument. A quick key stops it no sooner than after 0.2 s (basses) to 0.3 s (violins). |

Short notes bow down and up in turn, the players start up to 12 ms apart (plucks 18, the wood 30) and
differ by a decibel, so a fast run on one note is played and not repeated. Velocity is force: louder and brighter.

### The short strokes

A held note is a wave that goes on; a short one is what a string and a wooden box do when somebody
strikes them and leaves them alone. So every stroke but sustain and harmonics (and the start of a
marcato) has parts of its own:

- **A string** (`StrokeString`): one wave long, in two directions of swing that die away at different
  speeds, a little stiff, and losing on every round what a string of its kind loses.
- **A hand** (`ShortStroke`): a finger that lands on the string, pulls it aside and lets go; a bow that
  lands, scratches until its hair has a hold, drives the string and leaves; or the wood of the bow. Each
  writes into the string that is there, so a note played again meets what still rings.
- **A box** (`StrokeBodies`): 48 resonances a side for each instrument, from the air in it upward, each
  ringing for as long as wood does, and a direct share of the bridge. The low instruments knock and ring.
- **A section** (`StrokeStage` and the players): 12 early reflections a side; from four players a note
  on each of them has another one beside them.
- **Even loudness** (`AcousticStrokeTrims.h`, written by `tools/bench/stroke_trims.py`): how loud every
  note comes out of its box is measured and taken off, so no note jumps out.

How long strings and boxes ring, how fast they get going and how their tone is balanced was set
against recordings: 94 of plucked notes from the University of Iowa's Musical Instrument Samples and 150
of short bows from the VSCO 2 Community Edition. They were only measured. Nothing of them is in the
plugin, its presets or this repository. In bands of time and frequency the plucks came to within 4.0 dB of
them (the first version: 7.1) and the bounced bows to within 7.1 dB (11.2). Three things are not as recorded, on
purpose, because they make more of a note and less of a noise:

- Short bows scratch about half as much.
- Plucked strings ring longer, on violins 1.2 times as long, and the highest notes twice as long again;
  a snap 1.7 times (`fingerRings` and `snapRings` in `StrokeBook`).
- The wood of the bow leaves a ringing string, where on a real instrument it leaves little but a tick
  (`stickRings`, `stickStills`).

A string that finds its own way between sticking to the bow and slipping was built as well. It was
further from the recordings (9.0 dB), and it found its even wave only after 75 to 140 ms, which is late
for a stroke of a tenth of a second. The bow therefore writes its wave into the string.

| Frill (its Amount from 0 to 100 %) | |
|---|---|
| Scoop | from 0.3 to 0.9 semitones below, in 50 to 120 ms |
| Slide up | from 2 to 5 semitones below, in 0.12 to 0.3 s |
| Fall | when the key is let go, 2 to 8 semitones down in 0.3 to 0.55 s, whatever Release says |
| Grace below, Grace above | two semitones away, for 65 to 115 ms |
| Trill half step, Trill whole step | 6 to 8 a second, starting on the note itself |
| Swell | from 18 dB down, over 0.8 to 3 s |
| Fortepiano | a hard start, 6 to 15 dB down, and back over 1.2 to 3.4 s |

Every player does it a little in their own way. A short stroke takes no swell, fall or trill, a
pluck no swell, col legno nothing (`frillFor()`). How a note is played is settled when it starts.
A pitch moved from outside (a bend, FL Studio's slide notes) is a finger slide with no new start.

## Controls

Twenty-four parameters, appended after `voiceQuality` (279 in all; the first 255 are where they were).

| | | Default |
|---|---|---|
| ENGINE `stringEngine` | Classic, Acoustic | Classic |
| Players `acPlayers` | 1 to 6 a note | 4 |
| Bow `acBow` | pressure: airy to hard. For a pluck, how hard the fingertip is | 55 % |
| Position `acPosition` | fingerboard to bridge. For a pluck, the finger's place | 50 % |
| Vibrato `acVibrato` | none to wide. Its speed follows Vibrato Rate | 50 % |
| Human `acHuman` | all as one, a section, a crowd | 50 % |
| Size `acSize` | smaller or larger instruments | 0 |
| Mute `acMute` | the mute on the bridge. A pluck rings shorter under it | 0 % |
| Rosin `acRosin` | the hiss of the bow, or of the finger's skin | 50 % |
| Machine `acMachine` | how much of the string machine plays under the players | 0 % |
| Articulation, Frill, Amount `acArticulation` `acFrill` `acFrillAmount` | see above | Sustain, None, 50 % |
| Instrument `acInstrument` | orchestra by key, violins, violas, cellos, basses | by key |
| Quality `acQuality` | Eco, Normal, High: at most 3, 4 or 6 players sound | Normal |
| Movement `acMovement` | how much of the bow's travel is heard | 50 % |
| Texture `acTexture` | the grain of the hiss | 50 % |
| Strings `acStrings` | Even, Gut, Synthetic, Steel | Even |
| Violin `acViolin` | Full, Smooth, Bright | Full |
| Solo `acSolo` | the habits of a soloist, whose notes are joined under one bow | 0 % |
| Length `acLength` | short strokes: how long the stroke and its ring last, 50 % as described above | 50 % |
| Knock `acKnock` | short strokes: how much of the wooden box is heard in the start | 50 % |
| Section `acSection` | held notes: how many more players sit behind these, 0 to 16 | Off |
| Stage `acStage` | held notes: close by, near, on stage, far | 0 % |
| Low strings `acLowStrings` | Smooth, Full: the boxes of violas, cellos and basses (0.8.0, at the end of the list) | Smooth |
| Legato `acLegato` | held notes that follow one another are joined under one bow, however many play (0.8.0, at the end of the list) | Off |
| Soft starts `acSoftStarts` | held notes: how slowly a soft key swells in, as a quiet note is bowed (0.8.0, the last of the list) | 0 % |

The rest of the synth keeps its meaning. The AMP envelope is the note's loudness, and Release its
ring after the key; notes that start themselves (short strokes, marcato, plucks, fortepiano) take
no Attack. Cutoff, the FILTER envelope and everything routed to the cutoff say how bright the bow
may get. Velocity and pressure (Mod Y) press the bow, slide (Mod X) moves it toward the bridge,
Spread seats the players. The mod matrix has two new destinations, Bow Pressure and Bow Position,
and both work note by note. The oscillators, Reso, Drift, the ensemble and the controls under Strings shape the
string machine only, so with Acoustic on they are heard through Machine. The grains, the gate and
the effects take the players as they take the string machine, and the choir or the singers sound
beside them.

Behind the word Acoustic (`Source/Plugin/AcousticView`) these stand in two halves, each under a
picture that opens it: Playing, with the players' bows as they move, and Instrument, with the tone of
the wooden box. The last column under the bows shows what the way of playing has: Section and Stage for held
notes, Length and Knock for short strokes, and all four for a marcato, which starts as the one and goes on as
the other.

## How it got its sound

| What the owner heard | What was done |
|---|---|
| First round: the first two sounds "not great", the rest "already sounding promising", with a wish for more bow movement and texture | The travelling bow, and noise that follows it. |
| Second round: "a bit too tinny and mosquito like", and of two kinds of bow noise "the steady one is better" | A new violin box: next to measured violins the old one had some 5 dB too little middle (around 1 kHz) and 3 to 4 dB too much edge (2.5 to 5 kHz), and its overtones stood still under the vibrato. The hiss is steady; the kind that pulsed with the string is gone. |
| Before and after of the violin: "All sounds are usable" | Those sounds stay exactly as they were and became the starting points of the presets. |
| Three samplers of the presets, short notes and ornaments: "it sounds great", with a wish for short strokes "more life-like", and of the col legno: "too abrupt, not enough tone, too much noise" | The short strokes were built anew, see above, measured against recordings, with more tone than those have. |
| Demo of the new short strokes: the col legno chords and the plucked violins "still too short, more tonality is needed", "maybe just a smidge longer decay" | The strings under the wood ring longer (a chord is 20 dB down after 0.23 s instead of 0.14), and so do snaps. A short key no longer cuts them. |
| The same strokes with longer strings: "let's go with" them, but the violin pizzicato "can be closer to before" | A violin's pluck rings 1.2 times as long as in the demo, no longer 1.7 times. |
| The first reel of 0.6.0: too much pitch bending in the solos, and small ensembles that are "too narrow", not like "a string section playing together" | Section and Stage, and notes that a soloist joins. No solo preset slides, scoops or starts from a grace note any more, their vibrato is calmer, and the small sections have a hall like the large ones. 57 presets were voiced again; pads, blends, short strokes and plucks stayed as they were. |
| Before and after of ten of those presets, with a new reel | Approved for 0.6.0. |

The ornaments, the string cores, Position, Mute, Size and Machine were made by measurement and
have not been judged one by one.

**The sounds that were approved must not change**: Strings Even, Solo 0 %, Section off and Stage 0 %, Low strings
Smooth, Legato off, Soft starts at 0 %, sustained notes, on each of the three violins. `tools/bench/compare.py` proves it against an older build
of the bench.

## Presets

180, in a category of their own (Acoustic Strings), after the 900: see [PRESETS.md](PRESETS.md).

## Tests

Render test sections 21 to 29 (`JousimiesRenderTests <dir> 21 27` runs only those named):

| | |
|---|---|
| 21 | sustained notes: level, tuning, noise under the tone, the switch to and from the string machine, load |
| 22 | the bow's travel, the grain of its noise, the full boxes of all four instruments |
| 23 | the three violins, the two boxes of the lower strings, the four strings, ringing along, the soloist |
| 24 | every control under held notes, and the two mod destinations |
| 25 | the presets: the first 900 value for value, 180 new ones, their spread and level |
| 26 | short bows and plucks |
| 27 | tremolo, harmonics, col legno, ornaments |
| 28 | the short strokes as notes: tone over noise, how soon they speak, Length and Knock |
| 29 | the section behind the players, how wide the stage is, a soloist's joined notes, a desk that plays legato, a soft key that swells in, load |

The FL Studio stand-in host checks that the first 255 parameters are where they were.

Some figures, all measured at 48 kHz on the final code:

- The hiss at Rosin 50 % is 34 dB under the tone on a violin's A4 and 36 dB on a cello's low C, and
  27 to 38 dB under it over all instruments and notes.
- The loudest and the softest note of an instrument are less than 6 dB apart, held or short (a snap
  8 dB). Of the short ones about 1 dB is the difference from one stroke to the next.
- Tuning within 0.4 cents at 44.1 to 192 kHz, plucks within 1.3.
- Every short stroke is within 10 dB of its loudest 12 ms after the key or sooner.
- Eight held notes cost 2.0 to 2.3 times the string machine (7.4 % of one core of a 2.1 GHz
  server), trills hardly more, a tremolo up to half as much again. A chord of eight short notes that is struck again four
  times a second costs about a third more than the same chord held: every player has a string that
  has to be kept ringing. Eco is 5 to 8 % cheaper than Normal, High about 14 % dearer. With more than
  twelve notes sounding, those that have faded by 12 dB make do with two players.
- A row of eight players behind costs less than one of those in front. Eight held notes with a section
  of 8 on the stage cost up to three times the string machine, with 16 up to about four times. Eco has one row
  at most. The loops of the section and its stage work out four numbers at a time (`Source/DSP/Four.h`): left to
  the compiler, they took half as much time again on Windows.
- Section and Stage: violins, violas and cellos stay within 2 dB of their level with 4, 8 or 16 more players,
  basses within 2.5. Where two notes of a soloist meet, the level moves by -7 to +1 dB, and a tenth of a
  second later the first one is 29 dB down.

- Low strings, Full against Smooth, next to recorded players (VSCO 2 Community Edition, held notes close by):
  the overtones of a note are 1.4 to 2.1 dB uneven where they were 0.9 to 1.0 (recorded 1.4 to 2.9), and under
  the vibrato of one player they move by 1.2 to 3.9 dB where they moved by 0.8 to 1.7 (recorded 3.3). The
  listening program of the [notes on the chants](V08_CHANT_NOTES.md) (it has learnt 527 kinds of sound, and must
  not be trusted alone) calls four violas a synthesizer in 7 % of its guesses, with the smooth boxes in 28 %;
  four cellos in 30 % for 68 (recorded cellos 3 %); four basses in 4 % for 29. One viola is a violin to it in
  74 %, as a recorded viola is (70 %), where it was 52 %. No note of the three instruments is further than 2.2 dB
  from the middle one of its range. A chord over all four instruments costs a thirteenth more with the full boxes
  (9.9 % of a core for 9.2); cellos alone cost the same.
- Legato, on three lines of ten notes whose keys end where the next begin, with an Attack of 120 ms: twelve violins
  on the stage have the next note at half its level after 20 ms where it took 53, and the note before is 20 dB down
  after 57 ms where it took 114. Four violins close by: 13 ms for 44, and 30 for 77. Twelve cellos: 7 for 48, and 54
  for 81. (A soloist: 6 and 22 ms.) With an Attack of 400 ms and keys that overlap, sections of violins took 102 to
  121 ms for the next note and the level fell by about 5 dB between two notes; with Legato they take 18 to 31 ms
  and it falls by about 2.5 dB (cellos: 7 ms for 49, and 2 dB for 6.5).
- The listening program was asked about 42 tunes on the 14 section presets that are made for tunes. With Legato it
  takes 30 guesses in a hundred for bowed strings where it took 26, and 17 for a synthesizer or an organ where it
  took 15.5. Neither is more than chance allows, so it does not say that a joined line is nearer to recorded
  strings, or further from them. The two quicker tunes gain (5 to 7 guesses more for bowed strings), the slow one
  does not, and all three are 2 guesses more of a synthesizer or organ. Tried on the same panel and thrown out:
  every player turning a bow of their own (no more strings, 3 more for a synthesizer), a vibrato that begins anew on
  every note (6 fewer for strings than without Legato), and a line without any leaning (1.4 fewer for strings than
  with it).
- Soft starts, next to held notes that were recorded soft and loud (VSCO 2 Community Edition; the time a note
  takes from 30 dB under the level it holds to 6 dB under it): a solo violin 776 ms soft and 23 ms loud, a violin
  section 1080 and 469, violas 718 and 52, cellos 336 and 28, a bass 87 and 75. Here it was 55 to 67 ms for any
  key, with an Attack of 80 ms. With Soft starts all the way up it is 650 to 730 ms for a key at 30 %, 450 to
  500 at 40 %, 210 to 240 at 55 %, 80 at 70 %, and what it was at 80 % and harder. On its way in, 12 dB under
  its level, a quiet note's top (2 to 8 kHz against the whole) is within 2 dB of the held note's, on the
  recordings within 2.5 dB.
- What Soft starts costs a short note: all the way up, a note of 0.4 seconds at a key of 55 % is over before it
  has swelled in and comes out 4 dB quieter (four violins and ten behind them, Attack 300 ms). It is a control
  for slow music.
- What else changes from soft to loud on those recordings: the loud notes are 7 to 16 dB louder and, above 4 kHz,
  brighter by another 3 to 8 dB. The keys of the engine change the tone at least as much, so that was left
  alone. A loud note's vibrato is wider (a solo violin 52 cents from top to bottom against 26, sections a quarter
  to a third more); here a key's velocity does not move it.

To measure anything yourself: [tools/bench](../tools/bench/README.md).

## Before changing it

- **Every kind of chance has a generator of its own** (`rng` the players, `rng2` the bows, `rng3`
  the grain, `rng4` the soloist, `rng5` what differs from stroke to stroke, `rng6` tremolo and
  ornaments, `rng7` what a hand does to a string, and `SectionPlayers` its own for those behind). One more
  draw from an old one changes who plays on every note after it, and with that the sounds that were
  approved. A new kind of chance gets a new generator.
- **One draw, one statement.** Where two numbers are drawn within one expression, every compiler may
  take them in an order of its own, and Windows and the Mac would play different players. All 1,080
  presets come out the same, sample for sample, from g++ and clang (`tools/bench/hash_presets.cpp`).
- **`NoteLevels` knows the boxes and the tone.** It takes out most of what a box does to the loudness
  of single notes. Change a box, and `tools/bench/evenness.py` shows whether it still does.
- **Shape a tone slowly, move its pitch at once.** Brightness worked out from the pitch in steps,
  block after block, is heard as a thin noise under a slide.
- **The slow wander of the players is smoothed three times.** Once leaves a noise beside every
  overtone, 29 dB under it.
- New entries of every list go at the end: presets, projects and automation store the place.

## Left for later

- The full boxes of violas, cellos and basses in the presets. Low strings is Smooth in all of them, as
  they were approved with it.
- Legato in the presets. It is off in all of them, as they were approved without it.
- Soft starts in the presets. It is at nothing in all of them, as they were approved without it.
- A vibrato that widens as a note is played louder, as on the recordings.
- A first player who knows how long the next note is (FL Studio says so) and turns the bow before a long one.
  Now the bow turns with a note only where its hair has nearly ended, and otherwise in the middle of the note.
- A section behind the short strokes that can be set. From four players on they have one more beside each.
- The friction itself (a string that sticks and slips), for squeaks, whistles and scratches. For short
  strokes it has been tried, see above.
