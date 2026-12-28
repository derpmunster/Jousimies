# The keyboard in the window, and MIDI controllers in the standalone app

Asked for by the owner on 27 December 2026: "lets add controller input to standalone and a toggleable keyboard to all
versions". For the build after 1.0. No parameter was added and nothing of the sound changed.

## The keyboard (every version)
- The lamp **Keyboard** beside the name shows it under the pages, 88 keys. The window grows by 128 units of the design and
  keeps its scale; where the screen is too low for that it gets smaller, and goes back when the keyboard is hidden.
- The lower on a key one clicks, the harder it plays (25 to 100 %). Drawing the mouse along plays the keys in turn.
- Gold: every key that is held or sounds, whoever plays it, the notes of a Bowshots phrase too.
- It is hidden until somebody asks for it. A project (and the standalone app) remembers it; a preset does not touch it.
- In the standalone app the letters of the computer's keyboard are printed on the keys they play.
- VST3, Audio Unit, standalone: `pressKey` / `releaseKey` leave the state of a key in an atomic word, and the next block
  plays what has changed. A click shorter than a block is played, and nothing piles up while a host asks for no sound.
- FL Studio: the key goes to FL (`FHD_NoteOnOff`), which plays the plugin with it as with any other, so that FL can record
  it and wakes a plugin that sleeps. The SDK does not say how loud its velocity is; MIDI's 0 to 127 is assumed. Tried with
  the stand-in host only, not yet in FL Studio itself.

## MIDI controllers (standalone app)
- JUCE's app leaves each MIDI input off until it is ticked in the audio settings. Ours listens to every one that is plugged
  in, also later, unless it was switched off by hand; that is remembered.
- The line under the Keyboard lamp names them, its lamp lights when one is played, and its menu switches each on or off and
  lists the links. One that another program holds (Windows lends it to one program) says so; a click tries again.
- Right-click a control, **Link to controller**, move a knob: linked. It jumps to where the knob stands. One knob can move
  several controls. Links are kept in Documents/Jousimies/Controllers.txt, not in presets.
- A linked controller does nothing else (a mod wheel that is linked is no mod wheel any more). Bank select, data entry and
  the channel mode messages cannot be linked.
- Not there: endless knobs that send steps instead of places, and program changes.

## Checks
MIDI test 8 (the keys) and 9 (the links); FL host test 7b. No controller could be plugged into the machine this was written
on: finding and opening one has been compiled and read, not tried.

## Owed at the build
The user's guide (header, the keyboard, the standalone app, new pictures) and the release notes.
