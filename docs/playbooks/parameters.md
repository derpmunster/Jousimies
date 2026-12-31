# Parameters, choice lists and effect knobs

Read this before you add or change anything a host can automate. A mistake here damages songs that people have already made, and mostly no test notices.

What hosts keep: FL Studio stores automation by a parameter's **position** and as a fraction of its range; saved sounds store real values by **id**; Logic and GarageBand go by position in a list that JUCE sorts for the Audio Unit. So a new parameter needs the last position, its own id and a higher version hint, and a released one keeps name, id, range and place.

## Add a parameter

1. `Source/Plugin/Parameters.h`: the id in `ParamIDs`, and a pointer in `ParameterReader`.
2. `Source/Plugin/Parameters.cpp`, three places:
   - push it as the **last** entry of `createParameterLayout`, after `voiceCryDiction` and whatever came later. Not beside its relatives;
   - `get (...)` in the constructor of `ParameterReader`;
   - copy it in `ParameterReader::read`, a choice with a clamp.
3. **Version hint:** the number after the id in `juce::ParameterID { id, 1 }`. Everything so far has 1. Give new ones a higher one (2 next). `addFloat` and `addChoice` have 1 built in: give them an argument for it, or push the parameter without them. JUCE sorts the Audio Unit's list by hint, then by a hash of the id, so a new parameter with hint 1 lands in the middle (verified in JUCE 8.0.10, `GetParameterList`; not tried in Logic). FL Studio and VST3 do not use it. For the parameters of 1.4.0 this is OPEN (Q3).
4. Its field in the engine's struct (`LayerParams` and its neighbors in `Source/DSP/JousimiesEngine.h`), **with a default that changes nothing**: older songs lack the value and get the default. Continuous values that reach the sound need smoothing, or they click.
5. **`Tests/PresetLoader.h:parametersFromValues`: the same mapping again.** Without it render tests, bench, reel and preset leveling ignore the parameter without a word.
6. `RANGES` at the top of `tools/make_presets.py`, if presets may use it: the script stops at an id it does not know.
7. The control on its page ([window](window.md)), with a tool tip of one sentence. A value that can be typed goes through `typedNumber`: "nan" and "inf" are numbers to JUCE.
8. `Tests/FLHostTest.cpp`: raise `kCount` and the number in its message, raise the `+ 33` in the last check, and add a row with name and default text at the end of `hits`, which holds its place. Never touch `kSettled` and `kNames`: they are the proof for the first 309.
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

An effect type is a new entry in a choice list, and the lists of effect types are full: read the next section first. The sound goes into `Source/DSP/FxExtras.h`, called through the hooks (`FxHooks`) that `tools/port_fx.py` puts into the suite. Never into `FxSuite.h` by hand.

## Add a choice to a list

Never insert, reorder or remove. Saved sounds hold the number of the entry, so an insertion changes what they mean.

Asked to show it first, or anywhere but last? Append it to the list, and change only the order on screen: `Choice` in `Source/Plugin/Widgets.cpp` gives every menu line the entry's number plus one as its id, so the order of its `addItem` calls is free.

Appending is safe for **saved sounds** always, but for **automation** only where the list has spare places. A host stores automation from 0 to 1 over the length of the list. In a list of five, 0.75 is the fourth; in a list of six, the fifth. It has happened here: automation of 0.3.1 for the vowels and the mod matrix landed on other values once those lists had grown ([V04_NOTES](../V04_NOTES.md)).

| Has spare places: append | Places | Full: every entry shifts automation |
| --- | --- | --- |
| Strokes of a color (`StrokeLane`, `acLane1` to `acLane16`) | 32 | Filter Type (`FilterType`), Chord on a Key (`HitChord`) |
| Auto Short Notes (`ShortPlays`) | 16 | Chants (all sixteen Words), their paces, Words By, types, registers |
| Bowshots phrase (`kBowPhraseSlots`) | 4,096 | Articulation, Frill, Instrument, Strings, Violin, Low Strings |
| | | Cry and Cry Says; vowels, consonants, Male / Female |
| | | Matrix sources and destinations, LFO shapes and divisions, gate rates |
| | | All effect types, delay times and routes |
| | | Bowshots speed, key, scale, automation targets, shapes and times |

**A full list has to grow?** Nothing here translates old automation. A list that is new in a version that is not released yet can still grow. For any other: tell the owner what it does to songs that automate that control and get a yes, or put the new choice in a parameter of its own at the end, off by default.

After appending: the enum and its names array together; the behavior; clamps that do not go by `count` in `ParameterReader::read` and `Tests/PresetLoader.h`; the range in `RANGES` and the word lists in `tools/make_presets.py`; tables with one row for each entry (a chant has three: [sound](sound.md)). `hash_presets` must stay the same.
