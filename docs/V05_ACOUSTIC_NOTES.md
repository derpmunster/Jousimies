# The Acoustic engine (0.5.0)

A second engine for the strings: bowed and plucked players on wooden instruments. It takes the
place of the string machine when a preset asks for it (`stringEngine` 1, ENGINE: ON on the
ACOUSTIC tab), the way the Voices engine takes the place of the classic choir. The string machine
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
```

All of it is in `Source/DSP/Acoustic.h`. It is a model of the signal, not of the friction between
bow and string: cheaper, easier to control, and in a section the difference is small. By key the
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

**Solo** gives one player the habits of a soloist: a held note blooms by 2 dB, the vibrato lives, the
first bow is saved, the turns are joined. Two players have half of it, three a quarter, four none.

## Ways of playing

| Articulation | What happens |
|---|---|
| Sustain | A bow for as long as the key is down. |
| Staccato | 105 to 130 ms of bow, and the bow stops the string. However long the key is held. |
| Spiccato | 75 to 90 ms, then the bow leaves the string and it rings for 0.15 to 0.3 s. |
| Marcato | A hard start, about 4 dB over the held note that follows. |
| Pizzicato | A real string line, one wave long, that loses its overtones as it goes round; the box answers with a thump. 40 dB down after 0.3 s (violins) to 1.4 s (basses). |
| Snap pizzicato | The same, and the string slaps the fingerboard. |
| Tremolo | 10 to 13 strokes a second, every player at a speed of their own, dips of 6 to 9 dB. |
| Harmonics | The finger only touches the string: a flute of a tone in the air of the bow. |
| Col legno | The wood of the bow: a tick, with a short ring of the string 15 to 18 dB under it. |

Short notes bow down and up in turn, start up to 10 ms apart and differ by a decibel, so a fast run
on one note is played and not repeated. Velocity is force: louder and brighter.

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

Twenty parameters, appended after `voiceQuality` (275 in all; the first 255 are where they were).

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
| Solo `acSolo` | the habits of a soloist | 0 % |

The rest of the synth keeps its meaning. The AMP envelope is the note's loudness, and Release its
ring after the key; notes that start themselves (short strokes, marcato, plucks, fortepiano) take
no Attack. Cutoff, the FILTER envelope and everything routed to the cutoff say how bright the bow
may get. Velocity and pressure (Mod Y) press the bow, slide (Mod X) moves it toward the bridge,
Spread seats the players. The mod matrix has two new destinations, Bow Pressure and Bow Position,
and both work note by note. The oscillators, Reso, Drift, the ensemble and the STRINGS tab shape the
string machine only, so with Acoustic on they are heard through Machine. The grains, the gate and
the effects take the players as they take the string machine, and the choir or the singers sound
beside them.

The ACOUSTIC tab (`Source/Plugin/AcousticView`) has these on two pages, PLAYING and INSTRUMENT,
under a picture of the instrument's box and of the players' bows as they move.

## How it got its sound

| What the owner heard | What was done |
|---|---|
| First round: the first two sounds "not great", the rest "already sounding promising", with a wish for more bow movement and texture | The travelling bow, and noise that follows it. |
| Second round: "a bit too tinny and mosquito like", and of two kinds of bow noise "the steady one is better" | A new violin box: next to measured violins the old one had some 5 dB too little middle (around 1 kHz) and 3 to 4 dB too much edge (2.5 to 5 kHz), and its overtones stood still under the vibrato. The hiss is steady; the kind that pulsed with the string is gone. |
| Before and after of the violin: "All sounds are usable" | Those sounds stay exactly as they were and became the starting points of the presets. |

The short notes, the ornaments, the string cores, Solo, Position, Mute, Size, Machine and the 180
presets were made after that, by measurement. The owner has them in three samplers and has not
judged them yet (22 December 2026).

**The sounds that were approved must not change**: Strings Even, Solo 0 %, sustained notes, on each
of the three violins. `tools/bench/compare.py` proves it against an older build of the bench.

## Presets

180, in a category of their own (Acoustic Strings), after the 900: see [PRESETS.md](PRESETS.md).

## Tests

Render test sections 21 to 27 (`JousimiesRenderTests <dir> 21 27` runs only those named):

| | |
|---|---|
| 21 | sustained notes: level, tuning, noise under the tone, the switch to and from the string machine, load |
| 22 | the bow's travel, the grain of its noise, the violin's box |
| 23 | the three violins, the four strings, ringing along, the soloist |
| 24 | every control under held notes, and the two mod destinations |
| 25 | the presets: the first 900 value for value, 180 new ones, their spread and level |
| 26 | short bows and plucks |
| 27 | tremolo, harmonics, col legno, ornaments |

The FL Studio stand-in host checks that the first 255 parameters are where they were.

Some figures, all measured at 48 kHz on the final code:

- The hiss at Rosin 50 % is 34 dB under the tone on a violin's A4 and 36 dB on a cello's low C, and
  27 to 38 dB under it over all instruments and notes.
- The loudest and the softest note of an instrument are less than 6 dB apart, held or short. (Col
  legno 8 dB: a tick lands as it lands.)
- Tuning within 0.4 cents at 44.1 to 192 kHz, plucks included.
- Eight held notes cost 2.0 to 2.3 times the string machine (7.4 % of one core of a 2.1 GHz
  server), short notes, tremolo and trills the same. Eco is 5 to 8 % cheaper than Normal, High
  about 14 % dearer. With more than twelve notes sounding, those that have faded by 12 dB make do
  with two players.

To measure anything yourself: [tools/bench](../tools/bench/README.md).

## Before changing it

- **Every kind of chance has a generator of its own** (`rng` the players, `rng2` the bows, `rng3`
  the grain, `rng4` the soloist, `rng5` the short strokes, `rng6` tremolo and ornaments). One more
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

- Boxes for violas, cellos and basses as full as the violin's. Theirs have the big resonances but
  not the small ones, and their figures are scaled from published ones by size.
- Slurred notes: one bow over several fingers. Today every key is a new stroke; a slide is not.
- The friction itself (a string that sticks and slips), for squeaks, whistles and scratches.
