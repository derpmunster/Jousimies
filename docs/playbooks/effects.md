# Effects

Read this to add an effect knob, a type of effect, or a whole effect, or to take over a newer version from TapparSAW. `Source/DSP/FxSuite.h` is generated: never edit it. What is ours goes into `Source/DSP/FxExtras.h`, which the suite calls through `FxHooks`.

**The one hook here is `after`.** It gets the sound behind each effect, also when that effect's mix is 0. **It is not called for the Compressor,** which leaves the loop before it (`processStep`); the header of `FxExtras.h` says "after each effect", which is wrong.

## Add an effect parameter

`FxParam` in `Source/DSP/FxParams.h` is an enum with a table, `kFxParams`. The host's list, the reader and `Tests/PresetLoader.h` go over it in loops; the control on the page does not follow by itself. **The loop for the later entries stands before Vowel Envelope in the host's list. One more entry would move the 149 parameters behind it.** The comments in that file say the opposite.

1. Append to the enum, before `kNumFxParams`, and to the end of `kFxParams`.
2. Freeze the old loop: in `FxParams.h` add `constexpr int kNumFxParamsV2 = <your first new entry>;`, and in `createParameterLayout` let the loop that begins at `kNumFxParamsV1` end at `kNumFxParamsV2`.
3. At the very end of `createParameterLayout`: `for (int i = dsp::fx::kNumFxParamsV2; i < dsp::fx::kNumFxParams; ++i) addFx (i);` with a higher version hint, which `addFx` has to be given ([parameters](parameters.md#add-a-parameter), step 3).
4. Its use in `FxExtras.h`, its control in `Source/Plugin/FxPage.cpp`.
5. Steps 7 to 10 of [parameters](parameters.md#add-a-parameter).

**Check:** in the FL host test "the first 309 are where they were" passes and your parameter is the last. Tried both ways on 2026-12-31: the plain append fails three checks, this one moves nothing.

## Add an effect type

A type is an entry in a full choice list: read [choice-lists](choice-lists.md) first. Raise the highest value of its row in `kFxParams` with the names, since the menu is built up to that number.

**The suite does not know the new number,** and hands it to its own code all the same. Something has to step in before, and `after` comes too late. Vaskikas and Pelimanni have such hooks for the chorus (`chorusType`, `chorusShare`: a type of theirs, Smoke, takes over within 8 ms); here they are missing. Carry the replacement over from Vaskikas' `tools/port_fx.py`, or write one like it for another effect, and make `FxSuite.h` anew.

## Add a whole effect

Nobody has done it. The order was tried on `FxParams.h` alone, the rest is read in the code.

1. **Its number:** append to `Fx` before `kNumFx`, and fill `kFxDefault`, `kFxNames`, `kFxOnIds` and `kFxMixParam`. A forgotten row compiles: a missing mix is parameter 0, so switching the new effect off would silence the distortion.
2. **Its place in the host's list:** the loop that makes the On switches runs to `kNumFx` and stands mid-list. Let it end at 7, and append the new switch and knobs at the very end.
3. **The order** is saved as one hex digit for each effect, in every project and user preset (`fxOrder`). With eight, an old order is taken for damaged and **falls back to the default: everybody loses an order of their own** (tried). So `unpackOrder` must first see that only the last place is wrong, and put the new effect there. Eight digits fill the 32 bits.
4. **The sound:** a branch for its number in `FxExtras::after`. The suite does not know its mix, so `after` gets 0: read the value from `v` and smooth it yourself.
5. **The FX page:** `timerCallback` calls `setDimmed` on every effect up to `kNumFx`, so one without an `effect (...)` of its own is a null pointer. In `OrderStrip::tick` the factor 128 is 2 to the 7: make room for one more. In the Scene the page's room is a picture ([window](window.md)).

**Check:** every hash is the same; the FL host test; an old project with an order of its own keeps it; render tests 13 (it turns the order round while playing) and 15.

## Take over a newer version of a copied effect

**Released sound stays:** of the 1,339 presets 1,329 use the EQ, 1,290 the reverb, 413 the delay, 335 the compressor, 102 the distortion. So a newer one comes in **beside** the old one, off by default.

1. Compare: `python3 tools/port_fx.py <TapparSAW> /tmp/suite.h` with TapparSAW's tag `v1.11.0` gives today's `FxSuite.h`; what later tags changed is the difference ([T15](../TRAPS.md)). A fix that leaves every hash as it was goes into the script's replacements.
2. Put newer code into a class of its own, with a hook that lets it take over, chosen by a new parameter at the very end.
3. Going from one to the other must not click; the one that is off costs nothing and leaves no tail.
4. License lines in `LICENSE.txt`, the owner's ears.

## A complete answer or change also covers

- Hashes of all presets; old projects and packs; both mappings (`ParameterReader::read` and the test loader).
- Load when off: `load.cpp`, column `silent`. Tails, Stop and Panic; mono and other sample rates.
- The control in three looks, dimmed when the effect is off; guide, release note, presets.
- Vaskikas and Pelimanni, which have the same page; a fix to an effect may belong in TapparSAW ([carry-over](carry-over.md)).
