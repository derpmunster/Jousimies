# Towards 0.4.0

> **Read this first.** Old notes (0.3.9 to 0.7.1), in the order in which things were built. What holds now: [ENGINES.md](ENGINES.md).

0.4.0 is built from the owner's test notes on 0.3.1 (sound, features, window). It comes in three steps.
Each step is a Windows build to try.

| Step | Contents | Status |
|---|---|---|
| 0.3.9 | Engine and fixes | done |
| 0.4.0 | Bigger window, drawn envelopes, Strings panel, new fonts, preset browser, voicing pass, 900 presets, 1,200 Bowshots sequences | done |

## 0.3.9: what changed, by test note

### Sound

| Test note | What was done |
|---|---|
| Chords distort when Cutoff is low | The cause was not the filter. Every note passes through two shared saturating stages, the ensemble's wet path and the tape stage, and a chord intermodulates there: about -30 dB of rubbish under a low chord. Both stages now work with far more headroom. Measured with two tones: ensemble -66 dB, tape -60 dB (render test 17). |
| Very small sweet spot for the cutoff | A note's filter never closes below about 0.8 x its own pitch, so a low Cutoff no longer silences the top of the keyboard, and the level a dark setting loses is given back (up to 8 dB). |
| The filter envelope should cover the choir | The choir's source now runs through a 12 dB filter that follows the same cutoff and envelope, per note. |
| Vowel morph shaped by the filter or volume envelope | New: Vowel envelope (Off / Filter Env / Volume Env / Mod Env) and Env Amt in the Choir box. The formant filter is one for all notes, as in a string machine, so it follows the highest envelope among the notes that sound. |
| More vowels, a more pronounced change | Ten vowels: A E I O U plus AE, OE, Y, ER and MM (a hum). The upper formants are narrower (1.1 x the tables instead of 1.4 x), so each vowel is clearly itself. |
| Choirs are much quieter than everything else | A bank of bandpasses alone lets a note through only where a harmonic meets a formant: single notes differed by 20 dB along the keyboard. There is now a "body" under the formants that follows the first formant and the highest note. A chord is within 3 dB of the strings on every vowel, and single notes stay within about 9 dB of each other from C2 to C6 (render test 9b). |
| The ensemble phases too fast | The Rate knob now runs from 0.05 to 1.2 Hz (default 0.4), the fast shimmer slows down with it, and every preset's rate was cut to about half. |
| Drift more pronounced at max | 2 cents at the default, 12 cents at full (was 4), and at full the filter and the level wander a little too. |
| Saturation: more at both extremes | Cleaner at zero, 30 dB of drive at full (was 12), and the loudness changes by only about 2 dB over the whole knob. |
| Voice limit 32 | Done. |
| Presets with LFOs on the XY pad | The mod matrix has two new destinations, XY Ens-Gran and XY Str-Choir, and two new sources, Filter Env and Amp Env. The presets that use them come with the 900. |

### Bowshots

On: a key you hold plays the phrase in that key's chord, and letting go stops it (Hold keeps it going
until the next chord or Stop). Off: keys play the synth as usual. Play / Pause / Stop are only on the
BOWSHOTS page and try a phrase out without a key, whether Bowshots is on or off: in the last chord you
played, the chosen key, or A. A key pressed while paused plays at once, so the synth is never left
paused and silent.

### FX

- Distortion: Level (-24 to +12 dB), so drive need not mean volume.
- Chorus: Noise (the hiss of bucket-brigade chips) and a noise gate that shuts it when the sound stops.
- EQ: six bells instead of two. Double-click empty space adds one, double-click or right-click removes it.
  The knobs under the picture belong to the selected point; the value shows while you drag.
- Compressor: the box names the style in use, or Custom.

These live in `Source/DSP/FxExtras.h`, called from the suite through a small hook, so `FxSuite.h` can
still be regenerated from TapparSAW.

### FL Studio

- Right-click on any control: FL's own menu for that parameter (Edit events, Create automation clip,
  Link to controller ...), then Reset to default. VST3 hosts that offer a menu get theirs.
- "The synth went completely quiet until I reloaded it": 6,000 rounds of random notes, slides and
  parameter moves through the FL plugin never reproduced it (the last 1,500 ran with the new
  counters: the engine never had to restart itself). One cause was Bowshots being on and waiting for Play, which the new Bowshots rule
  removes. Looking for others turned up a way the engine could go quiet for good: one sample that is
  not a number, anywhere before the limiter, stays in the delays and filters, and the limiter turns
  it into plain silence, so the output looked healthy while nothing could be heard until a reload.
  Nothing was found that produces such a sample, but the engine now checks its buses along the way
  (after the voices, after the layers, after the effects, after the limiter) and starts clean within
  one control block if it ever sees one (render test 6b puts one in on purpose). The FL plugin also
  takes back a note slot that FL never lets go of (with all 128 lost, no note could start), and a
  late "kill" from FL can no longer end a newer note that reuses the slot.
- The long-session test is automatic now: the stand-in FL host plays ten minutes of chords, slides,
  parameter moves and Bowshots through the FL plugin in about half a minute and checks that nothing
  hangs, goes quiet, blows up or piles up. It runs on every Windows build.
