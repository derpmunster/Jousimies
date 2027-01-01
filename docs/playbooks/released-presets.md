# Change or rename a released preset

Read this when a request touches the sound, name or place of a preset that is out. New ones: [presets](presets.md).

## Its sound

Only if the owner asks for that preset. Another row in `ANEW` needs that yes as well ([D8](../DECISIONS.md)). For one of the 943 that render test 25 holds, change the test's list and hash in the same commit. Say in the release notes that it sounds different. For new material leave it, and put a better one beside it.

A preset's sound also hangs on the code it plays through, on its phrase, and on what `bring_alive` and the trims add. To level it alone there is no flag: `--only` takes a whole category and `--last` counts from the end. Measure with `tools/preset_stats.cpp` and change its number in `tools/preset_trims.json` by hand.

## Its name or place

**A request is not yet a yes** ([CLAUDE.md](../../CLAUDE.md#rules-that-must-hold)). Say first what is lost: its star and its place among Recent, for everybody (`Factory/<name>` in both files). Songs keep their sound, since a project stores values and not the name. Offer what costs nothing: a new description, or a new preset with the better name at the end. After the second yes, to rename:

1. Its row in `tools/make_presets.py`, and every other place that knows it by name: `git grep -n "Old Name"`. Phrases (`tools/bowshots_parts.py`), lists such as `HEARD_ALIVE`, tests, bench, reel, documents. Some names are put together from words and are not found that way.
2. **`WAS_CALLED`: new name, then old name.** Without it the preset is sorted by its new name and the program numbers between move: tried with two, one went from place 1,322 to 1,298, the other from 1,100 to 1,080.
3. **Its key in `tools/preset_trims.json`.** Levels are kept by name. A renamed preset gets 0 instead, **without a word**: 3.25 dB too quiet in the first of the two.
4. Code that finds the old name in `Favourites.txt` and `Recent.txt`: there is none yet (STATUS, Q2).
5. `python3 tools/make_presets.py Presets`: `git diff Presets/Factory.jbank` shows the name and nothing else, `hash_presets` the same sum.

**Another place, or taking one out,** has no safe recipe: every preset behind it gets another program number, and its users lose it.

## A complete answer or change also covers

- What is lost, said before anything is done, and the way that loses nothing.
- Both text files of the user, program numbers in VST3 and Audio Unit hosts, songs (untouched).
- Trim, phrase, `WAS_CALLED`, tests that play it by name (25, 35, 41), reel, guide, website text, release notes.
- Hashes of all others unchanged; the owner's ears if the sound moved.
