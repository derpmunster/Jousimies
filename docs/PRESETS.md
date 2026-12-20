# Jousimies presets (v0.3.1)

22 factory presets. They are all made with the synth alone (no samples), and the
render tests play each one through the same phrase (Cm, Ab, Eb, Bb, 2 s each) and
check that it is clean and at a similar loudness. The WAVs land in the
`test-renders` artifact of every build, under `presets/`.

`tools/make_presets.py` writes every preset file. Change a sound there and run
`python3 tools/make_presets.py Presets`.

## Strings

| Preset | What it is | Try |
|---|---|---|
| Solina Strings 77 | The plain string machine: Engine A and the triple BBD ensemble. | Chords in the middle of the keyboard. |
| Omni Strings 79 | Brighter and busier: fast ensemble, open filter, short room. | Fast chord changes. |
| Synthex Silk | Slow, wide and silky: the ensemble plus a dual chorus and a long hall. | Pressure (Mod Y in FL) adds vibrato. |
| Phased Strings 76 | The string machine through a slow, deep phaser. | Hold a chord for 10 s and listen to the sweep. |
| Vapor Strings | Wide detune, heavy tape, slow drift. | Low chords. |
| Cello Section | Low, dark section strings with a bowed attack. | Play softly and hard: velocity is the bow pressure. The mod wheel opens the filter. |

## Choir

| Preset | What it is | Try |
|---|---|---|
| Analog Choir Pad | Choir A to O over strings. | Drag the XY pad down to go from choir to strings. |
| Angel Choir | Bright E to A choir, airy breath, shimmer an octave up, big hall. | High chords. |
| Dark Choir | Low U to O choir with grains underneath. | The mod wheel opens the vowel. |
| Monk Drone | Deep U-O chant over grains two octaves down. | Hold one low note for a long time. |

## Pads

| Preset | What it is | Try |
|---|---|---|
| Glass Pad | Granular shimmer, 4 s release. | Slow chords. |
| Frozen Cathedral | Vast and slowly moving: full shimmer, a breath of choir, a 14 s space. | Long notes; let the release ring. |
| Worn Tape Pad | An old cassette: wow and flutter, drift, lo-fi grit, rolled-off highs. | Sustained chords. |
| Pumping Pad | A dance pad that ducks on every beat (trance gate at 1/4). | Play the song so it follows the tempo. |

## Brass, leads and plucks

| Preset | What it is | Try |
|---|---|---|
| Analog Brass Swell | Saw brass: the filter opens slowly behind each note. | Hard notes are brighter; pressure opens it further. |
| Expressive Lead | A singing lead for single lines. | Slides and per-note pitch in FL; Mod Y adds vibrato, Mod X opens the filter. |
| Pizzicato Machine | Plucked strings with a dotted-eighth echo. | Short notes, soft and hard. |

## Feature tests

| Preset | Try |
|---|---|
| TEST Trance Gate Strings | Play the song and try the Pattern menu. |
| TEST Bowshots Melancholy | Hold a key: the phrase plays in that key's chord (Hold is on, so it plays on; Stop on the BOWSHOTS page ends it). Add a major third to hear it turn major. |
| TEST Bowshots Dark Pulse | Play the song and hold a key. |
| TEST Vowel Envelope | Every note opens from a hum (MM) to A with the filter envelope. Try Volume Env and the Env Amt knob in the Choir box. |
| TEST Mod Matrix Motion | Synced LFOs on cutoff, vowel and grain position. Pressure and slide act per note. |
| TEST FX Chain | All effects in a custom order. Open the FX page to see it. |
