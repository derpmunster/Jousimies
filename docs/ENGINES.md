# What each engine promises

One section for each part that makes sound: where it is, what must stay, how it is measured, where the notes are. Read only the section of the part you change, after the [sound playbook](playbooks/sound.md). "Leaves no trace at nothing" means: not one sample is different, proven with `hash_presets`. Test numbers are sections of `Tests/RenderTests.cpp`.

| Part | Switched on by | Tests |
| --- | --- | --- |
| [String machine and classic choir](#string-machine-and-classic-choir) | the default | 1 to 19 |
| [Players](#players-the-acoustic-engine) | `stringEngine` 1 | 21 to 29, 39 |
| [Bowed string](#bowed-string) | `acAlive` above nothing | 35 |
| [Intelligent strings](#intelligent-strings) | `acIntelligent` | 34, MIDI 7 |
| [Performance Strings](#performance-strings) | presets | 35 |
| [Singers](#singers) | `choirEngine` 1 | 20, 30, 36 |
| [Chants](#chants) | `voiceChant` | 31, 32, MIDI 2 to 4 |
| [Cries](#cries) | `voiceCry` | 41 |
| [Hits](#hits) | `hitChord`, `hitOneShot`, `hitTail` | 41 |
| [Cutoff and filter types](#cutoff-and-filter-types) | always | 40, MIDI 12 |
| [Bowshots](#bowshots) | `bowOn` | 12, 12b, 37, 38, MIDI 10 |

## String machine and classic choir

`EngineA.h`, `Ensemble.h`, `StringBody.h`, `Formant.h`, `Granular.h`. The sound of 900 presets, 943 with those of 0.6.0 that do not sing with the new choir: they stay value for value (test 25, which compares stored values: that the engine still plays them alike, only `hash_presets` shows). Test 33 watches what every instance costs all the time.

## Players (the Acoustic engine)

`Source/DSP/Acoustic.h` in place of the string machine. Notes: [V06_ACOUSTIC_NOTES](V06_ACOUSTIC_NOTES.md), with "Before changing it".

- **Approved, must render as they were:** Strings Even; Solo 0; Section and Stage at nothing; Low strings Smooth; Legato off; Soft starts at nothing; each of the three violins. `tools/bench/compare.py` proves it note for note.
- **Chance:** every kind has a generator of its own. One more draw from an old one changes who plays on every note after it.
- **A held note is played ahead** (`AcousticNote::render`): slow movements are worked out once for `kSpan` control blocks, two in the first `kQuick` seconds, after key up and along an ornament of the pitch. Chance is still drawn once per control block, in the old order, before the players are worked out. Keep it so, or every held sound becomes another take. Short strokes, marcato and the bowed string are played block by block. Test 39 plays hosts' blocks of any length. Why: "A held note is played ahead" in [V10_STRING_NOTES](V10_STRING_NOTES.md).
- **Section and Stage** (`AcousticSection.h`): up to 16 players behind those of a held note, desks and a room. Neither leaves a trace at nothing.
- **Legato** (`acLegato`; `noteBefore`, `goOnFrom`): a desk joins the held notes of a tune, each note color a part of its own. One to three soloists play the same samples with it on or off (test 29).
- **Soft starts** (`acSoftStarts`, `acousticSwellsIn`): no trace at nothing, nor for a key at 80 % or harder (test 29).
- **Short strokes** (`AcousticStrokes.h`): the string, the hand and the box, with Length and Knock. Every note equally loud by `AcousticStrokeTrims.h`, which is generated: [trims](playbooks/sound.md#trims).
- **Frills** (`AcousticFrill`) run in seconds, not in time with the song. `acFallAfter` ("Hold") is how long a Fall keeps its pitch after key up, `acFrillSpeed` ("Speed") half to twice as fast. At nothing and in the middle no trace.
- **Wooden bodies** (`acBody`, `kBodyFit`) are fitted to recorded instruments: change them by measurement only.

## Bowed string

`Source/DSP/BowedString.h`, four strings worked out at once (`Four.h`): the wave of a player when `acAlive` is above nothing. Its constants hang together: after a change run test 35, which tries every key, place and sample rate. Four Performance Strings use it and have the owner's yes as they are: All-Round Chamber Strings, Soul Section Slides, Disco Stabs, Felt Quiet Quartet. It is the dearest wave: about 15 % of a core for eight keys of the quartet.

## Intelligent strings

`Source/DSP/AcousticReading.h` holds the decision logic and every constant: stroke by length, velocity and note color, slurs and bows, frills, intonation in cents. It knows nothing of the string model, so another engine can be read the same way. `joinLine` in `JousimiesEngine.h` joins the notes of a color; `AcousticScore.h` holds the phrases that To piano roll writes. Notes: [V10_STRING_NOTES](V10_STRING_NOTES.md), with what is missing and not faked.

- The color is FL Studio's note color, elsewhere the MIDI channel. MPE rests meanwhile, and wheel and expression belong to the channel.
- Off, no trace. At Human 0 the rules are played as written; above it no two notes of a player are alike, from a generator of its own.
- **An entry is as loud as its notes are drawn.** No rule softens a part that comes in ([D14](DECISIONS.md)).
- New strokes only at the end of `StrokeLane` (32 places), new ways of playing short notes at the end of `ShortPlays` (16 places).

## Performance Strings

Forty sounds that read their notes, each made for one job (`PERFORMANCE` in `tools/make_presets.py`): at most three colors besides the first, and every other color plays as the first. What a sound settles about Auto: `acAutoShort`, `acAutoLengths`, `acAutoTremolo`, `acPlainAt` (`ReadingParams`). Test 35 expects exactly forty, at places 1,235 to 1,274.

- Each has a phrase at the tempo of its job in `Tests/PerformancePhrases.h`. `tools/bench/phrases.cpp` renders and measures them; a new sound needs its phrase there.
- New phrases are played by `perform` (who leads, shape, time taken together, desks a few milliseconds apart) and checked with `tools/bench/played.py`, which plays them part by part and lists what is covered, late or out of balance. Phrases of approved sounds keep `asPlayed`, so that they render as approved.
- One piece is played as four recorded players played it (`Tests/PerformancePlayed.h`), and `bowArm` gives held notes the course measured there. The recording is measured and never heard.
- In a section, Legato glide over 75 % means its slides (`Source/DSP/AcousticReading.h:kSlidesFrom`).

## Singers

- **`Source/DSP/Voices.h` is the choir of songs up to 0.6.0. It must play them sample for sample:** `hash_presets` on the bank of tag `v0.6.0` proves it.
- **Which of the two sings** (`singsAsChoir` in `JousimiesEngine.h`): the newer one with `voiceModel` 1, a chant, a cry, or Section, Stage or Nose above nothing. Older songs lack `voiceModel` and get its default, 0. The lamp Voices sets it to 1 when it is switched on (with Section 8 and Stage 90 % if both were at nothing), unless this sound's singers were switched off by hand just before: then they come back as they were. Eleven factory presets lack it and sing with `Voices.h`: the vocoder, robot, talking and speaking choirs of Choirs, and Stratos Mouth Choir.
- `Source/DSP/VoicesChoir.h` is the choir since 0.7.0. It includes `Voices.h`, so a change there can reach both: four kinds of voices, up to 16 more singers a note, places on a stage (`StagePlaces.h`, shared with the strings), a nose, solo lines on one breath. The choirs approved for 0.7.0 keep rendering as they were. Notes: [V07_CHOIR_NOTES](V07_CHOIR_NOTES.md).
- **The throats are fitted to recorded singers: change them by measurement only.** Moving a formant by ear or eye was tried and moved it away.
- A chant sung by one to three on a note has air under the voice (`kBlows`), fitted overtone by overtone. Four or more have none of it and keep every sample.
- `ChantLife.h`: what no two notes of a singer have in common (`voiceAlive`, `voiceVibSpeed`, `voiceVibBuild`, `voiceDetail`). At nothing, and speed at 1, no trace. It also shuts the mouth of a lone singer at a D, B or G, and keeps a quick run on one vowel (test 36). Measured with `tools/bench/singers/`. `bring_alive` in `tools/make_presets.py` says which presets have it; the nine in `HEARD_ALIVE` are approved as they are.
- To measure the engine with a factory preset, clear the mod matrix and set Drift to zero first, or the string machine is taken for noise. All presets of Choirs and Chants have `choirEngine` 1.

## Chants

101 of them in `Source/DSP/Chants.h`: 48 Latin words, 48 Elvish (a language of our own), five held vowels, each with what the mouth does and when (`ChantPlan`). Notes: [V08_CHANT_NOTES](V08_CHANT_NOTES.md).

- `ChantDirections.h`: stress, pace and color of every word. `ChantMouth.h`: lungs, throat, tongue, lips and nose as pipes; its shapes are generated: seven throats fitted to professionals, three between each and the next. `ChantSingers.h`: seven voice types, equally loud, and the registers. `ChantRobot.h`: the machine that says the same words, the same every time.
- New chants, paces, key modes and ways of choosing (`WordsBy`) only at the end of their lists, **which are full** ([choice-lists](playbooks/choice-lists.md)).
- `ChantTrims.h` keeps them equally loud and is generated: [trims](playbooks/sound.md#trims). A new chant needs a row first (`--new`), or nothing builds.
- **Words by note color:** a sound has sixteen words in numbered places (`ChantVerse`). Which of them a note sings is settled in turn, by its color, or by sixteen low keys. `ChantTurns` and `settleLines` in `JousimiesEngine.h` keep every color a part of its own. `ChantScore.h` holds the four bars that To piano roll writes.

## Cries

`Source/DSP/Cries.h`: voices that belt, scream, growl, shriek and gasp on the note of the key. Notes, and how they are judged: [V15_CRIES_NOTES](V15_CRIES_NOTES.md). Read "What the tests had missed" before you touch a figure.

- **Eight are approved and keep every sample** (people in brackets): Leading Man Belt (3), Hero's Call (3), Trailer Crowd Hit (12), Strike Hah (3), Raid Horde (16), Startled Gasp (1), Lone Woman Cries (2), Death Growl (6). Test 41 holds level and peak of Strike Hah, Leading Man Belt and Lone Woman Cries, none of them a crowd; `hash_presets` with the word `keys` is the proof for all.
- **The others:** seven were sent back and reworked ([STATUS](STATUS.md), Q1). On the remaining 26 no word of the owner is written down: neither approved nor turned down. All are fixed once 1.4.0 is out.
- **Grit** tears a voice. **Fierce** (`bite` in the code) makes it angrier, never torn. **Steady** holds the pitch and gives the vibrato to the loudness. **Diction** speaks the start of the word. No trace at nothing.
- No noise is added beside a voice (heard as hiss), no steady tone under it (heard as a drone), and no preset of theirs has an instrument under it (owner: "remove from all"; test 41). Strike and Shout is one of the string hits and keeps its strings.
- Figures (`set`) are settled against many recorded people together, men and women apart, belts and growls apart from the rest. Change them only by measurement against many people (`tools/bench/cries/`), then by the owner's ear.
- What the owner calls **granular** is the whole voice trembling 16 to 128 times a second, or overtones above 5 kHz that are louder than anybody's and the same at every swing.
- Where strings strike a chord with them, up to four people are one voice that sings the key alone (`CryNote::kTakes`, `strikeKey`).

## Hits

`Source/DSP/Hits.h`: a chord on a key, one shot, tail, on the tab Hits for every sound. Keys struck within 60 ms are one blow: the first has all its players, the others share (`strikeKey`, `shareChairs`). One key at a time is what it was. Tail sets loudness, length and treble of its hall together (`HitHall`); hosts are told a fixed 8 seconds (`getTailLengthSeconds`), whatever it is at. New chords only at the end of `HitChord`, a full list. Measure load with `blow`, never `cpu`. Notes: [V14_HITS_NOTES](V14_HITS_NOTES.md).

## Cutoff and filter types

`Source/DSP/ToneFilter.h` (`filterType`; Low-pass 24 dB is the ladder as it was). Notes: [V13_FILTER_NOTES](V13_FILTER_NOTES.md). Rendered 2026-12-31:

| | A low-pass, with Cutoff | Resonance, envelope, key follow, velocity |
| --- | --- | --- |
| String machine, and the grains cut from it | filters always, never below the note | always heard |
| Classic choir | a gentle low-pass that follows Cutoff | all but Resonance |
| Players alone | how bright the bow may get; no home; both low-passes alike | all but Resonance |
| Players beside the machine or singers | the same; below home they keep their lowest overtones and are lifted (`Source/DSP/PerNoteVoice.h:kStaysHeard`; test 40 d) | all but Resonance |
| Singers of both choirs, chants, robot, cries | **rests at home.** Below it closes to 40 Hz, above it the top comes up, 9 dB at most | only below home, the last three fully an octave down |

Band-pass, high-pass and notch work on all of them, without a home.

**Home** (`cutoffHome`) is where the loaded preset has Cutoff: a property of project and preset file, never a parameter. Without it the stored Cutoff counts, so every preset stores one. Reason: [D18](DECISIONS.md).

- Pressure, Mod X, matrix and Bowshots lanes move no singer's filter at home. Choir and chants sing louder for it; cries ignore it, so the mod wheel of 40 presets is silent.
- `cutoff` in a singing preset's row only moves its home, unheard. Darker voices: Effort or the EQ.
- `hash_presets` plays at home. After a change here: bench with `cutoff=300 cutoffHome=12000`, and test 40.

## Bowshots

`Source/DSP/Bowshots.h` (player), `BowshotsLibrary.h` (what a phrase is), `BowshotsMidi.h`. Notes: [V11_BOWSHOTS_NOTES](V11_BOWSHOTS_NOTES.md).

- **On, a held key plays the phrase** (Hold keeps it). **Off, keys play the synth.** Play, Pause and Stop live only on the Bowshots page and try a phrase without a key.
- **When the song stops, the player stops,** whatever plays it, and only a key or Play starts it again (owner, 2026-12-28; `songStopped`; MIDI test 10, FL host test 5s).
- The first 1,200 phrases play as they did, sample for sample. The last 73 are written in parts for players and singers (`bowInParts`): every note has a color and a length; slurs hold at any Length and Swing; Flair varies the leading part only (test 37).
- Notes in parts are played, not read out (`BowTouch`, `Source/DSP/BowshotsLibrary.h:bowArmAt`): a few milliseconds off the grid, held notes that swell. `as_written=True` keeps a phrase that was approved without it.
- **Automation** (`BowLane`, `bowLaneAt`): up to four lanes move the sound while a phrase plays. Only where it makes sense; sounds must be great without (owner). New targets, shapes and times at the end of their lists, which are full. Without lanes no trace (test 38).
