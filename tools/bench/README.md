# The test bench

Small programs that play the engine without a host and measure what comes out. They answer the
questions a pass or fail in `Tests/` cannot: is this change audible, where does a hiss sit, which
two presets sound alike, what does a note cost. Nothing here ships with the plugin.

```sh
# from the root of the repository; Python needs numpy, nothing else
g++ -std=c++20 -O2 -I. tools/bench/bench.cpp -o build/bench
g++ -std=c++20 -O2 -I. tools/bench/hash_presets.cpp -o build/hash_presets -lpthread
g++ -std=c++20 -O2 -I. tools/bench/load.cpp -o build/load -lpthread
```

| | |
|---|---|
| `bench.cpp` | Plays notes through a factory preset with any control changed (a WAV), or prints levels along the keyboard, or the load (`cpu` of held notes, `blow` of a hit, half a second at a time). The scripts below all go through it. |
| `benchlib.py` | What they share: `play()`, `DRY` (everything after the strings off), `ACOUSTIC` and `CHOIR` (their controls in the middle), `CHANTS`, spectrum, loudness, noise under a tone. |
| `hash_presets.cpp` | One hash for each preset of a bank. Equal before and after a change: not one sample is different. |
| `draws.py` | Expressions that draw two random numbers from one generator: their order is the compiler's, and Windows plays another take than this machine. Says nothing where all is well: run it after a change to an engine. |
| `diff_presets.cpp` | Two engines, preset by preset: how far apart they are, in dB, where the hashes differ. |
| `compare.py` | Two benches, old and new, note for note: the same samples, a rounding, or a real difference. |
| `noise.py` | The hiss of the bow under one steady player, for every instrument. |
| `evenness.py` | How even each instrument is along its range, for every way of playing. |
| `stroke_trims.py` | Evens out the notes of the short strokes: measures every second note and writes `Source/DSP/AcousticStrokeTrims.h`. |
| `chant_trims.py` | Makes the chants equally loud: sings all 101 by one singer and by a group along the keyboard and writes `Source/DSP/ChantTrims.h`. `--check` only says how far they are apart, `--new` adds a row for each word that has none. |
| `chant_shapes.py` | The throats of the chants: seven kinds of voices as fitted to recorded professionals, and what lies between them. Writes `Source/DSP/ChantShapes.h`. |
| `cost.py` | What eight notes cost next to the string machine. |
| `load.cpp` | What every preset of a bank costs the processor, played as the plugin plays it: before a note, with eight keys held, with the same keys struck twice a second, and in its costliest block. Says if a preset ever makes the engine start itself clean. |
| `likeness.py` | The pairs of Acoustic Strings presets that sound most alike. `--short` for short bows and plucks, `--choirs` for the choirs of the Voices engine that hold their notes (`--last 30`: only pairs with one of the last thirty of the bank). |
| `weakest.py` | The weakest of the first 900 presets, those of the string machine without the choirs and the Bowshots phrases: uneven in loudness along the keyboard, thin, or too much like another one, each against the others of its recipe. `--bank FILE` measures another bank, `--keep FILE` remembers what was played, `--names FILE` prints the figures of those presets. |
| `cries/` | The voices that cry out (`Source/DSP/Cries.h`) against recorded people: `measure.py` the figures of a held note, `near.py` how often a program tells ours from theirs (belts), `rough.py` the same for torn voices, `gate.py` tuning and clicks, `cry.cpp` plays them. `docs/V15_CRIES_NOTES.md` has the limits. |
| `scores/players/` | A piece as recorded players played it: where every note of the score begins and ends on a player's own track, how loud it is, and the dynamics line that makes the plugin's part as loud as the player (`docs/V10_STRING_NOTES.md`). Writes `Tests/PerformancePlayed.h`. `shifts.py` measures the slides between the written notes of one player. |
| `backing.py` | Drums, bass and keys computed around a rendered string part, to judge its loudness in a mix. `python3 -I tools/bench/backing.py strings.wav out.wav [dB]` |
| `as_played.py` | Every Acoustic Strings preset in the kind of phrase it is made for: loudness, peaks, brightness, tail. |
| `window.cpp`, `build_window.py` | Uses the plugin's window without a screen: any preset and notes, real clicks, drags and typing; takes pictures of it, menus and tool tips included, and says what drawing it costs. (The mouse needs an X server, `Xvfb` for instance: without one the pictures come out, but no click does anything.) |
| `contrast.py`, `contrast_scene.py` | Whether every word can be read: the first works the colors of the looks Dark and Light out, the second measures the words of the Scene on pictures of the window, those on the pad with its lights in nine places. |
| `random_user.py` | Hundreds of random clicks, drags, keys and automation moves in that window: does it ever crash or hang? |

`JOUSIMIES_BENCH` names the bench the scripts use, if it is not `build/bench`.

## Proving that a change keeps the sounds

