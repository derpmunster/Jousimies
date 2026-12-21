# Jousimies presets (0.5.0)

900 factory presets, all made with the synth alone (no samples). They are one bank,
`Presets/Factory.jbank`, compiled into the plug-in and written by `tools/make_presets.py`.
Change a sound there, never in the bank.

## How they are filed

| | |
|---|---|
| Genre (180 each) | Trance, House, Ambient, Cinematic, Pop |
| Category (per genre) | Strings 40, Pads 36, Choirs 28, Brass 12, Leads 14, Keys & Plucks 18, Basses 10, Textures 12, Rhythmic 10 |
| Character | Classic 300, Morphing 300, Unique 150, Experimental 150 |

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

## How they are made

A preset comes from a recipe: one of 45 kinds of sound (a string machine, a bowed section, low
strings, a swell, a glass pad, a monk choir, a talking choir, a brass stab, a bowed solo lead, a
pizzicato, a growl bass, a grain cloud, a trance gate, a Bowshots phrase and so on). Presets of
one kind are spread evenly from dark to bright. The genre then bends the recipe: Trance is
brighter with long reverbs and dotted echoes, House is shorter and drier, Ambient is slow with
long spaces, Cinematic is darker and wider, Pop sits in between. Dance genres sync their LFOs to
the song. The same seed always gives the same preset, so the bank can be rebuilt exactly.

Strings, pads and choirs leave room for a bass and a kick: a low cut, and for most strings a
shelf down around 200 Hz. Low strings, basses and drones keep their weight.

## Levels

`tools/preset_stats.cpp` plays a C minor chord through every preset and measures it;
`python3 tools/make_presets.py Presets --level /tmp/preset_stats` trims each preset's Output so
that the loudest 0.2 s sits at -20 dB, and keeps the trims in `tools/preset_trims.json`.

## Tests

Render test 16 checks on every build that the bank has 900 presets with names of their own, 180
per genre and the split of characters above, that every preset plays a chord clean and in level,
and plays every 30th through a four-chord phrase (the WAVs are in the `test-renders` artifact).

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
