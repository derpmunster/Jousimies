# Jousimies

Freeware analog strings / pads / choir synth: native FL Studio plugin, VST3 and Windows standalone (macOS VST3/AU later). JUCE 8.0.10, CMake, C++20. 100% synthesis, no samples. No DRM, activation, network access or telemetry, ever.

## Where things are
- `Source/DSP/` the engine, plain C++20 with no JUCE, so any wrapper can use it. Every note is addressed by its own `NoteKey`; there is no global pitch-bend path (a hard requirement).
- `Source/Plugin/` the JUCE processor, parameters, presets and the four-page window (Synth / FX / Bowshots / Presets). `JousimiesLookAndFeel.h` is the sheet of rules it is drawn by, `Widgets` the controls every page is made of, then one file per page (`SynthPage` with `InstrumentPanel`, `AcousticView`, `EnvelopeEditor`). Every place is given in units of the 1840 x 880 design.
- `Source/FL/Jousimies_FL.cpp` the native FL Studio wrapper (Image-Line FL SDK): FL voices -> engine NoteKeys, FL's FinalLevels -> per-note bend, pan, volume, Mod X (brightness), Mod Y (pressure). It hosts the JUCE processor and window.
- `Source/DSP/Voices.h` the Voices engine (sung voices; `choirEngine` 1 puts it in place of the classic choir of `Formant.h`). All presets of the Choirs category use it. To measure it with a factory preset, clear the mod matrix and set Drift to zero first.
- `Source/DSP/VoicesChoir.h` the choir of that engine (`voiceModel` 1, or any of Section, Stage and Nose above nothing): four kinds of voices, up to 16 more singers a note, places on a stage (`StagePlaces.h`, shared with the strings), a nose, solo lines on one breath. Notes: `docs/V07_CHOIR_NOTES.md`. Songs of 0.6.0 get the singers of `Voices.h`, which must play them sample for sample as before (`tools/bench/hash_presets.cpp` on the old bank). The throats are fitted to recorded singers: change them by measurement only.
- `Source/DSP/Acoustic.h` the Acoustic engine (bowed and plucked players on wooden instruments; `stringEngine` 1 puts it in place of the string machine of `EngineA.h`); its controls are `Source/Plugin/AcousticView`, its notes `docs/V06_ACOUSTIC_NOTES.md`. The sounds the owner has approved must keep rendering as they were: Strings Even, Solo 0, Section and Stage at nothing, and each of the three violins (`tools/bench/compare.py` proves it). A new kind of chance gets a random generator of its own.
- `Source/DSP/AcousticSection.h` up to 16 more players behind the ones of a held note (Section), the desks and the room they all sit in (Stage), and the chairs of a quartet. At nothing neither leaves a trace.
- `Source/DSP/AcousticStrokes.h` the string, the hand and the box of the short strokes (staccato to col legno, tremolo; their Length and Knock). `Source/DSP/AcousticStrokeTrims.h` keeps their notes equally loud: never edit it by hand, run `tools/bench/stroke_trims.py` twice after a change to a stroke or a box (the bench built anew in between), then level the presets.
- `Source/DSP/FxSuite.h`, `Bowshots*.h` contain code from TapparSAW (MIT, notice in LICENSE.txt). `tools/port_fx.py` regenerates FxSuite.h from a TapparSAW checkout, so never edit FxSuite.h by hand: Jousimies' own additions to the effects go in `Source/DSP/FxExtras.h` (called through `FxHooks`).
- `Tests/RenderTests.cpp` headless DSP tests (`JousimiesRenderTests <dir> 21 23` runs only those sections); `Tests/FLHostTest.cpp` a stand-in FL host that loads the FL plugin (runs on Windows CI and on Linux). It ends with a ten-minute soak test (`JOUSIMIES_SOAK_MINUTES=1` shortens it while developing).
- `tools/make_presets.py Presets` writes the factory bank `Presets/Factory.jbank` (1,120 presets: 900 from recipes, then the 180 of Acoustic Strings and 40 choirs, a row of code each); edit the script, never the bank. The 943 presets of 0.6.0 that do not sing with the choir must stay value for value (test 25). After a voicing change, level it: build `tools/preset_stats.cpp` (see its header) and run `python3 tools/make_presets.py Presets --level /tmp/preset_stats`, which rewrites `tools/preset_trims.json`.
- `tools/make_bowshots.py` writes `Source/DSP/BowshotsLibraryData.h` (1,200 phrases). Phrases are stored by number: only append.
- `Tests/TestPresets.jbank` holds the 0.3 presets the tests measure on. Leave it alone, so voicing never moves a test.
- `tools/bench/` measures the engine without a host (levels, noise, load, likeness of presets, proof that a change keeps the sounds) and takes pictures of the window; its README lists the traps.
- `tools/make_reel.py` + `tools/render_reel.cpp` make the demo reel. The owner approves a reel before it is used anywhere.
- `docs/` stage notes, INSTALL.txt (ships in the Windows zip) and INSTALL-MAC.txt (ships in the Mac zip as INSTALL.txt).

