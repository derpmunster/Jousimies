# Jousimies

Freeware strings, pads and choirs: a string machine with grains and a choir, bowed and plucked players who read their notes, singers and chants, cinematic hits. Native FL Studio plugin (Windows), VST3, Audio Unit (Mac) and standalone app. JUCE 8.0.10, C++20, CMake. Every sound is synthesized: no samples, no activation, no network access, no telemetry.

The owner is GitHub `derpmunster`. **Work goes on in `claude/project-thread-18kv97`, not in `main`.** `main` follows releases and can be far behind. Before you begin: `git fetch`, then see [docs/STATUS.md](docs/STATUS.md).

## Read this for that task

| Task | Read |
| --- | --- |
| Find your way in the code: parts, signal path, threads, saved state, generated files | [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) |
| Change how something sounds, or add a stroke, word, voice or engine | [docs/playbooks/sound.md](docs/playbooks/sound.md), then the engine's own section in [docs/ENGINES.md](docs/ENGINES.md) |
| Add or change a parameter, an effect knob or effect type | [docs/playbooks/parameters.md](docs/playbooks/parameters.md) |
| Add an entry to a menu | [docs/playbooks/choice-lists.md](docs/playbooks/choice-lists.md) |
| Anything about Cutoff, its home or the filters | [docs/ENGINES.md](docs/ENGINES.md#cutoff-and-filter-types) |
| Add or change a preset or a Bowshots phrase | [docs/playbooks/presets.md](docs/playbooks/presets.md) |
| Change the window, its colors or its texts | [docs/playbooks/window.md](docs/playbooks/window.md) |
| Prove that sounds are unchanged; measure load | [docs/playbooks/measure.md](docs/playbooks/measure.md) |
| Release; bring `main` up to date; guide or reel | [docs/playbooks/release.md](docs/playbooks/release.md) |
| Carry a fix to or from Vaskikas, Pelimanni or TapparSAW | [docs/playbooks/carry-over.md](docs/playbooks/carry-over.md) |
| Something is wrong: silence, silent notes, other takes on Windows, moved automation, load that looks odd, a tool that stops | [docs/TRAPS.md](docs/TRAPS.md), by symptom |
| Why is it like this? Before you undo a choice | [docs/DECISIONS.md](docs/DECISIONS.md) |
| Measurements and listening rounds behind the sound | [docs/HISTORY.md](docs/HISTORY.md), an index |

## Rules that must hold

People's songs depend on 1 to 5. "No test" means that only you can catch the mistake.

1. **Parameters: append at the very end of `createParameterLayout()`. Never rename, reorder or remove one, or change its id, range or default.** FL Studio stores automation by position, saved sounds use the id. Guard: the FL host test holds the first 309 by a hash and the later ones by name, but for 342 to 358 (Bowshots Automation), which it only counts. No test compares ids or ranges.
2. **Do not just append to the `FxParam` enum.** Its loop stands in the middle of the list, so one more entry moves the 149 parameters behind it. The comments in `FxParams.h` say otherwise and are wrong. The [parameter playbook](docs/playbooks/parameters.md) has the safe way. Guard: the FL host test.
3. **Choice lists: never insert or reorder. Append freely only where the list has spare places** (strokes of a color, Auto Short Notes, phrases). Hosts store automation as a fraction of the list's length, so growing any other list shifts old automation and needs the owner's yes. No test.
4. **Presets keep name, place and sound; phrases keep their number.** Favorites go by name, hosts by place, songs by number. A new row lands in the middle of the bank unless it gets a higher `late`. **Never run `tools/make_presets.py --level` without `--last N`:** it levels the whole bank again. Guards: render test 25 for 943 presets of 0.6.0, `hash_presets` for the others.
5. **What the owner approved by ear keeps every sample.** Every new control leaves no trace at its default. Guard: `hash_presets` before and after ([measure](docs/playbooks/measure.md)), which hears one chord with every knob at home; no test does it for you.
6. **One draw of chance to a statement, and a generator of its own for every new kind of chance.** Compilers order two draws in one expression differently, so Windows would play another take; one more draw from an old generator changes everybody after it. Guards: `python3 tools/bench/draws.py` for two in one expression, `hash_presets` for one more; render test 41 for three cries.
7. **Identity never changes:** `Jous`, `Jsm1`, `fi.jousimies.synth`, FL magic `JSMI`, file name `Jousimies_x64`, installer id `Jousimies`. Hosts, projects and installers know the plugin by them. No test.
8. **No NaN or infinity into a parameter or the engine.** It stays in filters and delays; the engine then starts itself clean, which cuts every note (`recover`). Text goes through `typedNumber`; so must every new way in. Guards: MIDI test 6, render test 6b.
9. **Every note is addressed by its own `NoteKey`; there is no global pitch-bend path.** Per-note slides are why the native FL version exists. Guards: render tests 2 and 3, MIDI test 1, FL host test 2.
10. **Audio thread:** no allocation after `prepare()`, no locks in the engine, no files. The window talks to it through atomics only. (The FL wrapper has one lock of its own.) No test finds a breach.
11. **`Source/DSP/` stays free of JUCE,** for the headless tests. Guard: the engine-only build.
12. **Generated files are never edited by hand** (list in [ARCHITECTURE](docs/ARCHITECTURE.md#generated-files)). `Tests/TestPresets.jbank` is left alone: tests measure on it.
13. **Licenses:** MIT, BSD or JUCE-compatible code only, fonts SIL OFL, third parties listed in `LICENSE.txt`. The FL SDK headers are fetched, never committed. Recordings are measured, never committed.
14. **The repository is public:** no secrets, private links or personal details.
15. **Users read US English, and are sent to eetusalin.fi, not to GitHub** (owner, 2026-12-26 and 12-29). Direct download links are fine. Existing names of presets and parameters keep their spelling ("Colour").
16. **Nothing is released without the owner's yes, and only the owner's ears approve a sound.** Passing tests do not.

## Build and test (Linux)

```sh
# Engine and its tests: no JUCE, no SDK
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJOUSIMIES_BUILD_PLUGIN=OFF
cmake --build build                          # about 5 minutes, one very large file
./build/JousimiesRenderTests /tmp/renders 2 3 25    # only these sections, 1 to 3 minutes; ends with "THE CHOSEN SECTIONS PASSED (0 failures)"
./build/JousimiesRenderTests /tmp/renders    # everything: 8 to 12 minutes on GitHub, longer here; "ALL TESTS PASSED (0 failures)"

# Everything (JUCE 8.0.10 is downloaded unless you give -DJUCE_DIR=...)
cmake -S . -B build-all -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-all                      # 15 to 35 minutes on two cores
./build-all/JousimiesMidiTest                # seconds; "ALL MIDI CHECKS PASSED"
JOUSIMIES_SOAK_MINUTES=1 xvfb-run -a ./build-all/JousimiesFLHostTest build-all/fl/Jousimies/Jousimies_x64.so   # seconds; "ALL FL HOST CHECKS PASSED"
```

All three exit with 0 when everything passes. A section number no test has runs nothing and passes too: look for PASS lines. Which section covers what: [ENGINES](docs/ENGINES.md). Every push builds and tests on GitHub (Windows and Mac) unless the message has `[skip ci]`; use that for documentation only. Commit as `derpmunster <44649858+derpmunster@users.noreply.github.com>`.

## Update with your change, in the same commit

| Change | Document |
| --- | --- |
| Anything a user notices | `docs/RELEASE_NOTES.md`, and the user's guide ([how](docs/playbooks/release.md)) |
| A parameter, list, part or generated file | `docs/ARCHITECTURE.md`; its playbook if the steps changed |
| What an engine promises, or how it is measured | `docs/ENGINES.md` |
| Something decided, by the owner or by measurement | `docs/DECISIONS.md` |
| A mistake that cost time | `docs/TRAPS.md` |
| Released, merged, or a question answered | `docs/STATUS.md` |

Then run `python3 tools/check_docs.py`: dead paths, missing symbols, versions and counts that disagree, files over their limit. It takes a second.

## Relatives

Code is shared by copying. A fix to shared code is carried over by hand, in both directions (owner, 2026-12-31). What you fix here, name in your report to the owner with the products it may concern.

- **Vaskikas** (brass and woodwinds) began as a copy of Jousimies, **Pelimanni** as a copy of Vaskikas. Effects, hits, phrases, Browser, FL wrapper, installers and tools have counterparts there.
- **TapparSAW**: the effects (`Source/DSP/FxSuite.h`), the origin of Bowshots, and the design of the Browser.

Which files are still the same: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#shared-code).
