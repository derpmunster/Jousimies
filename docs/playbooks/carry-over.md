# Carry a fix to or from a relative

Read this when you mended code that Vaskikas or Pelimanni also has, or when they mended something Jousimies has. Which files are shared: [ARCHITECTURE](../ARCHITECTURE.md#shared-code).

1. Look first whether the other product has the fault: names differ, and some code differs on purpose.
2. Make the patch with the other product's names, and try it there without changing anything:

```sh
git format-patch -1 <commit> --stdout -- Source Tests | sed 's/Jousimies/Vaskikas/g; s/jousimies/vaskikas/g; s/JOUSIMIES/VASKIKAS/g' > /tmp/fix.patch
cd <checkout of the other product> && patch -p1 --dry-run < /tmp/fix.patch
```

   For Pelimanni swap in its name. The other way round, take the patch there with their names first.
3. Pieces that fail are carried by hand, but look first whether the fix is in already in other words. The piano roll fix of Vaskikas fitted in 3 of 6 pieces here.
4. Leave out release notes, presets and generated files. For `FxSuite.h` the fix goes into each product's `tools/port_fx.py`.
5. Run the other product's own tests and its `hash_presets`: a fix that is silent here may change a sound there.
6. Work in the other repository only if your task includes it. Otherwise name the fix, the commit and the products it concerns in your report to the owner.

**Fixes to the effects themselves** may belong in TapparSAW, where they come from. Its MIT notice stays in `LICENSE.txt`.

**NiilBongo has a copy of the choir:** thirteen headers of our v1.2.0 in its `niilbongo/engine/choir/`, one line changed for GCC. Mend a fault here first, then name it for NiilBongo, whose released words (made sounds 117 to 123) may change with it. `ChantMouth.h` and `Voices.h` have moved on here since. What is there: `AnalogDrift`, `Chant*`, `Chants`, `DspUtils`, `Formant`, `Four`, `StagePlaces`, `Voices`, `VoicesChoir`.

## Who has what

The same table stands in all three repositories: change it in all of them, or name the change in your report. Compared on 2026-12-31.

| | Jousimies | Vaskikas | Pelimanni |
| --- | --- | --- | --- |
| Notes to the piano roll with their volume | `f12cd19` | `ee450e6` | `2ceb347` |
| Stop of the song stops the phrase | `songStopped` | `stopBowshotsWithSong` | as Vaskikas |
| A phrase's notes at the ends of the piano | clamped to 12 to 120 | folded back by octaves | folded; left hand kept from G2 and G3 (`bowSeat`) |
| Notes in one pass (`kBowMost`) | 512 | 512 | 768 |
| A menu finds its entry | by row, so never in another order | by number; spare places are a line | as Vaskikas |
| Chorus type Smoke, and its hooks in the suite | no | yes | yes |
| Comment on appending in `FxParams.h` | wrong | wrong | mended |
| Factory presets without a stored Cutoff, so without a home | none | 277 of 401 | 394 of 504 |
| Test that holds order and lists | names only, by place | one place | all (`Tests/FrozenLists.txt`) |
| `draws.py`: two draws of chance in one expression | yes | no; run there, found nothing | no; run there, found nothing |
| MIDI besides the mod wheel | CC 11, by channel | CC 2 | CC 2 |
| Packages without a guide | stop the build | allowed | allowed |

**Different on purpose:** singers have a home for Cutoff here, the players only beside others: compare the rules before you carry a fix to the filters. Phrases are called Bowshots here, Forgeruns in Vaskikas, tunes of the Tunebook in Pelimanni; ids and classes (`bow*`) are the same.

## A complete answer or change also covers

- Both directions, and both relatives: a copy of a copy may have the fault twice.
- Parameters and lists there have other places and other spare rooms: never carry a layout or a test's numbers.
- The other product's rules, tests, hashes, release note and version. A released sound there needs the owner's yes too.
- Their documents, if the fix changes what they say.
- What was not carried, and why, in your report.
