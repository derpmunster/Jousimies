# Jousimies

Freeware strings, pads and choirs: a string machine with grains and a choir, bowed and plucked players who read their notes, singers and chants, cinematic hits. Native FL Studio plugin (Windows), VST3, Audio Unit (Mac) and standalone app. JUCE 8.0.10, C++20, CMake. Every sound is synthesized: no samples, no activation, no network access, no telemetry.

The owner is GitHub `derpmunster`. **Work goes on in `claude/project-thread-18kv97`, not in `main`.** `main` follows releases and can be far behind. Before you begin: `git fetch`, then [STATUS](docs/STATUS.md).

## Read this for that task

| Task | Read |
| --- | --- |
| Find your way: parts, signal path, threads, generated files | [ARCHITECTURE](docs/ARCHITECTURE.md) |
| How something sounds; a stroke, word, voice or engine; matrix, gate, limiter | [sound](docs/playbooks/sound.md), then its section in [ENGINES](docs/ENGINES.md) |
| Cutoff, its home, the filters | [ENGINES](docs/ENGINES.md#cutoff-and-filter-types) |
| Add or change a parameter or its default | [parameters](docs/playbooks/parameters.md) |
| An effect knob, an effect type, a whole effect, a newer version of one | [effects](docs/playbooks/effects.md) |
| Add an entry to a menu | [choice-lists](docs/playbooks/choice-lists.md) |
| Add a preset or a Bowshots phrase | [presets](docs/playbooks/presets.md) |
| Change, rename or move a released preset | [released-presets](docs/playbooks/released-presets.md) |
| Notes, pitch, MIDI, program changes, window keyboard, the app | [input](docs/playbooks/input.md) |
| Projects, preset files, packs, favorites, user files | [saved-state](docs/playbooks/saved-state.md) |
| The window: controls, looks, colors, texts | [window](docs/playbooks/window.md) |
| Prove that sounds are unchanged; load; listen to one sound | [measure](docs/playbooks/measure.md) |
| CMake, compiler flags, JUCE, a new test, CI, installers, icon | [build](docs/playbooks/build.md) |
| Release; bring `main` up to date; guide or reel | [release](docs/playbooks/release.md) |
| Carry a fix to or from a relative | [carry-over](docs/playbooks/carry-over.md) |
| Something is wrong or behaves oddly | [TRAPS](docs/TRAPS.md), by symptom |
| Why is it like this? Before you undo a choice | [DECISIONS](docs/DECISIONS.md) |
| Measurements and listening rounds | [HISTORY](docs/HISTORY.md), an index |

## Rules that must hold

People's songs depend on 1 to 5. "No test" means that only you can catch the mistake.

**When a request goes against one of these rules,** even the owner's, change nothing yet. Say what would be lost, offer the nearest way that loses nothing, and go on only after the owner's second yes. (Owner, 2026-12-31.)

1. **Parameters: append at the very end of `createParameterLayout()`. Never rename, reorder or remove one, or change its id, range or default.** FL Studio stores automation by position, saved sounds use the id. Guard: the FL host test: names by place (342 to 358 only counted), defaults of 255 to 305, 309 to 341, 359 to 374. No test for the rest.
2. **Do not just append to the `FxParam` enum.** Its loop stands mid-list, so one more entry moves the 149 parameters behind it. [The safe way](docs/playbooks/effects.md). The same goes for every constant such a loop runs to (`Fx`, matrix slots, colors). Guard: the FL host test.
3. **Choice lists: never insert or reorder. Append freely only where the list has spare places** (strokes of a color, Auto Short Notes, phrases). Hosts store automation as a fraction of the list's length, so growing any other list shifts old automation and needs the owner's yes. No test.
4. **Presets keep name, place and sound; phrases keep their number.** Favorites go by name, hosts by place, songs by number. A new row lands in the middle of the bank unless it gets a higher `late`. **Never run `tools/make_presets.py --level` without `--last N`:** it levels the whole bank again. Guards: render test 25 (stored values, not the sound) for 943 presets of 0.6.0, `hash_presets` for the others.
5. **What the owner approved by ear keeps every sample.** Every new control leaves no trace at its default. Guard: `hash_presets` before and after ([measure](docs/playbooks/measure.md)), which hears one chord with every knob at home.
6. **One draw of chance to a statement, and a generator of its own for every new kind of chance.** Else Windows plays another take, or everybody after the new draw changes. Guards: `python3 tools/bench/draws.py`, `hash_presets`.
7. **Identity never changes:** `Jous`, `Jsm1`, `fi.jousimies.synth`, FL magic `JSMI`, file name `Jousimies_x64`, installer id `Jousimies`. Hosts, projects and installers know it by them. Guards on GitHub: `auval` (`Jsm1`, `Jous`), `installer/test.ps1` (file name). Others: none.
8. **No NaN or infinity into a parameter or the engine.** The engine then starts itself clean, which cuts every note (`recover`). Text goes through `typedNumber`; so must every new way in. Compiler flags that relax floating point remove the guards. Guards: MIDI test 6, render test 6b.
9. **Every note is addressed by its own `NoteKey`; there is no global pitch-bend path.** Guards: render tests 2 and 3, MIDI test 1, FL host test 2.
10. **Audio thread:** no allocation after `prepare()`, no locks (the FL wrapper has one of its own), no files. The window talks to it through atomics only. No test.
11. **`Source/DSP/` stays free of JUCE,** for the headless tests. Guard: the engine-only build.
12. **Generated files are never edited by hand** (list in [ARCHITECTURE](docs/ARCHITECTURE.md#generated-files)). `Tests/TestPresets.jbank` is left alone: tests measure on it.
13. **Licenses:** MIT, BSD or JUCE-compatible code only, fonts SIL OFL, third parties listed in `LICENSE.txt`. The FL SDK headers are fetched, never committed. Recordings are measured, never committed.
14. **The repository is public:** no secrets, private links or personal details.
15. **Users read US English, and are sent to eetusalin.fi, not to GitHub** (owner, 2026-12-26 and 12-29). Direct download links are fine. Existing preset and parameter names keep theirs ("Colour").
16. **Nothing is released without the owner's yes, and only the owner's ears approve a sound.**

## Build and test (Linux)

```sh
# Engine and its tests: no JUCE, no SDK
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJOUSIMIES_BUILD_PLUGIN=OFF
cmake --build build                          # about 5 minutes, one very large file
./build/JousimiesRenderTests /tmp/renders 2 3 25    # only these sections, 1 to 3 minutes; ends with "THE CHOSEN SECTIONS PASSED (0 failures)"
./build/JousimiesRenderTests /tmp/renders    # everything: 8 to 12 minutes on GitHub, longer here; "ALL TESTS PASSED (0 failures)"

# Everything (downloads JUCE unless you give -DJUCE_DIR=...)
cmake -S . -B build-all -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-all                      # 15 to 35 minutes on two cores
./build-all/JousimiesMidiTest                # seconds; "ALL MIDI CHECKS PASSED"
JOUSIMIES_SOAK_MINUTES=1 xvfb-run -a ./build-all/JousimiesFLHostTest build-all/fl/Jousimies/Jousimies_x64.so   # seconds; "ALL FL HOST CHECKS PASSED"
```

All three exit with 0 when everything passes. A section number no test has runs nothing and passes too: look for PASS lines. Which section covers what: [ENGINES](docs/ENGINES.md). Every push builds and tests on GitHub unless the message has `[skip ci]` (documentation only). Commit as `derpmunster <44649858+derpmunster@users.noreply.github.com>`.

## Update with your change, in the same commit

| Change | Document |
| --- | --- |
| Anything a user notices | `docs/RELEASE_NOTES.md`, and the user's guide ([how](docs/playbooks/release.md)) |
| A parameter, list, part or generated file | `docs/ARCHITECTURE.md`; its playbook if the steps changed |
| What an engine promises, or how it is measured | `docs/ENGINES.md` |
| Something decided, by the owner or by measurement | `docs/DECISIONS.md` |
| A mistake that cost time | `docs/TRAPS.md` |
| Released, merged, or a question answered | `docs/STATUS.md` |

Then run `python3 tools/check_docs.py`, a second.

## Relatives

Code is shared by copying, and fixes are carried over by hand, in both directions (owner, 2026-12-31). Name each in your report, with the products it may concern.

- **Vaskikas** (brass and woodwinds) began as a copy of Jousimies, **Pelimanni** as a copy of Vaskikas. Most files but players and singers have counterparts there.
- **TapparSAW**: the effects (`FxSuite.h`), the origin of Bowshots, the design of the Browser. **NiilBongo**: has a copy of our choir.

Which files are the same: [ARCHITECTURE](docs/ARCHITECTURE.md#shared-code). Which fix is where: [carry-over](docs/playbooks/carry-over.md#who-has-what).
