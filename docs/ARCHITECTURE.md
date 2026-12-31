# Architecture

The parts, how sound and data flow, and what the parts promise each other. Read it before you change code you do not know. What each sound engine promises is in [ENGINES](ENGINES.md); steps are in the [playbooks](playbooks/), reasons in [DECISIONS](DECISIONS.md).

## Signal path

`Source/DSP/JousimiesEngine.h` is the whole instrument, header-only C++ without JUCE.

```
keys -> phrase player (Bowshots.h, only when on) -> strikeKey: one note, or the chord of a hit (Hits.h)
  -> 32 x PerNoteVoice (kNumVoices)
       strings: string machine (EngineA.h) -> StringBody -> Ensemble, or players (Acoustic.h), or both ("Machine")
                -> also into the grains (Granular.h)
       choir:   classic (Ensemble -> Formant.h), or singers (Voices.h, VoicesChoir.h), chants (Chant*.h), cries (Cries.h)
  -> trance gate -> hall behind a hit (Tail) -> 7 effects in the user's order -> saturation -> output -> limiter
```

The XY pad blends: X from ensemble to grains, Y from strings to choir. The engine works in control blocks of `kControlBlock` samples and checks its buses along the way: a sample that is no number makes it start clean (`recover`, counted by `getRecoveryCount`).

## Where things are

| Path | What |
| --- | --- |
| `Source/DSP/` | The engine. Which file belongs to which engine: [ENGINES](ENGINES.md). Core: `JousimiesEngine.h`, `PerNoteVoice.h`, `Envelope.h`, `Modulation.h`, `ToneFilter.h` |
| `Source/DSP/FxSuite.h`, `FxExtras.h`, `FxParams.h` | TapparSAW's effects (generated); Jousimies' additions, called through `FxHooks`; the table of their parameters |
| `Source/Plugin/Parameters.cpp` | Every parameter, in the host's order; `ParameterReader` |
| `Source/Plugin/PluginProcessor.cpp`, `PresetManager.cpp` | JUCE processor, state; banks, favorites, Browser data |
| `Source/Plugin/PluginEditor.cpp` and one file for each page | The window. `SynthPage` holds `InstrumentPanel`, `AcousticView`, `ChantView` (the words) and `EnvelopeEditor` (with the tab Hits); `FxPage`; `BowshotsPage`; `PresetsPage` is the Browser |
| `Source/Plugin/JousimiesLookAndFeel.h`, `Widgets.h`, `Sky.h` | All colors and letter sizes; the controls; the northern lights behind the pad |
| `Source/Plugin/KeyboardView.cpp`, `ControllerMap.cpp` | The keyboard under the pages; links from controller knobs to controls (app only) |
| `Source/FL/Jousimies_FL.cpp` | FL Studio's native wrapper. It hosts the JUCE processor and window |
| `Source/Midi/MidiExpressionRouter.h` | MIDI and MPE for VST3, AU and the app |
| `Source/Standalone/StandaloneApp.cpp` | The app: JUCE's, but every MIDI controller is heard as soon as it is plugged in |
| `Tests/RenderTests.cpp`, `Tests/MidiTest.cpp`, `Tests/FLHostTest.cpp` | Engine; processor; the FL plugin in a stand-in host, ending with ten minutes of playing (`JOUSIMIES_SOAK_MINUTES`) |
| `tools/bench/` | Measuring programs, and a way to use and photograph the window ([README](../tools/bench/README.md)) |
| `installer/`, `installer/mac/` | The two installers, each with a test that only runs on GitHub's machines |

Pages by number in code (`PageIndex` in `Source/Plugin/PluginEditor.h`): 0 Synth, 1 FX, 2 Bowshots, 3 Browser. The Browser's tab stands first and a new window opens on it; one opened again shows the page it was closed on.

## From a parameter to the sound

1. `Source/Plugin/Parameters.cpp:createParameterLayout` makes the list. Position is the host's number, the id is what is saved. Values are saved in real units (Hz, seconds, dB).
2. `ParameterReader::read` copies the atomics into `EngineParameters` once per block, and puts back any value that is no number.
3. `JousimiesEngine::setParameters` takes the targets.
4. **`Tests/PresetLoader.h:parametersFromValues` is the same mapping a second time,** without JUCE. Render tests, bench, preset leveling and the reel use it. A parameter that is missing there is silently ignored by all of them.

Places in the list, counted from 0 (375 parameters, read out of the built plugin on 2026-12-31):

| Places | What | Held in place by |
| --- | --- | --- |
| 0 to 308 | everything up to 0.8.0. The later effect knobs (`kNumFxParamsV1` on) are 205 to 225, String Engine is 255 | FL host test: a hash of the names |
| 309 to 341 | Intelligent strings, Auto, Body, Bowed string, frills, the life of singers | by name |
| 342 to 358 | Bowshots Automation | **only counted** |
| 359, 360 | Voices Detail, Filter Type: the last of 1.3.0 | by name |
| 361 to 374 | Chord on a Key, One Shot, Tail, the eleven of Cry. New in 1.4.0 | by name |

## Threads

