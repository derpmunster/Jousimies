# The Browser

Asked for by the owner on 28 December 2026, for Jousimies and Vaskikas: "let's align the browser to TapparSAW, rename it
"Browser" and have similar distinctions for sequenced presets".

## As in TapparSAW

- The first tab, called Browser. A new window opens on it; a window opened again shows the page it was closed on.
- Lists on the left with a live count beside every line; Ctrl + click takes several. All presets from A to Z in two
  columns, with a bar of letters that says which letters the list has.
- A click loads and plays. **Play on click** is a setting of the computer (`Documents/Jousimies/Play on click.txt`). **Hear
  it** plays the sound once more, **More like this** sorts the list by how close the settings are (`distancesFrom`).
- Recent: the last forty that were picked in the window (`Documents/Jousimies/Recent.txt`). What a host or a project loads does
  not count.

## What plays by itself

| Picture | TapparSAW | Jousimies | How it is told (`playsOf`) |
|---|---|---|---|
| Bars | a sequence | a trance gate | the gate is on |
| Climbing steps | an arpeggio | a filter pattern | an LFO in time with the song, no sine, one beat or shorter, moves the cutoff by 0.2 or more |
| Joined notes | an Axechops phrase | a phrase of Bowshots | Bowshots is on |

Where a preset has more than one, the phrase counts before the gate and the gate before the filter. In the factory bank:
81 gates, 43 filter patterns, 39 phrases. The rest is played as it is.

## What is not as in TapparSAW

- No knobs under "This sound": saving, files and packs are there, as they were.
- The character words are the four there were. TapparSAW's thirteen are measured from the sound.
- Genre is called Style in the window. The files keep `genre`.

## A note of the Browser's own

`tryKeys` in the engine plays it with keys no host can send (`kTryKey`). It ends by itself after its beats, on Stop, on
Panic, and when a song begins to play; while one plays it does not start. With keys held down nothing is added to them.
Tests: the last section of `Tests/MidiTest.cpp`.
