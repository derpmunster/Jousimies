# Traps

What went wrong before, or would, how it shows, and what to do instead. Search it for your symptom. Playbooks point here where a trap concerns them.

## Saved songs

**T1. An effect parameter was appended, and the automation of other controls moves.** The loop over the later `FxParam` entries stands in the middle of the host's list, so the 149 parameters behind it shift by one. The comments in `Source/DSP/FxParams.h` promise the opposite. Do it as in [effects](playbooks/effects.md#add-an-effect-parameter). Shown by: FL host test, "the first 309 are where they were".

**T2. A choice was appended to a full list, or a range grew, and old automation lands elsewhere.** Hosts store automation as a fraction of the range. It has happened here: automation of 0.3.1 for Ensemble Rate, the vowels and the mod matrix moved in 0.3.9 ([V04_NOTES](V04_NOTES.md), "For projects made with 0.3.1"). See [the table of lists](playbooks/choice-lists.md). "New ones only at the end" in old notes and comments is right for saved sounds and says nothing of automation. No test.

**T3. In Logic or GarageBand, automation is on another parameter after an update.** JUCE sorts the Audio Unit's list by version hint, then by a hash of the id. Parameters up to 1.3.0 have hint 1, whenever they were added, and those of 1.4.0 have 2. Do not change the hint of a released one: it would move them again. Give new ones a higher hint. Verified in JUCE's source, not in a host. Guard: MIDI test 13.

**T4. A new preset stands in the middle of the bank.** The script sorts by `late`, category and name, not by row. Hosts count programs by place. Give it a `late` above the highest ([presets](playbooks/presets.md#add-a-preset)). Tried on 2026-12-31: a row at the end of `VOICE_HITS` came out 41 places before the end. Test 41 notices other categories among the hits, but not this.

**T5. Many presets have moved a little in level.** `--level` ran without `--last N`. Take back `Presets/Factory.jbank` and `tools/preset_trims.json`.

**T6. A star in Favorites is gone.** The preset was renamed; nothing maps old names (STATUS, Q2). `WAS_CALLED` keeps its place in the bank, not its star.

**T29. After an effect was added, songs have lost their own order of the effects.** The saved order has a digit for each effect; an old one looks damaged and gives way to the default ([effects](playbooks/effects.md#add-a-whole-effect), step 3).

**T30. A renamed preset is too quiet or too loud, or stands elsewhere.** Levels go by name, places by `WAS_CALLED` ([released-presets](playbooks/released-presets.md)).

**T7. A new parameter works in the plugin but not in render tests, bench, reel or leveling.** It is missing in `Tests/PresetLoader.h:parametersFromValues`. Nothing reports it.

## FL Studio

**T8. Notes from To piano roll are silent.** The SDK's C++ header calls `TNoteParams.Vol` an int, but FL reads a float from 0 to 1. Copy the float's bits (`f12cd19`). If an SDK field behaves oddly, compare with the Delphi header.

**T9. A phrase plays on after Stop.** `reset()` silences voices only, and the phrase returns with its next note. Call `stopPhrase` or `songStopped`. Guard: FL host test 5s.

**T10. After a change to the wrapper FL freezes, or a note hangs.** (From the design, not from an accident.) FL calls back into the plugin from `Voice_Kill`. Make FL's calls outside the plugin's own lock, as `Gen_Render` does. A slot that FL never frees is taken back; the host test (5b) covers it.

**T11. The FL host test cannot find a knob.** A new window opens on the Browser, and GitHub's screen is narrower than the window. The test sets the page with `JousimiesWindowPage`; do not click tabs there (`b1b60c4`).

## Sound that differs or stops

**T12. Test 41 fails on Windows only, or Windows sings another take.** Two draws of chance in one expression: the compiler chooses which comes first (`a8bc882`). `python3 tools/bench/draws.py` finds them. The same with chords: `std::sort` leaves equal times in any order; use `std::stable_sort` (`756ba45`).

**T13. The synth is silent until it is loaded again.** A value that is no number got into a filter or delay; JUCE reads "nan" and "inf" as numbers (`00947f3`). `recover()` catches it now: `getRecoveryCount()` must be 0 in a healthy run. Look for the way in that lacks `typedNumber` or a guard.

**T14. Results change from one build to the next.** A figure that is never set is 0 here and anything elsewhere (`f17754b`). Build `hash_presets` a second time with `-ftrivial-auto-var-init=pattern`: the hashes must be the same.

**T27. Cutoff, Resonance or the mod wheel does nothing on a voice.** A singer's low-pass rests while Cutoff stands where the preset has it ([ENGINES](ENGINES.md#cutoff-and-filter-types)). If it never closes, the preset stores no Cutoff and has no home. Vaskikas and Pelimanni have that fault (2026-12-31); all factory presets here store one.

**T28. A menu chooses the wrong entry.** Its rows stand in another order than the list: JUCE's `ComboBoxAttachment` goes by the row ([choice-lists](playbooks/choice-lists.md)).

## Tools and tests

**T15. `tools/port_fx.py` stops with an AssertionError.** TapparSAW's `engine/Effects.h` has moved on. With its tags `v1.10.2` to `v1.11.1` the result is exactly today's `FxSuite.h`, with `v1.12.0` to `v1.15.0` it differs, from `v1.16.0` on it stops (tried on 2026-12-31). Carry a fix over by hand into the script's replacements, and compare all presets.

**T16. Load reads many times too high.** A plain program leaves denormal numbers on. Measure with `load.cpp`, or the modes `cpu` and `blow` of the bench ([measure](playbooks/measure.md)).

**T17. A hit looks five times too light.** `cpu` averages ten seconds of silence. Use `blow`.

**T18. A load test fails after something else was made cheaper.** It is a ratio, and its reference moved (`f9f30c5`, `ccb900e`, `d8f8c56`). Often only one system fails: the ratio differs by compiler and processor, and one that stands near its limit tips there first. Print the ratio before you look at the code. References, figures and how to set a limit: [measure](playbooks/measure.md#load-limits-in-the-render-tests).

**T19. The tests die on Windows before the first line.** An engine is megabytes large: keep it on the heap, never as a local of `main()` (`6a1726f`).

**T20. Presets vanish or menus are garbled.** A bare `&` in the bank's XML (`f7b3359`). Test 16 looks for it.

**T21. The build says "failure" but no test failed.** The Mac job was cancelled or found no machine. Start the workflow by hand with `mac` = `macos-26-intel`.

**T22. A tag starts no workflow.** Its commit has `[skip ci]` in the message (inferred from GitHub's rule). The same goes for a release published by hand, since that makes the tag.

**T23. Files that do not belong are in a commit.** Fonts were once removed that way, and renders slipped in (`d4ade39`, `25d5ae3`). Look at `git status` before you commit.

**T31. Every hash differs, or render test 6b fails, and no sound was touched.** Another compiler, machine or flag: relaxed floating point does both ([D30](DECISIONS.md)).

## By ear

**T24. Grain, hiss or a drone in a sung voice.** Added noise, a steady tone beside the note, or all bands trembling together: "What the tests had missed" in [V15_CRIES_NOTES](V15_CRIES_NOTES.md).

**T25. Every test passes and the owner says no.** A figure is not an ear. Send examples early, one key at a time and several.

**T26. A control of the Scene is drawn in the wrong place.** Most knobs are in rendered pictures, and the room has to be rendered again ([window](playbooks/window.md)).
