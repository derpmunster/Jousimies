# Measuring: same sound, load, single sounds

Read this after any change to `Source/DSP/`, the presets or their tools. The traps of measuring, one by one, are in [tools/bench/README.md](../../tools/bench/README.md): read it before you believe a figure.

## Prove that sounds are unchanged

`hash_presets` prints a hash of all samples for each preset. Same lines, same sound.

```sh
git worktree add /tmp/before HEAD        # HEAD only while your change is not committed; else the commit before it, or v1.3.0
mkdir -p build
g++ -std=c++20 -O2 -I/tmp/before tools/bench/hash_presets.cpp -o build/hash_before -lpthread
g++ -std=c++20 -O2 -I. tools/bench/hash_presets.cpp -o build/hash_after -lpthread
build/hash_before /tmp/before/Presets/Factory.jbank > /tmp/before.txt      # 2 to 5 minutes
build/hash_after Presets/Factory.jbank > /tmp/after.txt
diff /tmp/before.txt /tmp/after.txt      # nothing, or only lines with > at the end for new presets
git worktree remove --force /tmp/before
```

- It plays one chord. Add the word `phrases` after the bank to play each preset's Bowshots phrase, and `keys` for one key after the other. **Hits need `keys`:** keys struck together share their players.
- Older songs: the bank of another release goes in place of the file, for instance `git show v0.6.0:Presets/Factory.jbank > /tmp/old.jbank`, played by both.
- Compare on one machine with one compiler: other ones round differently.
- **What it cannot see:** anything but these notes, at 48 kHz, with every knob where the preset has it. No turned Cutoff, no pressure or slide, no change of a setting while a note sounds, no saved songs, no automation, not the window or the wrappers: it goes through `Tests/PresetLoader.h`, not through the plugin.
- For what a preset leaves out the loader takes the default of the engine's structs. Ten differ from the plugin's (Sub Level, Resonance, Key Track, Filter Env and Attack, Velocity, Ensemble Rate, AT > Cutoff and Vibrato, Slide > Cutoff), but every factory preset stores those ten. LFO rate and division differ too, and no preset uses an LFO without storing them. So factory presets are right here; a bare preset of your own is not. Compared on 2026-12-31 for 133 parameters.
- Where lines differ, `tools/bench/diff_presets.cpp` says by how many dB; its header has the commands. For players note for note: `tools/bench/compare.py`.

A change that was meant to alter approved sounds needs the owner's ears, however small it is.

## Measure load

```sh
g++ -std=c++20 -O2 -I. tools/bench/bench.cpp -o build/bench
build/bench Presets/Factory.jbank cpu "Felt Quiet Quartet" /tmp/x.wav         # held notes
build/bench Presets/Factory.jbank blow "Last Chord" /tmp/x.wav                # hits, half a second at a time
```

- **Hits with `blow`, never with `cpu`:** `cpu` averages ten seconds, most of them silent.
- Aims at the blow of a hit: 15 % of a core for one key, 35 % for four.
- One thread, best of several runs, old and new in turn. A busy machine reads half as much again.
- Denormal numbers must be off, as in the plugin. These modes and `load.cpp` do that; the render tests and `hash_presets` leave them on.
- The whole bank: `tools/bench/load.cpp`, about twenty minutes. Its column `silent` is what an instance costs without a note, and a song pays that for each instance: 0.9 to 2.5 % in five presets on 2026-12-31.
- `blow` stops after two seconds: give a hit that strikes later a longer `SECS`.
- These `g++` lines do not read `CMakeLists.txt`: a compiler flag set there is not measured ([build](build.md#compiler-flags)).

**What is known:** held notes are cheap but for the bowed string (15 % for eight keys of Felt Quiet Quartet); hits are dear at the blow (up to 27 % for one key); crying voices 1 to 5 %, crowds up to 11. **Already done:** held notes played ahead ([D15](../DECISIONS.md)), keys within 60 ms are one blow ([D21](../DECISIONS.md)), four strings worked out at once (`Four.h`). Vaskikas has two more helpers there, for tables of small numbers (`53ff21a`). Resting a silent instance was rejected, since the effects would then give other samples. **Cheaper only counts if every hash stays;** fewer players or a coarser figure changes approved sounds and needs the owner's yes. Notes: [V14_HITS_NOTES](../V14_HITS_NOTES.md) and "A held note is played ahead" in [V10_STRING_NOTES](../V10_STRING_NOTES.md).

## Load limits in the render tests

Figures of GitHub's run of `77efc60`, Windows / Mac. They move from run to run.

| Test | Measured | Against | Now | Limit |
| --- | --- | --- | --- | --- |
| 7, 15, 21, 33 | 16 voices; everything on; 8 notes of 4 players; a silent instance | one core | 4 / 4, 5 / 8, 5 / 6, 0.7 / 0.6 % | 15, 20, 15, 5 % |
| 21 | 8 notes of 4 players | **string machine** | 2.2 / 2.1 | 2.9 |
| 29, 30 | 16 more players; 16 more singers | **string machine** | 3.3 / 3.0; 3.2 / 3.1 | 5 |
| 26, 27 | short strokes; tremolo | **held notes of the players** | 1.6 / 1.4; 1.7 / 1.7 | 1.95 |
| 27 | other ornaments | the same | 1.1 / 1.1 | 1.3 |
| 30 | four singers | the choir of 0.6.0 | 0.4 / 0.3 | 1.1 |
| 31 | a chant | a held vowel | 2.3 / 1.9 | 2.6 |
| 32 | eight words | one word | 0.7 / 0.8 | 1.3 |
| 34 | notes that are read | the same, switched off | 1.1 / 1.1 | 1.3 |

Test 31 also wants the robot cheaper than the chant, test 33 silence cheaper than playing and the limiter under half of the plain way. Whoever makes the string machine cheaper moves 21, 29 and 30 together; held players, 26 and 27.

**When one fails:** run the section alone, since a busy machine is the usual cause. Then measure old and new code in turn on one machine. If the sound itself became dearer, that is the fault. If only the reference became cheaper, raise the limit by the factor the ratio rose by, no more, and write the reason into the comment, the text of the check and the commit message.

## Listen to or measure one sound

`build/bench <bank> phrase "<preset>" out.wav [id=value ...]` with `PHRASE="start,length,note,velocity;..."` writes a WAV; all modes are in the header of `tools/bench/bench.cpp`. With a factory preset, switch off what is not asked about (`DRY` in `tools/bench/benchlib.py`), clear the mod matrix and set Drift to zero. The same seed draws the same people every time: judge a dozen, not one.

## A complete answer or change also covers

- All three ways of `hash_presets` (chord, `phrases`, `keys`), and the bank of an older release where old engines are concerned.
- The control you changed, turned and moved while a note sounds: bench with `id=value` and `SETAT`.
- A second build with `-ftrivial-auto-var-init=pattern`: the same hashes ([TRAPS](../TRAPS.md), T14).
- Windows and Mac round differently: GitHub's tests, not hashes.
- What was measured, on which machine, old against new, written down with the figure.
- An equal hash is no approval of something new, and a good figure is none either: the owner's ears.
