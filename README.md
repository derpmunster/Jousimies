# Jousimies

**Freeware analog strings, pads and choirs.** A Solina / ARP Omni / Elka Synthex
style string machine crossed with a modern granular synth. 100% synthesis, no
samples, no DRM, no activation, no telemetry. It works offline forever.

> *Jousi* is Finnish for "bow", and a *jousimies* is an archer.

Status: **version 1.4.0**. All three engines, the trance gate, the FX suite and Bowshots
work, and two more engines can take the place of the first ones: **Acoustic** (bowed and plucked
players on wooden instruments, for the string machine) and **Voices** (a choir on a stage that also
chants, in Latin and in an Elvish of its own, for the machine's choir). With **Intelligent** on, the
players of Acoustic read the notes: length, velocity and the color of a note choose the stroke
([docs/V10_STRING_NOTES.md](docs/V10_STRING_NOTES.md)). **Cinematic hits** put a chord of a whole
section, or voices that cry out, on one key. 1,339 factory presets with a
browser, 1,273 Bowshots phrases, and a wide window in three looks: a violin
maker's workshop on a winter night, a dark panel and a light one
([docs/V12_LOOK_NOTES.md](docs/V12_LOOK_NOTES.md)). The notes behind the sound are listed in
[docs/HISTORY.md](docs/HISTORY.md). How to play it is in the user's guide,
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

## Source

`Source/DSP` is the engine, plain C++20 without JUCE. `Source/Plugin` is the JUCE processor and its window, `Source/FL` the native FL
Studio plugin, `Source/Midi` MIDI and MPE for the other formats. `Presets` has the factory bank, `Tests` the tests, `tools` what makes
presets, phrases, pictures and the demo reel, `installer` both installers. [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) says where
everything is, and [CLAUDE.md](CLAUDE.md) is the way in for whoever changes it.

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
iscc /DVersion=1.4.0 installer\Jousimies.iss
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
installer/mac/build.sh 1.4.0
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
