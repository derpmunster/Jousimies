# Stage 2 notes: what was built, what was verified, what is next

> **Read this first.** Old notes (0.3.0). Superseded since: Bowshots plays from a held key ([D5](DECISIONS.md)), the presets and phrases are others, installers and native builds exist, and `port_fx.py` cannot take today's TapparSAW ([T15](TRAPS.md)). What holds now: [ENGINES.md](ENGINES.md).

Version 0.3.0. Stage 2 adds Engine C (granular pad send and formant choir), the
modulation system, the trance gate, the FX suite and Bowshots. Presets and
Bowshots phrases are deliberately test material only: the real library comes
after the synth has been tested.

The UI now has three pages: **SYNTH**, **FX** and **BOWSHOTS** (tabs at the top).

## Built

### Engine C: granular pad send
- Taps the ensemble output, so the grains carry the BBD movement.
- Grains are 200-500 ms, pitched -12 st by default (Pitch knob), with a 4 kHz lowpass. The send goes from 0 to 40 %.
- Grain size, pitch, density and drift (how far the grain position wanders) controls.
- The XY pad's X axis crossfades Ensemble and Granular.

### Engine C: formant choir
- Each voice feeds a bright choir bus through its own BBD ensemble into a formant filter bank.
- A-E-I-O-U morph between Vowel A and Vowel B, with a vowel LFO.
- Delayed vibrato: silent for 300 ms, then fades in at 4.5 Hz. The depth is 8 cents by default and can be changed.
- "Air" grains (breath noise shaped by the formants), and a tone lowpass.
- The XY pad's Y axis crossfades Strings and Choir when Choir is on.

### Modulation
- 2 LFOs (7 shapes, free or tempo-synced), a mod envelope, and an 8-slot mod matrix.
- Sources: LFO 1, LFO 2, Mod Env, Velocity, Pressure, Slide (Timbre), Mod Wheel, Key Track, Random.
- Destinations: Cutoff, Resonance, Pitch, Pan, Volume, Drift, Vowel Morph, Gran Position, Granular Mix, Ensemble Mix.
- Per-note sources (pressure, slide, velocity, key) act per voice, never globally.

### Trance gate
- 1 to 16 steps, each step's level editable by dragging. Divisions: 1/4, 1/8, 1/16, 1/32, triplets and dotted.
- Length, swing, depth, attack and release controls, so a step can click hard or breathe softly.
- 16 ready-made patterns: Classic 16ths, Trance Drive, Offbeat, Pump (sidechain), Gallop, Dotted 3-3-2, Broken Beat, Stutter, Half Time, Accents, Build Up, Fade Out, Morse, Swell Pulse, Ghost Notes, Open. There is also a Randomise button.
- Follows the host's song position, so the gate stays in time when you jump around in the song.

### FX suite (the same effects as TapparSAW 1.10.1)
The DSP is TapparSAW's own code (MIT), copied with only namespace and parameter-access changes, so it sounds identical. See the notice in `Source/DSP/FxSuite.h` and in LICENSE.txt.

- **Distortion:** 18 curves, with drive, tone and mix, and a live curve display.
- **Phaser:** rate, depth, feedback, pan and mix.
- **Chorus:** 9 types, with rate, depth and mix.
- **Delay:** tempo-synced or free time, ping-pong and other routings, echo filters with cutoff and resonance.
- **Reverb:** size, decay, damping, air and mix.
- **EQ:** low cut, low shelf, 2 bells, high shelf and high cut. It has a live spectrum display with draggable points: the mouse wheel sets a bell's Q, and a double-click resets a point.
- **Compressor:** 3 bands with upward compression. It has style presets (Glue, Punch, Wall, Tight bass, Smooth highs, Air), per-band meters, and Solo for each band.
- **Effect order:** drag the tiles at the top of the FX page sideways to reorder them, and click a tile to turn that effect on or off. A new order fades in over 5 ms, so there is no click. The order is saved with presets and the project.
- An effect that is off, or has its mix at 0, uses no CPU.

### Bowshots (works like TapparSAW's Axechops, at a slower pace)
Bowshots is built on the Axechops player and its Flair builder, reshaped for swells, chord progressions and harmonic sequences.

- **Play / Pause / Stop:** on the BOWSHOTS page and in the Bowshots box on the SYNTH page. Bowshots never plays by itself: only Play starts it, not a key and not the DAW's own Play. Pause silences it and keeps the place (Play goes on from there, with the chord under way sounding at once). Stop ends it and goes back to the start. After loading the plugin it is always stopped.
- **Keys choose the chord:** the lowest held key sets the root.
  - If you also hold a minor or major third, that picks minor or major. A minor phrase over a major chord becomes Mixolydian, and a major phrase over a minor chord becomes Dorian.
  - The held keys themselves stay silent. You can choose the chord before pressing Play (the status line shows it).
  - Letting go does not stop the phrase: it stays on the last chord until a new one or Stop. With no key ever held it plays in A, or in the fixed Key.
