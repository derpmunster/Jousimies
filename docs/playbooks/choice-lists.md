# Add a choice to a list

Read this before you add an entry to any menu that is a parameter: a filter type, a chord, a chant, an articulation, an effect type, an engine.

## Append, and only where there is room

Never insert, reorder or remove. Saved sounds hold the number of the entry, so an insertion changes what they mean.

**The order on screen is the order of the list.** A menu made by `Choice` (`Source/Plugin/Widgets.cpp`) is tied to its parameter by JUCE's `ComboBoxAttachment`, which goes by the row, not by the id of the item: rows in another order would choose the wrong entry, and so would a row left out (read in JUCE's source). To show a new entry elsewhere than last, the menu needs its own `juce::PopupMenu` with ids and a `juce::ParameterAttachment`, as the words of the chants have (`Source/Plugin/ChantView.cpp:addChants`, `ChantPlace`).

Appending is safe for **saved sounds** always, but for **automation** only where the list has spare places. A host stores automation from 0 to 1 over the length of the list. In a list of five, 0.75 is the fourth; in a list of six, the fifth. It has happened here: automation of 0.3.1 for the vowels and the mod matrix landed on other values once those lists had grown ([V04_NOTES](../V04_NOTES.md)).

| Has spare places: append | Places | Full: every entry shifts automation |
| --- | --- | --- |
| Strokes of a color (`StrokeLane`, `acLane1` to `acLane16`) | 32 | Filter Type (`FilterType`), Chord on a Key (`HitChord`) |
| Auto Short Notes (`ShortPlays`) | 16 | Chants (all sixteen Words), their paces, Words By, types, registers |
| Bowshots phrase (`kBowPhraseSlots`) | 4,096 | Articulation, Frill, Instrument, Strings, Violin, Low Strings |
| | | Cry and Cry Says; vowels, consonants, Male / Female |
| | | Matrix sources and destinations, LFO shapes and divisions, gate rates |
| | | All effect types, delay times, filters and routes |
| | | Engines, models and qualities; Vowel Envelope; Each Key |
| | | Bowshots Automation, speed, key, scale, automation targets, shapes and times |

**A full list has to grow?** Nothing here translates old automation. A list that is new in a version that is not released yet can still grow. For any other: tell the owner what it does to songs that automate that control and get a yes, or put the new choice in a parameter of its own at the end, off by default.

An engine is such a list too: a third entry in String Engine would turn every automation of "Acoustic" into the new one. A new engine gets a parameter of its own.

## After appending

1. The enum and its names array together, `count` last. Then the behavior.
2. Clamps that do not go by `count`, in `ParameterReader::read` **and** `Tests/PresetLoader.h` (engines, models, qualities, Vowel Envelope and some Bowshots values have a plain number).
3. `RANGES` in `tools/make_presets.py`. If you forget it, a preset with the new entry gets the old last one **without a word**. The script's own word lists too.
4. Tables with one row for each entry. A chant has three ([sound](sound.md#add-an-engine-a-stroke-a-word-a-voice)).
5. A check in the engine's section of `Tests/RenderTests.cpp`. Loops that go to `count` take the new entry in, but arrays beside them may be too short: `many` in test 41 b has one number for each chord.

**Check:** `hash_presets` says the same before and after ([measure](measure.md)); the FL host test still passes, since no place in the list has moved. **No test notices shifted automation.**

## A complete answer or change also covers

- Saved sounds and automation, each by itself: the first are safe after an append, the second only with spare places.
- The owner's yes where a released list without spare places grows, with what it does to songs.
- The menu in all looks: does the longest word fit, and does the entry stand where people look for it?
- A sound that is new: what it costs, no click when it is chosen while a note sounds, every engine it is offered for.
- Presets that use it, guide (it lists the entries), release note, relatives.
