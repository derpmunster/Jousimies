# Jousimies

**Freeware analog strings, pads and choirs.** A Solina / ARP Omni / Elka Synthex
style string machine crossed with a modern granular synth. 100% synthesis, no
samples, no DRM, no activation, no telemetry. It works offline forever.

> *Jousi* is Finnish for "bow", and a *jousimies* is an archer.

Status: **version 1.3.0**. All three engines, the trance gate, the FX suite and Bowshots
work, and two more engines can take the place of the first ones: **Acoustic** (bowed and plucked
players on wooden instruments, for the string machine) and **Voices** (a choir on a stage that also
chants, in Latin and in an Elvish of its own, for the machine's choir). With **Intelligent** on, the
players of Acoustic read the notes: length, velocity and the color of a note choose the stroke
([docs/V10_STRING_NOTES.md](docs/V10_STRING_NOTES.md)). 1,275 factory presets with a
browser, 1,273 Bowshots phrases, and a wide window in three looks: a violin
maker's workshop on a winter night, a dark panel and a light one
([docs/V12_LOOK_NOTES.md](docs/V12_LOOK_NOTES.md)). See
[docs/V07_CHOIR_NOTES.md](docs/V07_CHOIR_NOTES.md) for the choir, [docs/V08_CHANT_NOTES.md](docs/V08_CHANT_NOTES.md) for its chants,
[docs/V06_ACOUSTIC_NOTES.md](docs/V06_ACOUSTIC_NOTES.md) for the Acoustic engine,
[docs/V06_LOOK_NOTES.md](docs/V06_LOOK_NOTES.md) for the window,
[docs/V04_NOTES.md](docs/V04_NOTES.md) for the first singers and everything else
since 0.3.1, and [docs/STAGE2_NOTES.md](docs/STAGE2_NOTES.md) and
[docs/STAGE1_NOTES.md](docs/STAGE1_NOTES.md) for the stages before it. How to play it is in the user's guide,
[docs/Jousimies Users Guide.pdf](docs/Jousimies%20Users%20Guide.pdf).

| Stage | Contents | Status |
|---|---|---|
| 1 | Engine A (VA strings), triple BBD ensemble, per-note voices / MPE, master bus | done |
| 2 | Granular pad send, formant choir, LFOs, mod matrix, XY pad, trance gate, FX suite, Bowshots | done |
| 3 | FL Studio native build (Windows: done, built on GitHub), macOS VST3 / AU / standalone (built on GitHub since 0.4.1), About page, Windows installer and user's guide (0.7.1), Mac installer (0.8.0); still to come: VST3 Note Expression, FL Studio native on macOS | in progress |

## Signal flow

```
Bowshots (optional): held keys (the chord) -> phrase player -> notes for the voices
32 x PerNoteVoice (Engine A: 2 saws + sub, drift random walk, 24 dB ladder, ADSRs,
                   own per-note bend / pressure / timbre / pan)
   |-- string body bus --> BBD Ensemble (Engine B) --+--> Layer A: strings
   |     (or: Acoustic players -> wooden bodies -> stage, instead of it or together with it)
   |                                                 +--> Layer B: granular pad send
   |                                                       (-12 st, 200-500 ms, 4 kHz LP, 0-40 %)
   '-- bright choir bus --> BBD Ensemble --> Formant filter (Engine C: ten vowels, morph,
                                             vowel LFO and envelope, delayed vibrato) + air grains --> Layer C: choir
(or: Voices, one to 22 singers a note -> their places on a stage, in the place of Layer C's choir)
Layers A + B + C --> Trance gate (16 patterns) --> FX suite (7 effects, user order)
                 --> Tape saturation --> Output --> Soft limiter (-0.1 dBFS)

XY pad: X = Ensemble <-> Granular, Y = Strings <-> Choir.
8-slot mod matrix: LFO 1-2, the envelopes, velocity, pressure, slide, mod wheel, key, random.
```

## Source layout

```
Source/DSP/        Host-independent engine. Plain C++20, no JUCE.
  DspUtils.h         helpers: PolyBLEP, smoothers, biquad, PRNG
  Four.h             four numbers at once (SSE, NEON or plain), for the busiest loops
  AnalogDrift.h      per-voice Ornstein-Uhlenbeck random walk
  Envelope.h         analog-style exponential ADSR
  LadderFilter.h     4-pole zero-delay-feedback ladder
  EngineA.h          one VA voice: oscillators, drift, filter, envelopes
  PerNoteVoice.h     a playing note: Engine A + per-note expression
  Ensemble.h         Engine B: triple BBD ensemble
  MasterBus.h        tape saturation + look-ahead soft limiter
  Formant.h          formant choir layer
  Voices.h           the Voices engine: sung voices (vocal-fold pulse, five formants per singer)
  VoicesChoir.h      its choir: four kinds of voices, up to 16 more singers behind a note, a stage, a nose
  Chants.h           what that choir chants: 96 short words, Latin and Elvish, and five held vowels, sound by sound, and
                     when everything in them happens; a sound's sixteen words and which of them a note sings
                     (ChantTrims.h: how loud each word comes out, generated)
  ChantScore.h       four bars for four voices, each with a word of its own, for the piano roll
  ChantDirections.h  what a choir director writes over each of those words: stress, pace, color
  ChantMouth.h       the throat, mouth and nose that sing them (ChantShapes.h: how wide they are, generated)
  ChantSingers.h     who sings them: seven voice types, and the registers of the voice
  ChantRobot.h       the machine that says the same words
  StagePlaces.h      a place on a stage as two microphones hear it, for the choir and for the strings
  Acoustic.h         the Acoustic engine: players with bows and fingers, four strings, wooden bodies
  AcousticSection.h  more players behind the ones you shape, and the stage all of them sit on
  AcousticStrokes.h  its short strokes: a string, a hand and a box for bounced bows and plucks
                     (AcousticStrokeTrims.h: how loud every note comes out, generated)
  Granular.h         granular pad send
  Modulation.h       LFOs, mod envelope, mod matrix
  TranceGate.h       trance gate and its patterns
  FxParams.h         FX suite parameter table and effect order
  FxSuite.h          FX suite DSP, ported from TapparSAW (MIT)
  FxExtras.h         Jousimies' own additions to the suite: distortion level, chorus hiss
                     and gate, EQ bells 3 to 6
  Bowshots.h         Bowshots phrase builder (Flair) and player
  BowshotsLibrary.h  Bowshots phrases: 1,273, generated into BowshotsLibraryData.h
  BowshotsMidi.h     Bowshots to standard MIDI file
  JousimiesEngine.h  voice allocation, signal chain, NoteKey API
Source/Midi/       MidiExpressionRouter: MIDI / MPE -> per-note engine calls
Source/FL/         native FL Studio plugin (FL SDK voices -> engine NoteKeys), hosts the JUCE processor + window
Source/Plugin/     JUCE processor, parameters, presets, and the window:
  JousimiesLookAndFeel.h  the sheet of rules it is drawn by: colors, letters, distances, the drawn name
  Widgets            the controls every page is made of
  PluginEditor       header, About, computer keyboard; SynthPage with InstrumentPanel, AcousticView, ChantView
                     (the words) and EnvelopeEditor; FxPage; BowshotsPage; PresetsPage
Presets/           Factory.jbank: the 1,275 factory presets (XML, real units); docs/PRESETS.md describes them
Resources/Fonts/   Barlow Semi Condensed (SIL OFL 1.1), embedded in the plugin
Resources/Brand/   the icon, drawn by tools/make_brand.py
installer/         the Windows installer (Inno Setup) and, in mac/, the one for the Mac, each with a test that tries it
                   out on GitHub's machines
Tests/             headless render + behavior tests (no JUCE needed)
tools/             make_presets.py (writes the factory bank) with preset_stats.cpp (levels it),
                   make_bowshots.py (the phrase library), make_reel.py + render_reel.cpp (the demo
                   reel), port_fx.py (re-ports the TapparSAW FX), bench/ (measures the engine and
                   takes pictures of the window: tools/bench/README.md)
```

## Download

Finished versions are on [eetusalin.fi/projects/jousimies](https://eetusalin.fi/projects/jousimies/): an installer and a zip
for Windows, the same two for the Mac, the user's guide and the demo reel. Install steps: [docs/INSTALL.txt](docs/INSTALL.txt) and
[docs/INSTALL-MAC.txt](docs/INSTALL-MAC.txt).

Every push is built and tested on GitHub too: the latest run under **Actions > build** has the same packages under
Artifacts.

## Building

Requirements: CMake 3.22+, a C++20 compiler, Git. JUCE 8 is downloaded
automatically, or pass `-DJUCE_DIR=/path/to/JUCE` to use a local copy.

### Windows (Visual Studio 2022)

```bat
cmake -B build -A x64
cmake --build build --config Release
```

Outputs:

- `build\fl\Jousimies\Jousimies_x64.dll`: the native FL Studio plugin. See [docs/INSTALL.txt](docs/INSTALL.txt).

In `build\Jousimies_artefacts\Release\`:

- `Standalone\Jousimies.exe`: portable, no installer needed. The static MSVC runtime is linked, so no redistributable is required.
- `VST3\Jousimies.vst3`: copy it to `C:\Program Files\Common Files\VST3\`.

The installer takes these files from a folder `Jousimies-<version>-Windows` (the step "Package" of
[build.yml](.github/workflows/build.yml) lays it out) and needs [Inno Setup](https://jrsoftware.org/isinfo.php) 6.7 or newer:

```bat
iscc /DVersion=1.3.0 installer\Jousimies.iss
```

### macOS (Xcode), Universal Binary (Apple Silicon + Intel)

```sh
cmake -B build -G Xcode
cmake --build build --config Release
```

Outputs, in `build/Jousimies_artefacts/Release/`:

- `VST3/Jousimies.vst3`: copy it to `~/Library/Audio/Plug-Ins/VST3/`.
- `AU/Jousimies.component`: copy it to `~/Library/Audio/Plug-Ins/Components/`.

To check the architectures: `lipo -info Jousimies.vst3/Contents/MacOS/Jousimies`.

The installer takes these files from a folder `Jousimies-<version>-Mac` (the step "Package" of the job for the Mac in
[build.yml](.github/workflows/build.yml) lays it out) and needs nothing but Apple's command line tools:

```sh
installer/mac/build.sh 1.3.0
```

### Tests (any OS, no JUCE needed)

```sh
cmake -B build-tests -DJOUSIMIES_BUILD_PLUGIN=OFF
cmake --build build-tests --config Release
./build-tests/JousimiesRenderTests ./renders     # writes WAVs + prints PASS/FAIL
```

## Per-note expression

Every note is addressed by its own key, and there is **no global pitch-bend path**
in the engine. A bend sent for one note can only reach that note's voice.

| Source | How it reaches a voice | Status |
|---|---|---|
| MPE controllers, Bitwig, Ableton, Logic, Cubase MPE | member-channel bend (±48 st), pressure, CC74 | Stage 1 |
| Polyphonic aftertouch (incl. FL "Send MOD X as poly AT") | pressure of that note | Stage 1 |
| VST3 Note Expression (Cubase, Studio One, Bitwig) | tuning, volume, pan, brightness, pressure | Stage 3 (needs JUCE wrapper patch) |
| FL Studio slide notes / per-note pitch, pan, volume, release, Mod X/Y, Channel Pitch | FL native plugin: each FL voice is a NoteKey, its FinalLevels are followed while it sounds | Windows: done (`Source/FL`) |

## License

Freeware. See [LICENSE.txt](LICENSE.txt). Free for everyone, including commercial
music production. Do not sell it or repackage it.
