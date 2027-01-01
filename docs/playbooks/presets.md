# Presets and phrases

Read this before you touch `tools/make_presets.py`, `tools/bowshots_parts.py` or anything in `Presets/`.

## What a released preset is

Its name is in users' favorites (`Factory/<name>` in `Favourites.txt`), its place is a program number in the host (`getNumPrograms`), and its sound is in people's songs. So name, place and sound stay, British spelling in names too ([D6](../DECISIONS.md)). Edit the script, never the bank.

Released so far: the first 1,275. The 64 Cinematic Hits behind them come with 1.4.0; the eight approved cries among them are fixed already, and all are as soon as it is out.

## Add a preset

1. Add its row to the group it belongs to in `tools/make_presets.py` (`VOICE_HITS`, `STRING_HITS`, `PERFORMANCE`, the choirs ...). Copy a neighbor and write what differs. An unknown id stops the script; a value out of range is clamped **without a word**. For a voice `cutoff` is unheard ([ENGINES](../ENGINES.md#cutoff-and-filter-types)). Descriptions in US English, one or two short phrases.
2. **Give it a `late` above the highest one there is** (`grep -n "late" tools/make_presets.py`; 8 is the highest in 1.4.0, so 9 next, one number for each release). The bank is sorted by `late`, then category, then name (`in_the_bank`). A row at the end of a group, without that, lands in the middle of the bank and moves the program number of every preset behind it. `build_hits` has two loops with other values (strings 7, Strike and Shout 8, voices 8), so leave those lines alone and put this before its `return presets`, with a set `NEW` of your own: `for s in presets:` / `if s.name in NEW: s.late = 9`. A new category also needs its place in `in_the_bank` and in `valuesOf` (`Source/Plugin/PresetManager.cpp`).
3. Write and level it:

   ```sh
   g++ -std=c++20 -O2 tools/preset_stats.cpp -o /tmp/preset_stats -lpthread
   python3 tools/make_presets.py Presets                                       # writes the bank, about a second
   python3 tools/make_presets.py Presets --level /tmp/preset_stats --last 1    # levels the last one; N for N new ones
   ```
4. Tests that count: `kHits` and its message in render test 41 for a new hit, and the list of short string hits in its part e for one that is short; the 291 choirs in test 30 for one that sings with the choir and is no hit; tests 35 and 37 (41 strings, 24 choirs) for one that reads its notes or has its words by color, which also needs a phrase of its own.
5. A Performance String needs its test phrase in `Tests/PerformancePhrases.h`, and test 35 expects exactly forty of them in a row: change that check knowingly.
6. Counts in `README.md`, `docs/PRESETS.md`, `docs/INSTALL.txt`, `docs/INSTALL-MAC.txt`, the release notes and the guide. `python3 tools/check_docs.py` compares the first four with the bank.
7. The owner listens. Expect rounds.

**Check:** `git diff --stat Presets` shows additions only, and `git diff tools/preset_trims.json` one line for each new preset. The last names in `grep '<JousimiesPreset' Presets/Factory.jbank | tail` are the new ones. `hash_presets` is unchanged for all older ones ([measure](measure.md)). Render tests 16, 25 and 41 pass. Tried on 2026-12-31: with `late` 9 a new hit, of strings or of voices, stands behind the 1,339 and nothing else changes; without it, a voice was the 1,299th.

What the script does on its own: `bring_alive` gives every choir and chant that qualifies Alive and Detail; `give_phrases` gives a preset the phrase written for it; `make_anew` changes the forty of `ANEW`. So a preset may not sound as its row reads.

## Level

`make_presets.py Presets` alone writes the bank with the trims as they are, and is safe: today it gives the same file. The folder is a must, and it is overwritten without asking.

| With `--level TOOL` | Levels |
| --- | --- |
| nothing more | **the whole bank.** Any preset more than 0.3 dB off gets another trim, released ones too, and a trim is part of the sound (render test 25). Do not |
| `--only "Acoustic Strings"` | one category, released ones too |
| `--last N` | the last N of the bank. For new presets |
| `--alive` | the choirs and chants that `bring_alive` changes |

The aim is -20 dB in the loudest 0.2 s. `Tests/PresetStats.h` plays a chord of four keys; a chant several times; a hit as one hard key, six times, and a cry an octave higher.

It measures through `/tmp/jousimies_preset_stats.csv`: never run two at once. `--list FILE` and `--meta FILE` only write lists.

**Change, rename or move one that is out:** [released-presets](released-presets.md).

## Add a Bowshots phrase

1. Append it at the **end** of `tools/bowshots_parts.py` with `players (...)` or `singers (...)`: a phrase is stored by its number. The notation is explained at the top of that file. A bar line `|` is checked against the count.
2. `python3 tools/make_bowshots.py`, then `python3 tools/make_presets.py Presets`. Each takes about a second.
3. The second step ties the phrase to the preset it names as its sound, with Bowshots off. Where two phrases name one preset the first wins, so appending cannot take a released preset's phrase away. **But naming a preset that has none adds settings to it**, a released one too. And it must be a sound that reads its notes or has its words by color: test 37 fails for any other.
4. Automation (`auto=`) only where the phrase gains from it ([D16](../DECISIONS.md)); test 38 allows it in one phrase of fifty. Played, not read out: leave `as_written` alone.
5. Limits: under 512 notes in one pass, Flair included (`kBowMost`), 4,096 phrases (`kBowPhraseSlots`). Notes stay on the piano in every key (test 12b).
6. The number of phrases in `README.md`, the release notes and the guide.

**Never replace, reorder or rewrite a released phrase.**

**Check:** `git diff Source/DSP/BowshotsLibraryData.h` shows additions at the end of its lists and a new count, nothing else. Render tests 12, 12b, 37 and 38 pass. Tried on 2026-12-31: the new phrase is number 1,273 and the bank is unchanged.

## A complete answer or change also covers

- Name free (the script stops at a taken one), short enough for the Browser, no brand; category, genre and character that exist already.
- Alive, Detail, a phrase and the level may be added by the script: read the row in the bank, not in the script.
- Every older preset unchanged, shown by `git diff` and the hashes.
- Soft and hard, low and high, one key and a chord; load, for a hit at the blow.
- Test counts, `README.md`, `docs/PRESETS.md`, both INSTALL texts, guide, release note, website text.
- The owner's ears, before it is released: afterward it stays as it is.
