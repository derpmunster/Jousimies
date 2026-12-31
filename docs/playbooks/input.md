# Notes, pitch, controllers, and the app

Read this to change how notes or MIDI get in, the keyboard in the window, the Browser's sample note, or the standalone app. Read in the code on 2026-12-31. What FL Studio does by itself is assumed where marked.

## What each format does with what comes in

| | FL Studio's own version | VST3, Audio Unit, app |
| --- | --- | --- |
| Way in | `TriggerVoice`, `Voice_Release` and `MIDIIn` in `Source/FL/Jousimies_FL.cpp` | `processBlock` -> `handleMidi` -> `Source/Midi/MidiExpressionRouter.h` |
| Pitch wheel | Not read: Channel Pitch, slides and bends come with each note's `FinalLevels.Pitch` | MPE on (default): on channel 1 all notes, on 2 to 16 that channel's note. MPE off: all notes of its channel |
| Pressure, brightness | Mod Y, Mod X | Channel or key pressure; CC 74 |
| Pan, volume of a note | Yes | No |
| Color of a note | FL's note color | The MIDI channel, with MPE off |
| Mod wheel (CC 1) | Through `MIDIIn` to the same router, for all colors (`allParts`) | For the matrix, and for Intelligent strings by channel (`setPartWheel`) |
| Expression (CC 11) | The same | Heard by Intelligent strings only, by channel (`setPartExpression`) |
| Sustain (CC 64) | FL's own; `MIDIIn` drops 64 and everything from 120 up | JUCE's `MPEInstrument` |
| Program change | Not read | A MIDI message does nothing. Hosts have the presets as programs, and call `setCurrentProgram` |
| Tempo | `FPE_Tempo` | The host's; 120 where there is none, as in the app |

**MPE rests by itself** while words go by color, or Intelligent strings read the notes (`byChannel` in `startBlock`): then the channel is the color. A change of that setting ends the notes that are held (`configure`).

**A preset is loaded on the message thread only:** `loadPreset` sets hundreds of parameters and tells the window. A program change by MIDI would have to leave its number in an atomic, and a timer would load it.

**Low keys that are not heard:** with Words By at low keys, 24 to 39 choose a word (`ChantVerse::kLowKeys`). FL is told their names, and those of the colors, whenever they change (`getWordsStamp`).

**A new controller:** a line in `MidiExpressionRouter::handle` and a setter in the engine; FL's version gets it by the same line. JUCE uses 64, 66, 70, 74, 102 and 106 (read in 8.0.15). Users may have the number linked in the app, and nothing may change until the first message comes. Vaskikas and Pelimanni read CC 2 here and not CC 11: on purpose.

## Three ways a note starts from the window

| | Keyboard under the pages, in FL | The same elsewhere, and the letters in the app | The Browser's note |
| --- | --- | --- | --- |
| Call | `pressKey` -> `playThroughHost` -> `FHD_NoteOnOff`; the note comes back as a voice | `pressKey` -> `windowKeys`, played by `playWindowKeys` in the next block | `tryKeys` -> `tryRequest` -> the engine's own `tryKeys` |
| Why so | FL can record it, and wakes a plugin that sleeps | An atomic word counts presses: a click shorter than a block is heard, and nothing piles up | No host may see or record it |
| Hardness | 25 to 100 % by the place on the key | The same; letters 80 % | 80 % |
| Ends | At key up | At key up; letters also when the window loses the keyboard | After its beats, on Stop or Panic, or when the song starts |

FL's velocity (assumed 0 to 127), waking and recording were tried with the stand-in host only. With a key held or the song playing the Browser stays silent (`hear` in `Source/Plugin/PresetsPage.cpp`). History: [V11_KEYBOARD_NOTES](../V11_KEYBOARD_NOTES.md).

## The standalone app

`Source/Standalone/StandaloneApp.cpp` is JUCE's window with a player of ours that opens every MIDI input as it is plugged in; what the user switched off is remembered by the device's identifier. The computer's letters are `kPcKeys` in `Source/Plugin/PluginEditor.cpp`.

**Links** (right-click, Link to controller) are `Source/Plugin/ControllerMap.cpp`: `takes` runs on the audio thread and only stores the value, a timer moves the parameters 60 times a second. A line of `Controllers.txt` holds channel, controller and parameter id, so a renamed id would lose the link. A linked controller does nothing else. `canBeLinked` leaves out those that cannot be.

## Check

MIDI test (1: MPE; 2 to 5 and 7: channels, words, legato, Intelligent strings; 8: keyboard; 9: links; 11: Browser), FL host test (1 to 5b notes and colors, 7b keyboard), render tests 2 and 3. Pictures of the app: `JOUSIMIES_APP=1` before the picture tool ([window](window.md)). None of this replaces real FL Studio or a real controller.

## A complete answer or change also covers

- All four formats, MPE on, off and resting; FL's version without MIDI notes.
- Machine, players, singers, words by color and low keys, phrases, the chord of a hit: who hears it.
- Keys that hang: Panic, Stop, a closed window, a lost keyboard. Values that are no number (rule 8).
- `INSTALL` texts, guide, release note; Vaskikas and Pelimanni, whose keyboard and Browser note work the same way.
