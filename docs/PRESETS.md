# Jousimies presets (0.6.0)

1,080 factory presets, all made with the synth alone (no samples): 900 for the string machine,
the choir and the singers, and 180 for the Acoustic engine. They are one bank,
`Presets/Factory.jbank`, compiled into the plug-in and written by `tools/make_presets.py`.
Change a sound there, never in the bank.

## How they are filed

| | |
|---|---|
| Genre (216 each) | Trance, House, Ambient, Cinematic, Pop |
| Category (per genre) | Strings 40, Pads 36, Choirs 28, Brass 12, Leads 14, Keys & Plucks 18, Basses 10, Textures 12, Rhythmic 10, Acoustic Strings 36 |
| Character | Classic 360, Morphing 360, Unique 180, Experimental 180 |

- **Classic**: the sound itself, with the mod wheel, velocity and pressure doing what you expect.
- **Morphing**: a classic sound that moves by itself: a slow LFO on the XY pad (strings to choir,
  ensemble to grains), on the filter or the vowel, or a mod envelope that keeps changing the
  sound for seconds while you hold it.
- **Unique**: one unusual thing: a choir inside a string sound, bent envelopes, grains a fifth
  away, bowing at the bridge, another chorus instead of the ensemble, a band-passed echo.
- **Experimental**: two rough things at once: random filter steps, pitch that will not hold
  still, sparse low grains, the wilder distortions, a gate of 5, 7 or 11 steps, a 20-second space.

Every description is one or two short phrases: what the sound is, then what sets it apart (or
how dark or bright and how fast it is).

## How the 900 are made

A preset comes from a recipe: one of 45 kinds of sound (a string machine, a bowed section, low
strings, a swell, a glass pad, a monk choir, a talking choir, a brass stab, a bowed solo lead, a
pizzicato, a growl bass, a grain cloud, a trance gate, a Bowshots phrase and so on). Presets of
one kind are spread evenly from dark to bright. The genre then bends the recipe: Trance is
brighter with long reverbs and dotted echoes, House is shorter and drier, Ambient is slow with
long spaces, Cinematic is darker and wider, Pop sits in between. Dance genres sync their LFOs to
the song. The same seed always gives the same preset, so the bank can be rebuilt exactly.

Strings, pads and choirs leave room for a bass and a kick: a low cut, and for most strings a
shelf down around 200 Hz. Low strings, basses and drones keep their weight.

## Acoustic Strings (0.6.0)

180 presets of bowed and plucked players (the engine: [V06_ACOUSTIC_NOTES.md](V06_ACOUSTIC_NOTES.md)).
They follow the 900, which stay value for value what they were.

| Kind | | |
|---|---|---|
| Sections | 40 | violins, violas, cellos, basses, the orchestra, a quartet |
| Pads | 30 | slow bows, muted, at the fingerboard or the bridge, some into the grains |
| Hybrids | 22 | over the string machine, beside singers, through distortion or grains |
| Solo | 16 | one violin, viola, cello or bass at the front of the stage |
| Short bows | 26 | staccato, spiccato, marcato |
| Pizzicato | 22 | sections, one finger, a snap, a bass |
| Frills | 24 | tremolo, harmonics, col legno, trills, falls, slides, grace notes, swells |

These are not drawn from seeds. Each is a row in the script (`SECTIONS`, `PADS`, `HYBRIDS`, `SOLOS`,
`STROKES`, `PLUCKS`, `FRILLS`): name, genre, character, where it starts, its description, the engine's
controls that were moved, and the rest of the patch. It starts from one of the eight sounds the
owner had heard and found usable (`STARTS`). The first eight presets carry their names: Solo Violin, Smooth
Solo Violin, Bright Solo Violin, Plain Solo Violin, Violin Section, Orchestra Pad, Low Cellos, Deep Basses.
`--list FILE` writes down where each of the 180 starts and what was moved from there.

- 38 sections have 4 to 16 more players behind the ones you shape (Section, mostly 8 or 10) and sit on a stage
  (Stage), so even four players sound like a string section in a hall. In Loft Quartet every player has a
  part and a chair of their own.
- The 16 solos stand on the stage too. Notes that follow one another are joined under one bow, and none
  of these presets slides, scoops or begins with a grace note.
- The 58 that play short strokes (short bows, pizzicato, tremolo and col legno) have a Length and a Knock
  of their own: how long the string rings, how much of the wooden box is heard.
- The mod wheel presses the bow, or moves it to the bridge where the bow is hard already.
- 18 of them play a Bowshots phrase from one held key.
- A preset of violins alone wants the upper half of the keyboard, one of basses alone the lowest
  octaves. The levelling plays them there.

## Levels

`tools/preset_stats.cpp` plays a C minor chord through every preset and measures it;
`python3 tools/make_presets.py Presets --level /tmp/preset_stats` trims each preset's Output so
that the loudest 0.2 s sits at -20 dB, and keeps the trims in `tools/preset_trims.json`. Add
`--only "Acoustic Strings"` to level one category and leave the rest alone.

Output ends at +6 dB, which is not enough for a pluck that is over in a moment. Short bows, plucks and
col legno therefore go through one gentle compressor, and its Output takes the trim (`struck()`).

## Tests

Render test 16 checks on every build that every preset has a name of its own, that the first 900 are
180 per genre with a third Classic, a third Morphing, a sixth Unique and a sixth Experimental, that
each plays a chord clean and in level, and plays every 30th through a four-chord phrase (the WAVs
are in the `test-renders` artifact). Test 25 checks that those 900 are the old ones, value for
value, and that the 180 of Acoustic Strings are spread evenly, sound, keep clear of clipping and sit
at -20 dB within 1 dB.

## Your own presets and packs

- A preset is a small XML file (`.preset`) with real values: seconds, Hz, dB. Anything missing
  uses its default, so old presets keep working as Jousimies grows.
- Your presets: `Documents/Jousimies/Presets`. Each has a name, category, genre, character and
  description of your choosing.
- A pack (`.jbank`) is a `<JousimiesBank name="...">` with presets inside. Packs in
  `Documents/Jousimies/Packs` show up on the PRESETS page under the pack's name. The page can add
  a pack and write all your presets as one.

## 0.5.0: the Choirs are sung

Every preset of the Choirs category uses the Voices engine (`choirEngine` 1). A choir recipe is
made as before and then handed to the singers in `to_voices()`, which draws from a random stream
of its own, so the other 760 presets come out value for value as they were. Kinds per 140: full
choirs, soft "ooh" choirs, treble choirs, men's voices, whispers, talking choirs, syllables
(a consonant on every note), 16 sung stabs (`choir_stab`: Doh, Dah, Bah, Hey, Ha, Yeah, Hoo, Wow,
Tah, Nah, Boh, Gah, each at least once) and 16 ensembles (`choir_ensemble`: the string engine
under the voices, the XY pad in the middle). A stab's mod envelope has a long release, so its
pitch fall and vowel do not swing back while the note dies. The classic choir stays in the
presets of other categories that use it (vox pads, vox leads, vox keys).
