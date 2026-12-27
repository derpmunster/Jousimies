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

## Checked
Render test 37: strokes, words and loudness are those of the same notes drawn by hand. All 1,275 sounds and all 1,200 older
phrases are unchanged. Two phrases are traditional or in the public domain: Soldier's Joy, and Canon in Turn after Pachelbel.