- **VST3, AU, app:** `processBlock` -> `startBlock` (parameters, transport, requests of the window) -> render, split at every MIDI event.
- **FL Studio:** `Gen_Render` drives the engine directly, in chunks of 256 samples, under its own recursive mutex. FL's own calls (`Voice_Kill`, the mix lock) are made outside that lock, because FL calls back. `Idle_Public` runs on the window's thread and tells FL which parameters moved.
- **Window to audio:** atomics only (`windowKeys`, `tryRequest`, `panicRequested`, `bowDeckRequest`).
- **The engine** has no lock. Call it from the audio thread, or under the lock in FL.
- Wrappers switch denormal numbers off (`ScopedNoDenormals`); a program of your own has to do it itself ([TRAPS](TRAPS.md), T13).

## Notes and keys

Every note has a `NoteKey`. FL's begin at 0x10000000, phrases' at 0x40000000; notes of the Browser (`kTryKey`) and the extra notes of a hit's chord are negative. Pitch, pan, volume, brightness and pressure go to one key: in FL from `FinalLevels` (Mod X is brightness, Mod Y is pressure), elsewhere from MPE. The color of a note is FL's note color, elsewhere its MIDI channel (MPE rests meanwhile). 32 voices; a new note takes the quietest that is ringing out, else the oldest held. FL has 128 slots, and one that FL never frees is taken back.

A preset clicked in the Browser is heard through `tryKeys`: its notes end by themselves, at Stop and at Panic, and never start while the song plays.

## Saved state

- The processor's state is APVTS XML of the type `JousimiesState` with the properties `fxOrder`, `cutoffHome`, `presetName`, `version` and `keyboard`. FL wraps it in a header: magic `JSMI`, 1, size.
- `cutoffHome` is where the preset has Cutoff: [ENGINES](ENGINES.md#cutoff-and-filter-types). A property, never a parameter.
- Text and files become values only through `typedNumber` (`Parameters.cpp`), `setStateInformation` and `PresetManager::loadPresetFromXml`, which leave out what is no number. A new way in needs the same guard.
- User files are in `Documents/Jousimies/`: `Presets/*.preset`, `Packs/*.jbank`, `Favourites.txt`, `Recent.txt`, `Play on click.txt`, `Look.txt`, `Controllers.txt`. Keep the British spelling of `Favourites.txt`: users' stars are in it, by `pack/name`.

## Generated files

Change the source and run the generator. Never edit the result.

| File | Made by |
| --- | --- |
| `Presets/Factory.jbank`, `tools/preset_trims.json` | `tools/make_presets.py` ([presets](playbooks/presets.md)) |
| `Source/DSP/BowshotsLibraryData.h` | `tools/make_bowshots.py`, with `tools/bowshots_parts.py` |
| `Source/DSP/FxSuite.h` | `tools/port_fx.py`; fits TapparSAW's tag `v1.11.0`, not `v1.12.0` or later ([T15](TRAPS.md)) |
| `Source/DSP/ChantTrims.h`, `AcousticStrokeTrims.h` | `tools/bench/chant_trims.py`, `stroke_trims.py`, each twice ([sound](playbooks/sound.md#trims)) |
| `Source/DSP/ChantShapes.h` | `tools/bench/chant_shapes.py` |
| `Tests/PerformanceScores.h`, `PerformancePlayed.h` | `tools/bench/scores/gen.py`, `tools/bench/scores/players/write.py`; the second needs recordings that are not in the repository |
| `Source/Plugin/SkyFolds.h`, `Resources/Art/` | `tools/art/shop.py` (Blender), then `tools/art/pack.py` |
| `Resources/Brand/`, `installer/pictures/` | `tools/make_brand.py` |
| `Reel/` | `tools/make_reel.py`, `tools/make_reel_video.py` |
| `docs/Jousimies Users Guide.pdf` | exported from the owner's private document ([release](playbooks/release.md#the-users-guide)) |

## Shared code

Compared on 2026-12-31 at `f12cd19`, product names aside, with Vaskikas `d136171` and Pelimanni `3a03685`. Compare again before you rely on it: replace the names, then `diff`.

- **The same in all three:** `AnalogDrift`, `Ensemble`, `Envelope`, `Granular`, `Hits`, `LadderFilter`, `MasterBus`, `TranceGate` (all `Source/DSP`), `ControllerMap`, `FxPage.h`, `StandaloneApp`, `Tests/DenormalsOff.h`, `cmake/FetchFLSDK.cmake`, `tools/release.sh`, `load.cpp`, `diff_presets.cpp`, `build_window.py`. In Vaskikas also `AcousticStrokeTrims`.
- **Nearly the same** (up to 15 lines): `FxSuite.h`, `FxParams.h`, `BowshotsMidi.h`, `DspUtils.h`, `StagePlaces.h`, `Four.h`, `FxPage.cpp`, `PresetManager`, `Widgets.h`, `tools/port_fx.py`, the build workflow, the Mac installer's scripts. In Vaskikas also `AcousticStrokes.h`.
- **The same idea, parted further:** `FxExtras.h` (no Smoke here), `MidiExpressionRouter`, `KeyboardView`, `Widgets.cpp`, `PluginProcessor`, the FL wrapper, `Bowshots.h`.
- **Only here:** the players (`Acoustic.h` and what belongs to it), all singers, `draws.py`.
- **Different on purpose:** the engine, `PerNoteVoice`, `ToneFilter`, the parameters, the look.

Which fix is where: [carry-over](playbooks/carry-over.md#who-has-what).