- Mod X and Mod Y in the piano roll: they are in the control lane at the bottom of the piano roll
  (the lane's menu > Note Mod X / Note Mod Y), not in the note properties.

### Standalone

Notes from the computer keyboard, laid out like FL Studio's typing keyboard (Z row and Q row), with
Page Up / Page Down for the octave.

### For projects made with 0.3.1

Saved projects and presets open as before: they store real values. Automation clips and controller
links store a knob's position instead, so ones made in 0.3.1 for Ensemble Rate, Vowel A / B or a mod
matrix source or destination now land on other values (the rate's range grew, and those lists got
longer). Saturation reads 0 to 12 without "dB": its range is the same, the drive behind it is not.

## Tests on 0.3.9

- Render tests: all pass (see `docs/v039_test_output.txt`). New: 9b choir level, 17 clean chords,
  and 30 Bowshots checks for the new rule.
- FL stand-in host: all pass, with the 48-note steal test for 32 voices, the new Bowshots rule, the
  host that never lets go of notes, and the ten-minute soak (4,111 notes, none refused, peak -0.1 dB).
- CPU on the build machine: 5 % of one core for 16 voices with the ensemble, 10 % with everything on.

## 0.4.0: what changed, by test note

### Sound and presets

| Test note | What was done |
|---|---|
| Strings: too much bass and mids | Every string preset has a low cut (about 85 to 140 Hz) and most a low shelf of 1.5 to 4 dB down around 200 Hz. Measured on a C minor chord, the share of energy below 180 Hz fell from 23 to 36 % (0.3.1 strings) to about 10 %. Low strings and basses keep their weight on purpose. |
| Strings: too basic and alike, want an organic, real string vibe | The Strings panel: Section (1 to 4 saws per note), Bow (rosin noise, a small pitch scoop and a bright onset), Body (seven resonances of a wooden box, moved by Size), Brightness, Vibrato (per note, comes in late). Eight kinds of string preset use them: machine, bowed section, chamber, low, high, staccato, tremolo, swell. |
| More filter envelope changes | Bowed sections open 0.9 to 1.8 octaves over a slow filter attack, swells 1.6 to 3, staccatos and plucks 2 to 3.6 with a fast decay. Envelope segments can be bent. |
| Presets sound too general | Every preset comes from one of 45 recipes, spread from dark to bright within its kind, then bent by its genre (brightness, speed, space) and its character. |
| More presets: 33 % classic, 33 % classic that morphs, the rest unique and experimental | 900 presets: 300 Classic, 300 Morphing, 150 Unique, 150 Experimental; 180 for each of Trance, House, Ambient, Cinematic and Pop. |
| Presets that move the XY pad with an LFO | 182 of the 300 Morphing presets have a slow LFO on XY Ens-Gran or XY Str-Choir; the others move the filter, the vowel or the stereo place, or keep changing through the mod envelope. |
| Choirs: generic and synthetic, more liveliness | Seven kinds of choir (aah, ooh, treble, monks, opening mouths, talking in time, breath), with more drift, vibrato and vowel movement; the mod wheel moves the vowel. |
| All sounds at the same loudness | `tools/preset_stats.cpp` plays a chord through every preset and `tools/make_presets.py --level` trims each to the same level (the loudest 0.2 s at -20 dB). 894 of 900 are within 0.1 dB, the rest (very slow or very thin sounds) within 4 dB. |
| Preset categories, expansion packs, load and save to file | The PRESETS page: Category / Genre / Character / Pack lists, search, favourites, own categories, `.preset` files anywhere, `.jbank` packs in Documents/Jousimies/Packs. |

The 900 were checked by measurement (level, clean output, low end, brightness), not by ear: the
owner's listening notes decide the next voicing round. `Glass Pad`, which the notes called great,
is kept value for value.

### Window

- 1840 x 880 design size (was 1440 x 880), still freely resizable.
- Envelope editor (Amp / Filter / Vowel / Mod): points to drag, segments to bend, a value read-out
  while dragging, double-click to reset.
- Strings panel with the six macros and a picture of the body's tone.
- Lato for text and Michroma for the name and tabs (both SIL Open Font License). Since 0.6.0 the whole window is drawn anew, in Barlow.
- Values can be typed.
- FX and BOWSHOTS pages use the extra width: the FX page was laid out again, BOWSHOTS has the phrase browser and a taller piano roll.

### Bowshots

1,200 phrases from `tools/make_bowshots.py`: progressions per genre and mood, built as swells,
progressions, sequences and lines. Phrases 1 to 4 are the ones 0.3 had. The Phrase parameter has
4,096 places, so the library can grow without moving any saved phrase.

### Demo reel

`tools/make_reel.py` and `tools/render_reel.cpp` make the reel for the website: 34 presets, eight
seconds each, with parameters moving, and a timings list. It is only used once the owner approves it.

## Tests on 0.4.0

- Render tests: all pass. New: 12b (every Bowshots phrase builds, counts per genre), 16 (all 900
  presets are clean XML, counted by genre and character, and play one chord clean and in level;
  every 30th plays the whole phrase), 18 (envelope bends), 19 (Strings panel).
- FL stand-in host: all pass, including the ten-minute soak.
- The measurements never depend on factory voicing: they use the 0.3 presets kept in
  `Tests/TestPresets.jbank`.

## 0.4.1

From the owner's first notes on 0.4.0.

- **"For the choirs, the vocal element needs to be the key presence. Now a majority sound more like
  strings."** Measured: the vowel filter's response was close to a plain lowpass. The body under
  the formants (level 0.6, reaching to twice the first formant) filled the gap between the first
  and second formant, and the second formant and up sat 13 to 20 dB under the first before the
  saws' own 6 dB per octave came off as well. A first, gentler pass was still "too subdued" for the owner, so:
  the body is 0.2 and stops at the first formant, the first formant is twice as wide as the
  tables say (it was three times), the upper ones 1.5 times, the second formant is lifted by most
  of what the saws lose above the first (up to 12 dB) and the third and up by up to 6 dB. The
  choir end of the XY pad is now the choir alone (0.4.0 kept 15 % strings under it). The vowel
  trims were measured again; single notes are less even along the keyboard than before (the hum
  about 14 dB, test 9b now allows 15). The owner's verdict on the examples: "passable, let's work
  with this for now", and a much better voice engine is the priority for the next build. In the presets (`choir_base` in `tools/make_presets.py`) the XY pad sits at the
  choir end, the source filter is opened so the upper formants get something to work with, the
  ensemble is nearly off (its swirl is the string-machine sound), and a Morphing choir only lets
  strings in under the voices. Sent to the owner as sound examples before building.
- **"This text is too small"** (PRESETS page). Larger text throughout; a preset is two lines (name
  and tags, then its description, which is now one or two short phrases: `describe()` in
  `tools/make_presets.py`); the window opens at 90 % of its design size, not 80 %.
- **macOS.** A `mac` job in the GitHub build: universal VST3, AU and standalone, signed ad hoc, not
  notarised (`docs/INSTALL-MAC.txt` says how to open it). The render tests run on macOS too. The
  native FL Studio plugin is not built for macOS yet.

## 0.5.0: the Voices engine

The owner's priority after 0.4.1: "improve the choir/voice engine drastically", then: keep the
classic choir and add a separate engine "that sounds more like authentic human voices".

- `Source/DSP/Voices.h`: per note one to six singers. A singer is a vocal-fold pulse (the slope of
  a glottal flow, band-limited at the closing step), two roll-offs, and five formant resonators in
  series, with a fixed "person" (throat size, formant and bandwidth offsets), a place in the
  stereo picture, a fixed tuning for each note, slow drift, a sine vibrato of their own (speed,
  depth, onset), a late entry and a scoop. Around them: breath as one quiet band of air from 3 to
  6 kHz, consonants, a mouth that opens and closes, a singer's formant near 3 kHz, three early
  reflections, a faint chest tone, a 90 Hz low cut.
- Twelve parameters appended (`choirEngine` first, `voiceQuality` last): 255 in all at that point.
- What the owner's listening found, and what it was:
  - "hiss in the Da's and Doh's": the noise burst of D, B and G as the mouth opens (not breath).
  - "a guttural, growly drone", "like a low pitched sawtooth or low density white noise": the
    length and loudness of each fold cycle were drawn afresh every cycle, which is white noise
    sampled at the note's pitch, 20 to 27 dB under the voice and inside its own band. They now
    drift from cycle to cycle (40 to 47 dB under). The breath was also switched on and off by
    every cycle; it is steady now, and dark vowels and low notes get far less of it.
  - Low notes: a darker, rounder pulse (roll-off corner 2 % lower per semitone below middle C),
    and on Ooh and Uuh a first formant that is lifted, broad and 4 dB lower.
- When measuring the engine with a factory preset: clear the mod matrix and set Drift to zero
  first, or the string engine's saws and the pitch drift are taken for noise.
- Render test 20 covers the engine: every vowel sounds and is level, no noise between the
  overtones of a low note, Human spreads the singers, a consonant holds the start back, Eco sings.
- CPU (one core of a 2.1 GHz server, bench build): 8 notes with 4 singers about 10 % including the
  string engine underneath.

## 0.6.0

The Acoustic engine and the new look have notes of their own:
[V06_ACOUSTIC_NOTES.md](V06_ACOUSTIC_NOTES.md) and [V06_LOOK_NOTES.md](V06_LOOK_NOTES.md).

## 0.7.0

The singers of the Voices engine became a choir: [V07_CHOIR_NOTES.md](V07_CHOIR_NOTES.md). What is written
above about `Voices.h` still holds for songs made before it.

## 0.7.1

No sound changed. New around the synth: the Windows installer (`installer/`), the user's guide
(`docs/Jousimies Users Guide.pdf`), an icon (`tools/make_brand.py`), and an About page that says what one
may do with Jousimies and links to the owner's website (`kWebsite` in `PluginProcessor.h`).
