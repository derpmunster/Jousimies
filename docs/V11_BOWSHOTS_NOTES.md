# Bowshots for players and singers

For the build after 1.0. 73 phrases behind the 1,200: nine for Intelligent Strings, one for each of the forty Performance
Strings, one for each of the 24 chants whose words go by note color.

## Why the older phrases did not suit these sounds
- Every note of a phrase came in the color of the key that was played, and no note said how long it was. So a player had
  one stroke for everything, and a choir one syllable a note.
- A line let go of a note before the next one began: nothing was ever slurred.
- Swell fades every note in, and a short stroke loses its beginning.

## What is different
- A note of these phrases carries a color, and the event that plays it says how many beats it lasts. The engine hands both
  to the reader of the notes and to the choir. An older phrase has no colors. Its lengths are told only to players that read.
- A slur is an overlap of a tick within a color. It keeps its overlap when Length is short and when Swing moves the notes.
- Flair varies the leading part. The other parts play what is written, and voices are never cut shorter than a quarter.
- Voices sing whole words. The older phrases still sing the syllables in turn.
- "To piano roll" and the MIDI file have the same colors and lengths.
- The key held is the root, from E below to E flat above the middle of the phrase, so that parts keep their places.

## Colors
- Performance Strings: 1 is the first stroke, 2 and 3 the other strokes of the sound, 11 to 14 further parts.
- Intelligent Strings: 1 and 11 to 16 read by themselves, 2 to 10 have a stroke each.
- Singers: 1 to 8 a verse, 13 to 16 held vowels; in the sounds about vowels 1 to 5.

## Played, not read out
The owner's notes on the first round asked almost everywhere for the same: dynamics, soft starts, vibrato that grows, people
instead of a grid. So a note carries how it is played (`BowTouch`): how far its start and end are off the grid, the course of
its loudness (`bowArmAt`: so many dB under itself at its beginning and at its end) and where its part sits. The engine makes
more of that course than loudness: quieter is also a lighter bow, nearer the fingerboard, and duller, and the vibrato goes from
under half to a third over. Slurred notes go on from where the one before was. `played` in `tools/bowshots_parts.py` works it
out for every phrase from the tempo, the phrase and who leads, the same every time; what a phrase wants of its own (`struck`,
`soft`, `build`, `breath`, `groove` ...) stands behind its notes. Automation Off is the notes alone, in time as played. In a
MIDI file the swells are expression (controller 11); FL Studio's piano roll has no curve for them inside a note.
Phrases that were approved in the first round have `as_written=True` and none of it. `twice` writes a phrase at double tempo.

The notes on the second round (32 phrases) added what a phrase can ask for by itself: `level`, `lengths` (free notes end sooner or
later), `ramps` (a run that grows), `double` (the same music, as it was heard, at twice the tempo with notes twice as long) and
`slides=False` (`BowTouch::kStraight`: a fiddle that ornaments by itself does not slide into these notes). A melody that was
liked is not rewritten when the note asks for people playing it. Snow, Backing, Elven Quartet and Solo Vowels in Colour have
`STEADY` singers since then (voiceAlive, a vibrato that builds, less Human): too far off the pitch and too much vibrato before.
Twenty singers on a word that begins with a K make one burst at a change of chord: Sanctus at the Gate has softer words.

The third round found a fault that was older than the phrases: where a word went on from one that ended with an L, N, M or R and
began with an S, T, K or P, its first vowel was sung up to 80 cents flat (`ChantPlan`, `bent`; render test 31). The chord at 0:12 of
Mist Lifting and the last one of Black Sails were such words. A low voice on A2 also has a loud C sharp among its overtones, so
Black Sails ends without a third. Kitchen Window, Low Lamp and Studio Gavotte got more reverb in their sounds (Indie Close Violin,
Indie Solo Cello, All-Round Solo Violin).

## Automation
- Up to four lanes move something of the sound while a phrase plays: cutoff, resonance, pan, volume, the bow, the vowel, the
  two mixes, Mod X and Mod Y. A lane has a shape, a time (each note to the whole phrase) and an amount either way.
- It runs in the engine, so it is the same in FL Studio, the VST3, the Audio Unit and the app, and needs nothing from the host.
- **As written** (the default) plays what is written into the phrase, **Off** only the notes, **Your own** the four lanes on the page.
- The owner's rule: sounds are to be great without automation, so only phrases that gain from it have any. Eight do: Lights
  Down, Into the Drop, Procession of Lights and Horns in the Valley open the cutoff, Glass Staircase and Northern Lights move from side to side,
  Tremolo Sunrise breathes with the bow and Room of One with its color. Tried and dropped
  because it was hardly heard: the bow place in Someone Upstairs, the cutoff in Copper Tongue.
- The list says "Automation" behind such a phrase, a filter shows only those, and the page says in words what it moves.
- "To piano roll" gives every note its pan, Mod X and Mod Y (one value a note: FL Studio's interface has no curves for it).
  A MIDI file has brightness (controller 74) and pressure as curves. Cutoff goes along as Mod X where Slide to cutoff is up.
  The other targets, and pan and volume in a MIDI file, stay in the plugin.
- Not tried in FL Studio itself: the ranges of pan, Mod X and Mod Y in notes written into the piano roll are taken from its headers.

## The song stops, the phrase stops

After 1.1.0, on the owner's word (28 December, for all their synths): Stop in the host stops the player too, and nothing brings it back but a key or Play on the page. Until then the player lost the song and went on by itself.

- `setTransport` notices that the song has stopped (VST3, Audio Unit) and calls `songStopped`. FL Studio says so itself (`FPD_SetPlaying` 0, taken at once, also while the song stands still).
- `FPD_Flush`, with which FL empties the delays, used to silence the voices while the player went on with its next note: a short silence, and the phrase was back. It ends the phrase now (`stopPhrase`).
- All keys are let go, also one that is still down: the notes of a piano roll are released after the Stop, and with Hold on such a release would have kept the chord for good.
- What is not touched: Play while the song stands still, a phrase under way when the song starts, and the standalone app, which has no song.
- MIDI test 10 and FL host test 5s.

## Checked
Render test 38 holds the automation. Render test 37: strokes, words and loudness are those of the same notes drawn by hand. All 1,275 sounds and all 1,200 older
phrases are unchanged. Two phrases are traditional or in the public domain: Soldier's Joy, and Canon in Turn after Pachelbel.
After the phrases were approved, all of them were measured part by part: 2,364 notes for pitch, every phrase for clicks, and the last 95
sounds played freely with overlapping keys. That found two clicks of the voices with Alive on (see `V08_CHANT_NOTES.md`). Their cure
changes four phrases (62, 69, 71, 73), 56 dB or more under their level. A phrase takes 3 to 15 % of one core.
