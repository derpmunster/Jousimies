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

1. A new model in a header of its own, off by default, chosen by a parameter at the end ([parameters](parameters.md)). It never replaces the old one ([D2](../DECISIONS.md)).
2. A new entry of a list goes to the end of it. Has the list spare places? `StrokeLane` and `ShortPlays` have; chants, articulations, frills, cries and chords have not, and one more shifts old automation ([lists](parameters.md#add-a-choice-to-a-list)).
3. **A new chant,** besides its row in `kChants` (`Source/DSP/Chants.h`) needs its directions in `ChantDirections.h` and a row of noughts in `ChantTrims.h`: `python3 tools/bench/chant_trims.py --new`, or nothing builds. Then the trims below.
4. Sound examples to the owner before it enters the bank. The first shouting engine passed its tests and was turned down.
5. A section or checks in `Tests/RenderTests.cpp`: it does what it says, at nothing it leaves no trace, at 44.1 to 192 kHz it sounds the same, and what it costs.
6. The measurements in a notes file, with a line in [HISTORY](../HISTORY.md); what it promises in [ENGINES](../ENGINES.md).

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

Then the hashes: nothing, or only the lines you meant to change. The render tests of the engine (table in [ENGINES](../ENGINES.md)), then all of them. The hashes once more with `-ftrivial-auto-var-init=pattern`: the same. Load, old and new in turn ([measure](measure.md#measure-load)). After the push, Windows and Mac: they have found takes that differ there. Then the owner's ears.