## Rules that must hold
- Parameters: only ever ADD new parameters at the END of `createParameterLayout()`. FL Studio stores automation and controller links by parameter position. The same goes for choice lists (vowels, mod sources and destinations) and the `FxParam` enum: new entries at the end only.
- Bowshots: ON = a held key plays the phrase (Hold keeps it), OFF = keys play the synth. Play / Pause / Stop live only on the BOWSHOTS page and try a phrase out without a key.
- The FL SDK headers are Image-Line's: fetched by `cmake/FetchFLSDK.cmake` into `third_party/flsdk/`, never committed.
- Only MIT / BSD / JUCE-licence-compatible code (fonts: SIL OFL). Keep LICENSE.txt's third-party list current.
- Look (approved by the owner, `docs/V06_LOOK_NOTES.md`): a printed front panel. Jukurit-inspired colours: flat navy #003471, white print, gold #FFD400 only for what is on, chosen or sounding now, red #ED1D24 only for what calls for care. One typeface (Barlow Semi Condensed, Resources/Fonts, embedded unchanged) in four sizes, sentence case, whole words, nothing smaller than `Size::small`. No frames, rounded boxes, gradients, glow, shadows, spaced capitals, ornament or icons for their own sake. The name and the Sagittarius sign are drawn as paths. Never use a team logo or artwork. No colour or letter size outside `JousimiesLookAndFeel.h`. Look at every page with `tools/bench/window.cpp` after a change.
- The repository is public: no secrets or personal details. Commit as `derpmunster <44649858+derpmunster@users.noreply.github.com>`.
- Every push builds and tests Windows and macOS on GitHub Actions (`.github/workflows/build.yml`): artifacts `Jousimies-<version>-Windows` (FL Studio plugin, VST3, standalone) and `Jousimies-<version>-Mac` (VST3, AU, standalone; no FL Studio plugin yet). Every build the owner gets must have Windows, Mac and the standalone app.
- A new demo reel only when a change makes one worthwhile for the website, not with every build.
- Every release carries the demo reel and its timings beside the Windows and Mac zips: the approved reel lives in `Reel/` (MP3 + timings, nothing unapproved goes there) and `tools/release.sh` puts all four on the release about a minute after it was published, from the finished build of that commit (where there is none, the tag's own Windows and Mac jobs build them and do it). So publish only from a commit whose build is green, or that differs from such a commit by no more than the reel, the notes and `tools/` (then its packages are used).

## Quick checks (Linux)
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR=/path/to/JUCE
cmake --build build
./build/JousimiesRenderTests /tmp/renders
DISPLAY=:97 ./build/JousimiesFLHostTest build/fl/Jousimies/Jousimies_x64.so    # needs Xvfb
```
