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
- The whole bank: `tools/bench/load.cpp`, about twenty minutes. Its column `silent` is what an instance costs without a note; a song pays that for each instance.

## Listen to or measure one sound

`build/bench <bank> phrase "<preset>" out.wav [id=value ...]` with `PHRASE="start,length,note,velocity;..."` writes a WAV; all modes are in the header of `tools/bench/bench.cpp`. With a factory preset, switch off what is not asked about (`DRY` in `tools/bench/benchlib.py`), clear the mod matrix and set Drift to zero. The same seed draws the same people every time: judge a dozen, not one.

## A complete answer or change also covers

- All three ways of `hash_presets` (chord, `phrases`, `keys`), and the bank of an older release where old engines are concerned.
- The control you changed, turned and moved while a note sounds: bench with `id=value` and `SETAT`.
- A second build with `-ftrivial-auto-var-init=pattern`: the same hashes ([TRAPS](../TRAPS.md), T14).
- Windows and Mac round differently: GitHub's tests, not hashes.
- What was measured, on which machine, old against new, written down with the figure.
- An equal hash is no approval of something new, and a good figure is none either: the owner's ears.
