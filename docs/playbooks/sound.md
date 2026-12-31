# Change how something sounds, or add to an engine

Read this before you touch `Source/DSP/`. Then read the engine's own section in [ENGINES](../ENGINES.md): what is approved, what is generated, which tests watch it, and where the measurements are.

## Before you write

1. **Is it approved?** What the owner approved by ear keeps every sample. A new sound comes beside it: a new parameter that is off, a new entry, a new preset. Changing an approved one needs the owner's yes, for that sound.
2. **Is it fitted?** Throats, bodies, cries and habits of players are fitted to recordings. Change those figures by measurement, not by ear or eye. The recordings are not in the repository; if you need them, say so in your report.
3. **Take the hashes** of the bank as it is ([measure](measure.md#prove-that-sounds-are-unchanged)).

## While you write

- **One draw of chance to a statement,** and a generator of its own for every new kind of chance. An additional draw from an old generator changes everybody after it.
- Set every figure of a struct. One that is never set is 0 here and anything elsewhere.
- No allocation after `prepare()`, no locks, no files.
- Continuous controls that reach the sound need smoothing, or they click. Shape a tone slowly, move its pitch at once.
- What rings on when a voice is over (filters, stores) has to be emptied when another note starts there.
- No JUCE in `Source/DSP/`.

## Add an engine, a stroke, a word, a voice

1. A new model in a header of its own, off by default, chosen by a **new** parameter at the end ([parameters](parameters.md)), not by a third entry in String Engine or Choir Engine. It never replaces the old one ([D2](../DECISIONS.md)).
2. A new entry of a list goes to the end of it. Has the list spare places? `StrokeLane` and `ShortPlays` have; chants, articulations, frills, cries and chords have not, and one more shifts old automation ([lists](choice-lists.md)).
3. **A new chant,** besides its row in `kChants` (`Source/DSP/Chants.h`) needs its directions in `ChantDirections.h` and a row of noughts in `ChantTrims.h`: `python3 tools/bench/chant_trims.py --new`, or nothing builds. The script wants a finished `build/bench`, so build that **before** you add the chant. Then the trims below. At the end of the list it stands behind the held vowels, so the menu shows it under Held vowels until `kChantKinds` and `addChants` (`Source/Plugin/ChantView.cpp`) say otherwise; `RANGES` for `voiceChant` and the counts in test 31 (48, 48 and five) change too.
4. Sound examples to the owner before it enters the bank. The first shouting engine passed its tests and was turned down.
5. A section or checks in `Tests/RenderTests.cpp`: it does what it says, at nothing it leaves no trace, at 44.1 to 192 kHz it sounds the same, and what it costs.
6. The measurements in a notes file, with a line in [HISTORY](../HISTORY.md); what it promises in [ENGINES](../ENGINES.md).

## Parts every sound goes through

**Never make a constant larger that a loop of `createParameterLayout` runs to:** each step is a parameter, so all behind it move. These are `kNumModSlots`, `kGateMaxSteps`, `kNumFx`, `kNumFxParams`, `ChantVerse::kMost`, the 16 colors (`ReadingParams::kColours`) and `kBowLanes`. Leave the old loop as long as it was, and append the new ones at the very end.

| What | Where in `Source/DSP/` | What to know | Render test |
| --- | --- | --- | --- |
| Envelopes | `Envelope.h` | The window draws with the same formulas | 18 |
| LFO, matrix | `Modulation.h` | Both lists are full ([choice-lists](choice-lists.md)). A new destination needs `isPerVoiceDest` and `modDestScale`, whose `default` is 0: a forgotten one does nothing without an error. A source of one note on a destination for all takes the newest note | 14 |
| Gate | `TranceGate.h` | `kGatePatterns` only fills the 16 steps when picked in the window: nothing stores its number, so patterns can be added | 11 |
| Saturation, limiter | `MasterBus.h` | The limiter looks 1.5 ms ahead; `setLatencySamples` tells VST3 and AU, the FL wrapper has no call for it | 6, 17 |
| Voices | `kNumVoices` in `JousimiesEngine.h` | 32. More of them changes who is cut off in dense songs, and the load | 5, 7, 15 |

## Trims

`AcousticStrokeTrims.h` and `ChantTrims.h` keep strokes and words equally loud. After a change to a stroke, a box, a chant or a throat:

```sh
g++ -std=c++20 -O2 -I. tools/bench/bench.cpp -o build/bench
JOUSIMIES_BENCH=build/bench python3 tools/bench/stroke_trims.py --check    # only measures, 2 to 5 minutes (needs numpy)
JOUSIMIES_BENCH=build/bench python3 tools/bench/stroke_trims.py            # REWRITES Source/DSP/AcousticStrokeTrims.h
g++ -std=c++20 -O2 -I. tools/bench/bench.cpp -o build/bench                # the bench with the new trims
JOUSIMIES_BENCH=build/bench python3 tools/bench/stroke_trims.py            # once more
```

`chant_trims.py` works the same way for `ChantTrims.h`. What a run finds comes on top of what the header holds, so the bench must be built anew in between. Without `--check` both write: every sound that uses the trims changes a little, approved ones too. So run them only after a change that was allowed to change those sounds. Then level the presets it was meant for ([presets](presets.md#level)).

## Check

```sh
python3 tools/bench/draws.py             # says nothing where all is well, exit code 0
```

Then the hashes, also with `phrases` and `keys`: nothing, or only the lines you meant to change. They hear no knob that is turned: render what you changed with the bench, off home too. The render tests of the engine (table in [ENGINES](../ENGINES.md)), then all of them. The hashes once more with `-ftrivial-auto-var-init=pattern`: the same. Load, old and new in turn ([measure](measure.md#measure-load)). After the push, Windows and Mac: they have found takes that differ there. Then the owner's ears.

## A complete answer or change also covers

- Every way to play: soft and hard, low and high, one key and a chord, repeated keys, a bend, a key let go at once, stop of the song.
- Every quality, 44.1 to 192 kHz, blocks of any length (test 39), 32 voices, the voice that is stolen.
- Cutoff at home, closed and open, and the other filter types ([ENGINES](../ENGINES.md#cutoff-and-filter-types)).
- What the matrix, pressure, Mod X and Mod Y do to it, and what they silently do not.
- The choir of 0.6.0 (`Voices.h`), string machine and players: untouched, shown by hashes.
- Load, silent and at the blow.
- Both mappings, matrix, control and dimming in the window, if a parameter came with it.
- Presets, their level, guide, release note; relatives; the owner's ears.