- **Per-note pitch:** a per-note bend on the lowest key moves the whole phrase. Bends on higher keys are ignored. Hold keeps the chord (and the leading key) after you let go.
- **Song sync:** while Bowshots is playing it follows the host's song position. Starting the song part-way through a phrase joins the chord already under way.
- **Key and feel:** Key (Held key or C to B), Scale, Speed, Octave, Swing, Loose (human timing), plus Bowshots' own additions:
  - **Swell:** each note fades in over up to 70 % of its length.
  - **Length:** scales how long the notes ring.
- **Flair:** Fills, Variations, Re-bows and Breaths change each pass a little, the same way every time. Each has Every, Length, Where and Amount, and NEW SEED rolls a new set.
- **MIDI out:** SAVE AS MIDI writes a .mid file. With Flair on it writes 4 passes. DRAG MIDI lets you drag the phrase straight into your DAW.
- **Phrase list:** filter by mood (Beautiful, Dark, Transcendent, Groovy, Melancholic) and role (Swell, Progression, Sequence, Line). Only 4 test phrases for now:
  - Melancholy: i VI III VII
  - Rising Harmonics
  - Dark Pulse
  - Lament, a single line
- **One difference from Axechops:** Bowshots settings are normal parameters. They are automatable, and they are saved in presets and projects.

## Test presets

The full list, including the 12 presets added in 0.3.1, is in `docs/PRESETS.md`.

| Preset | What to try |
|---|---|
| Solina Strings 77 | The plain string machine: Engine A and the ensemble. |
| Vapor Strings | Wide detune, heavy tape, slow drift, light reverb. |
| Analog Choir Pad | Choir A to O. Drag the XY pad down to go from choir to strings. |
| Glass Pad | +12 st granular shimmer. LFOs move the grain position and the filter. Delay and reverb are on. |
| Dark Choir | Low U to O choir with granular underneath. The mod wheel opens the vowel. |
| TEST Trance Gate Strings | A 1/16 gate with swing and a filtered ping-pong delay. Press Play in the DAW and try the Pattern menu. |
| TEST Bowshots Melancholy | Press Play in the Bowshots box, then hold one key and the i VI III VII swells follow it (Hold and Flair are on). Add a major third to hear it turn major. |
| TEST Bowshots Dark Pulse | A swung Phrygian push that locks to the song. Press Bowshots Play and Play in the DAW, then hold a key. |
| TEST Mod Matrix Motion | Synced LFOs on cutoff, vowel and grain position, plus a mod-envelope pitch swoop. Pressure and slide act per note. |
| TEST FX Chain | All effects in a custom order: Dist, Chorus, Phaser, EQ, Comp, Delay, Reverb. Open the FX page to see it. |

## Verified (Linux build box)

- `JousimiesRenderTests`: all 15 test groups pass. See `docs/stage2_test_output.txt`.
  - Granular: 440 Hz in, 220.04 Hz out (-12 st).
  - Formant: vowel A has about 8 times more energy above 1.2 kHz than vowel U.
  - Choir vibrato: 0 cents for the first 280 ms, then 16.0 cents peak to peak.
  - Trance gate: open steps are 57 dB louder than closed steps.
  - Bowshots: 14 checks pass, covering chords, the silent held key, the leader-key bend, major and minor, Hold, song sync, Play and Stop, the MIDI file, and Flair repeatability.
  - FX suite: all 7 effects are active, finite and under the limiter ceiling. Delay and reverb leave tails, and 5 reorders while playing cause no clicks.
  - Mod matrix: LFO to pitch sweeps exactly 240 cents.
  - CPU with **everything on** (16 voices, choir, granular, gate and all 7 effects): **about 5.5 % of one core** (container CPU, 48 kHz).
  - Stage 1 tests still pass. ±48 st per-note bend is within 0.03 cents.
- `pluginval` at strictness 7 passes on the VST3, with the default seed and with seed 12345.
  - This run found that some on/off switches were not restored on project reload. The fix pushes every stored value after a state load.
- Windows and macOS have still **not** been built. That needs a Windows or Mac machine, or CI.

## Known limits (for Stage 3)

- **FL Studio per-note slides** need the FL native plugin build. In the VST3, FL only sends velocity, plus "Send MOD X as poly aftertouch". This applies to Bowshots' leader-key bend too.
- **VST3 Note Expression** needs a patch to JUCE's VST3 wrapper.
- **DRAG MIDI** uses the operating system's file drag. It is tested on Linux only so far.
- **About page, installers, and LICENSE in the installers** are Stage 3.

## Tools

- `tools/make_presets.py <out dir>` writes the factory presets in `Presets/`.
- `tools/port_fx.py` regenerates `Source/DSP/FxSuite.h` from a TapparSAW checkout. Use it if TapparSAW's effects are improved later.