```sh
git worktree add /tmp/before HEAD                       # the engine before the change
g++ -std=c++20 -O2 -I/tmp/before tools/bench/hash_presets.cpp -o build/hash_before -lpthread
build/hash_before Presets/Factory.jbank > /tmp/before.txt
build/hash_presets Presets/Factory.jbank > /tmp/after.txt
diff /tmp/before.txt /tmp/after.txt                     # nothing: every preset is the same, sample for sample
git worktree remove /tmp/before
```

Where it does print something, build `bench.cpp` the same two ways and let `compare.py` say how
large the difference is.

## Measuring without fooling yourself

Each of these has given a wrong answer once.

- **Switch off what is not asked about.** Factory presets have the EQ and the compressor on, a mod
  matrix, and drift. Drift alone looks like noise beside every overtone. `DRY` takes care of it.
- **Read noise over the whole gap between two overtones.** Masking a fixed width around each
  overtone hides most of the gap on a low note and reads up to 10 dB too little. And read one
  channel at a time: a sum to mono cancels part of it.
- **A new engine gives every note the same players.** The same seed draws the same people, so
  "every key is 0.6 dB louder" can be one draw repeated. Play many notes in one engine
  (`evenness.py` does).
- **When the pitch moves, measure bands and not frequencies.** A firm bow flattens the note, and a
  vibrato moves every overtone: energy at a fixed frequency then falls without anything getting
  softer.
- **For a slide of more than two semitones, find the pitch by autocorrelation.** Trackers that
  follow a phase lose it.
- **Make the level window longer than the wave.** 4 ms on a low note shows the wave itself.
- **A low pluck starts with the box, not the string.** For the first tenths of a second its thump
  rings at a pitch of its own, so read the tuning later.
- **Turns of the bow are easier to ask for than to hear.** Vibrato and Movement hide them in the
  level; `getPlayers()` says where every bow is.
- **A bench always sings with the same people.** The singers are drawn from a seed, too: what one
  soloist does with a word says little about the next. Judge the unrest of a pitch, a vibrato or a
  resonance on a dozen of them (another index in `prepare`, another group in `seat`).
- **A distance is not a difference.** `weakest.py` and `likeness.py` once put a preset far from its twin for an echo 26 dB
  under the note, which nobody hears. Before two presets are said to have parted, play a held chord and a short note
  through both and compare them plainly: the colour of the chord in thirds of an octave, the level over time, the width.
- **A note alone is not a line.** A preset with a compressor of its own lets the start of a loud note through before it
  closes. Single notes of one pizzicato lay 13.5 dB apart along the keyboard, the same notes in a quick line 8.5 dB.
  `weakest.py` plays single notes, and only the C's: a hump between two of them goes unseen.
- **Load on a busy machine.** One run swings by a point or two. Play old and new in turn, a dozen rounds, and take the
  least of each.
- **A held voice, overtone by overtone.** Follow the pitch, read the level of every overtone at its own
  frequency, and take away what all of them do together and what the pitch does to them. What is left is how
  far each of them wanders by itself: 1.1 to 1.2 dB with a vibrato in recorded singers, half of that in a
  voice that stands nowhere. The floor of the chants (`ChantFloor`) and the vibrato of their singers were set by this.
- **How abrupt a syllable is.** Third octaves every 2 ms, the change in 10 ms, the mean over all bands: 6 to 8 dB
  where a recorded choir goes from vowel to vowel, 11 across a K and T. The rooms of recordings fill the gap
  before a T or K, so compare the gaps themselves with care.
- **Load is a ratio.** A busy computer moves every figure by a fifth. Compare two things in the same
  run, in turns, and read the last column of `cost.py`.
- **The plugin plays with denormal numbers off, and a program of your own does not.** A host gets the engine inside
  `juce::ScopedNoDenormals`. Without it a tail that has died away is counted on with numbers far too small to hear, and
  every one of them costs the processor many times a normal one: a string preset read 43 to 50 % of a core twenty seconds
  after its last note where the plugin needs 2, one pizzicato preset 49 % where it needs 5, and eight held notes of a
  costly preset 21 % where it needs 12. `load.cpp` and the `cpu` mode of `bench.cpp` switch them off
  (`Tests/DenormalsOff.h`; `DENORMALS=1` leaves them on). `hash_presets.cpp` and the load checks in `Tests/` leave them
  on: the samples are compared the strict way, and the limits there are kept the dear way. Render test 33 plays both
  ways and finds the same samples wherever there is something to hear.
- **One thread for a figure.** Three measuring threads on four logical cores read a third to nine tenths too much, the
  costly presets most, and a busy minute reads half as much again whatever runs. For a figure play alone, old and new in
  turn, and take the least of several goes; more threads are good for an order only.
- **What an instance costs before a note.** The effects, the limiter, the string body and the grains run whether a key
  is down or not: 1.4 to 1.6 % of a core here, where eight held notes of a string machine preset cost 3.4. A song with
  twenty instances pays that twenty times, so it is worth a look after every change to something that always runs
  (`load.cpp`, the column `silent`).
