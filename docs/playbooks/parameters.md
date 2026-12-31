# Parameters and effect knobs

Read this before you add or change anything a host can automate; for a new entry in a menu, [choice-lists](choice-lists.md). A mistake here damages songs that people have already made, and mostly no test notices.

What hosts keep: FL Studio stores automation by a parameter's **position** and as a fraction of its range; saved sounds store real values by **id**; Logic and GarageBand go by position in a list that JUCE sorts for the Audio Unit. So a new parameter needs the last position, its own id and a higher version hint, and a released one keeps name, id, range and place.

## Add a parameter

1. `Source/Plugin/Parameters.h`: the id in `ParamIDs`, and a pointer in `ParameterReader`.
2. `Source/Plugin/Parameters.cpp`, three places:
   - push it as the **last** entry of `createParameterLayout`, after `voiceCryDiction` and whatever came later. Not beside its relatives;
   - `get (...)` in the constructor of `ParameterReader`;
   - copy it in `ParameterReader::read`, a choice with a clamp.
3. **Version hint:** the number after the id in `juce::ParameterID { id, 1 }`. Everything so far has 1. Give new ones a higher one (2 next). `addFloat` and `addChoice` have 1 built in: give them an argument for it, or push the parameter without them. JUCE sorts the Audio Unit's list by hint, then by a hash of the id, so a new parameter with hint 1 lands in the middle (verified in JUCE 8.0.10, `GetParameterList`; not tried in Logic). FL Studio and VST3 do not use it. For the parameters of 1.4.0 this is OPEN (Q3).
4. Its field in the engine's struct (`LayerParams` and its neighbors in `Source/DSP/JousimiesEngine.h`), **with a default that changes nothing**: older songs lack the value and get the default. Continuous values that reach the sound need smoothing, or they click: a `LinearSmoother` beside `sCutoff` in `JousimiesEngine.h`, in both of its lists there: `prepare` and `applyTargets`.
5. **`Tests/PresetLoader.h:parametersFromValues`: the same mapping again.** Without it render tests, bench, reel and preset leveling ignore the parameter without a word.
6. `RANGES` at the top of `tools/make_presets.py`, if presets may use it. The script stops at an id it does not know, but a value outside the range is clamped **without a word**.
7. The control on its page ([window](window.md)), with a tool tip of one sentence. A value that can be typed goes through `typedNumber`: "nan" and "inf" are numbers to JUCE.
8. `Tests/FLHostTest.cpp`: raise `kCount` and the number in its message, raise the `+ 33` in the last check (all three by one for each new parameter), and add a row with name and default text at the end of `hits`, which holds its place. Never touch `kSettled` and `kNames`: they are the proof for the first 309.
9. A section or a check in `Tests/RenderTests.cpp`: it does what it says, and at its default nothing changes.
10. The table of places in [ARCHITECTURE](../ARCHITECTURE.md#from-a-parameter-to-the-sound), the release notes, the guide.

`384ccb2` (Diction) is a complete example, except for the version hint.

**Check:** `hash_presets` prints the same before and after ([measure](measure.md)); render tests pass; the FL host test prints one parameter more than before.

## Add an effect parameter

`FxParam` in `Source/DSP/FxParams.h` is an enum with a table, `kFxParams`. Everything is built by loops over it, also in `Tests/PresetLoader.h`. **The loop for the later entries stands before Vowel Envelope in the host's list. One more entry would move the 149 parameters behind it.** The comments there do not say so.

1. Append to the enum, before `kNumFxParams`, and to the end of `kFxParams`.
2. Freeze the old loop: in `FxParams.h` add `constexpr int kNumFxParamsV2 = <your first new entry>;`, and in `createParameterLayout` let the loop that begins at `kNumFxParamsV1` end at `kNumFxParamsV2`.
3. At the very end of `createParameterLayout`: `for (int i = dsp::fx::kNumFxParamsV2; i < dsp::fx::kNumFxParams; ++i) addFx (i);` For the version hint see step 3 above.
4. Use the value in `Source/DSP/FxExtras.h`. `FxSuite.h` is generated.
5. Steps 7 to 10 above.

**Check:** in the FL host test "the first 309 are where they were" passes and your parameter is the last. Tried both ways on 2026-12-31: the plain append fails three checks and moves 149 parameters, this one adds the last place and moves none.

## Add an effect type

An effect type is a new entry in a choice list, and the lists of effect types are full: read [choice-lists](choice-lists.md) first. Raise the highest value of its row in `kFxParams` with the names: the menu is built up to that number. The sound goes into `Source/DSP/FxExtras.h`, called through the hooks (`FxHooks`) that `tools/port_fx.py` puts into the suite. Never into `FxSuite.h` by hand.

## A complete answer or change also covers

- **Defaults of released parameters never change.** A song or preset that lacks the value gets the default, so a new one changes old sounds, and a double click takes everybody to another place.
- Old songs and packs: the parameter is missing there, and what they get must be the old sound.
- Every format: FL Studio by position, VST3, Audio Unit (version hint), the app. The control in all three looks.
- `ParameterReader::read` **and** `Tests/PresetLoader.h`, with the same default and the same clamp.
- Which sounds hear it: machine, classic choir, players, singers, chants, robot, cries. Say so in the tool tip if not all do.
- What it costs when it is off. A value that is no number.
- Something that is no parameter but belongs to the sound (as `cutoffHome`) is saved in two places, project and preset file, and neither the script nor the test loader knows it.
- Tests, guide, release note, relatives ([carry-over](carry-over.md)), and the owner's ears once a preset uses it.
