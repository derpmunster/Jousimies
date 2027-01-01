# Parameters

Read this before you add or change anything a host can automate. For a new entry in a menu: [choice-lists](choice-lists.md). For an effect knob, type or a whole effect: [effects](effects.md). A mistake here damages songs that people have already made, and mostly no test notices.

What hosts keep: FL Studio stores automation by a parameter's **position** and as a fraction of its range; saved sounds store real values by **id**; Logic and GarageBand go by position in a list that JUCE sorts for the Audio Unit. So a new parameter needs the last position, its own id and a higher version hint, and a released one keeps name, id, range and place.

## Add a parameter

1. `Source/Plugin/Parameters.h`: the id in `ParamIDs`, and a pointer in `ParameterReader`.
2. `Source/Plugin/Parameters.cpp`, three places:
   - push it as the **last** entry of `createParameterLayout`, after `voiceCryDiction` and whatever came later. Not beside its relatives, and not by making a constant larger that one of the loops runs to ([sound](sound.md#parts-every-sound-goes-through));
   - `get (...)` in the constructor of `ParameterReader`;
   - copy it in `ParameterReader::read`, a choice with a clamp.
3. **Version hint:** the number after the id in `juce::ParameterID`. Parameters up to 1.3.0 have 1, those of 1.4.0 have 2. For a later version set `since` in `createParameterLayout` one higher before the first new one, and use `since` in all of them; `addFloat` does it by itself. JUCE sorts the Audio Unit's list by hint, then by a hash of the id, so a new parameter with an old hint lands in the middle (verified in JUCE 8.0.10, `GetParameterList`; not tried in Logic). FL Studio and VST3 do not use it. Guard: MIDI test 13.
4. Its field in the engine's struct (`LayerParams` and its neighbors in `Source/DSP/JousimiesEngine.h`), **with a default that changes nothing**: older songs lack the value and get the default. Continuous values that reach the sound need smoothing, or they click: a `LinearSmoother` beside `sCutoff` in `JousimiesEngine.h`, in both of its lists there: `prepare` and `applyTargets`. A value of a part that all notes share can have its own beside that part, outside the lists, as `sTail` for the hall of a hit: prepared and reset in `prepare`, `setTarget` where the part is played.
5. **`Tests/PresetLoader.h:parametersFromValues`: the same mapping again.** Without it render tests, bench, reel and preset leveling ignore the parameter without a word.
6. `RANGES` at the top of `tools/make_presets.py`, if presets may use it. The script stops at an id it does not know, but a value outside the range is clamped **without a word**.
7. The control on its page ([window](window.md)), with a tool tip of one sentence. A value that can be typed goes through `typedNumber`: "nan" and "inf" are numbers to JUCE.
8. `Tests/FLHostTest.cpp`: raise `kCount` and the number in its message, raise the `+ 33` in the last check (all three by one for each new parameter), and add a row with name and default text at the end of `hits`, which holds its place. Never touch `kSettled` and `kNames`: they are the proof for the first 309.
9. A section or a check in `Tests/RenderTests.cpp`: it does what it says, and at its default nothing changes.
10. The table of places in [ARCHITECTURE](../ARCHITECTURE.md#from-a-parameter-to-the-sound), the release notes, and the guide: its words **and a new picture of the page** ([window](window.md#check)).

`384ccb2` (Diction) is a complete example, but for the version hint, which came later.

**Check:** `hash_presets` prints the same before and after ([measure](measure.md)); render tests pass; the FL host test prints one parameter more than before.

## A complete answer or change also covers

- **Defaults of released parameters never change.** A song or preset that lacks the value gets the default, so a new one changes old sounds, and a double click takes everybody to another place. Only 48 of the 375 are stored by every factory preset; `hash_presets` goes round the plugin and does not notice. Write the value into new presets instead.
- Old songs and packs: the parameter is missing there, and what they get must be the old sound.
- Every format: FL Studio by position, VST3, Audio Unit (version hint), the app. The control in all three looks.
- `ParameterReader::read` **and** `Tests/PresetLoader.h`, with the same default and the same clamp.
- Which sounds hear it: machine, classic choir, players, singers, chants, robot, cries. Say so in the tool tip if not all do.
- What it costs when it is off. A value that is no number.
- Something that is no parameter but belongs to the sound (as `cutoffHome`) is saved in two places, project and preset file, and neither the script nor the test loader knows it.
- Tests, guide, release note, relatives ([carry-over](carry-over.md)), and the owner's ears once a preset uses it.
