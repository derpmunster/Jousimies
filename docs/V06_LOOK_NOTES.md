# The look of the window (0.6.0)

> **Read this first.** The surfaces are superseded by [V12_LOOK_NOTES.md](V12_LOOK_NOTES.md): the navy panel is the look Dark now, and there are gradients and pictures in the Scene. The rules of layout, ranks, words and controls still hold.

The owner's wish: a window that looks as if a graphic designer and an interface designer had made it,
without the habits that give generated designs away. The owner saw the Synth page first ("Very much
approved on the new look"), and the other three pages follow it. Only the drawing and the arrangement
are new. Every control, its range, its automation and its name in FL Studio are what they were, no
control has left its page, and every sound is the same, sample for sample.

## The idea

A printed front panel, like those of the string machines of the 1970s: one flat sheet of navy with
white print on it. A musician who opens it should find the preset, the instrument and the main knobs
within three seconds. Everything else follows from that.

## The rules

They are written down in `Source/Plugin/JousimiesLookAndFeel.h`, each colour, letter size and distance
under the name of the job it does. No other file has a colour or a letter size of its own.

| Colour | Job | Contrast |
|---|---|---|
| navy #003471 | the panel | |
| darker navy #002453 | under graphs, lists and choices | |
| lighter navy #1c5298 | what is shown or picked, and what the mouse points at | white on it 7.7 : 1 |
| white | everything printed: names, scales, pointers, curves | 12.1 : 1 on the panel |
| soft white #c3d2e8 | values and second words | 7.9 : 1 on the panel |
| line #5b85b7 | hairlines | 3.2 : 1 on the panel |
| gold #ffd400 | **only** what is on, or sounding at this moment | 8.5 : 1 on the panel |
| red #ed1d24 | **only** what calls for care: too loud, delete, panic, close | white on it 4.4 : 1 |

- **Letters.** One typeface, Barlow Semi Condensed, in three weights and four sizes: 15 for values, second
  words and the small knobs, 17 for names, lists and buttons, 22 for titles, 40 for the preset. Sentence
  case, whole words, figures of equal width. The name Jousimies is drawn, not set.
- **Places.** Margins and gaps of 40, columns of 80, the rest on multiples of 8 or 4. A section is a
  white line and a title; nothing has a frame around it. What belongs together stands together, and the
  space between does the work a box would.
- **Three ranks.** Eight large knobs for what is turned while playing; small knobs for the parts of the
  instrument; a value over a line for what is set once.
- **Gold is a signal.** At rest less than 0.1 % of the window is gold (2.3 % before), so the lamps that
  are on, and the notes that sound, are what the eye finds.
- **Every state is real.** A lamp stands for a parameter, a meter for a level, a moving line for
  something that plays. What has no effect at the moment is dimmed.
- **Everything answers.** What can be clicked brightens under the mouse and is at least 24 units high.
  The value being dragged is shown large. Shift makes a drag eight times finer, a double-click brings the
  default back, a click on a number types a new one, the wheel moves it a little.
- **Words.** A tool tip says what a control does to the sound, in one sentence. No text explains what
  can be seen.

## What it never does

Frames round everything, cards within cards, one corner radius for all. Glow, blur, glass, gradients,
drop shadows, neon on black. Small spaced capitals over sections; stripes, dots and slashes as
ornament. The accent colour on everything. Default or "sci-fi" lettering. Sparkles, emoji, icons for
their own sake. Sentences that explain the obvious. Lamps without a state behind them, movement
without a sound. Nor the other ready-made look: cream paper, serif headlines, thin grey text.

And never a team's logo or artwork: the colours are inspired by those of Jukurit, only the colours.

## Where things are

| File | What it draws |
|---|---|
| `JousimiesLookAndFeel.h` | The rules, the lamp, the arrows, the name, the Sagittarius sign; JUCE's own menus, lists, dialogs, tool tips and the title bar of the standalone app. |
| `Widgets.h`, `.cpp` | The controls every page is made of: knobs, values, choices, lamps, words that are buttons, lists, text fields, and `Page`, which places them. |
| `PluginEditor` | The header, the four pages, About, the computer keyboard, the scaling. |
| `SynthPage`, `InstrumentPanel`, `AcousticView`, `ChantView`, `EnvelopeEditor` | The Synth page. |
| `FxPage`, `BowshotsPage`, `PresetsPage` | The other three. |

The window is laid out once, at 1840 x 880, and scaled as a whole (60 to 150 %, 90 % to begin with).

## Looking at it

`tools/bench/window.cpp` uses the window without anybody at the screen: it presses, drags, types, plays
notes and takes pictures of it, menus and tool tips included.

```sh
Xvfb :97 -screen 0 2000x1100x24 &
python3 tools/bench/build_window.py build/window
DISPLAY=:97 build/window preset "Widescreen Strings" on 57 0.8 wait 800 shot synth.png 2
DISPLAY=:97 build/window click 1355 36 size 1104 wait 300 shot bowshots-60.png 1
```

Two quick tests that say more than a long look: make the picture a quarter of its size, and take the
colour out of it. The preset, the instrument and the main knobs must still be the first things there.

## What was checked

- All 1,080 presets render the same samples as before the change (`tools/bench/hash_presets.cpp`).
- Every parameter the old pages showed is on the new ones, and in the plugin all of them are still in their
  old places (the FL host test).
- All four pages with everything switched off and everything on, at 60, 90 and 150 %, small and grey.
- Thousands of random clicks, drags, keys and moves by the host, with the compiler's checks of memory
  and undefined behaviour on: no error (`tools/bench/random_user.py`).
- Drawing costs less than before, or about the same (`load` of `window.cpp`, one core of a slow server):

  | Three notes held | Before | Now |
  |---|---|---|
  | Synth | 4.3 % | 2.1 % |
  | FX | 8.7 % | 6.1 % |
  | Bowshots, a phrase playing | 5.2 % | 5.2 % |
  | Presets | 1.3 % | 1.6 %, for the level in the header |

## The one set of colours that is not the panel's own

The Notes part of the Acoustic panel shows the sixteen note colours of a piano roll, so that a
colour there can be found here (`Colours::note` in `JousimiesLookAndFeel.h`). They are a likeness of
FL Studio's stock note colours, sixteen pale hues around the wheel from its green: FL Studio keeps its
palette with its theme, lets the user change it, and gives a plugin no way to ask for it. They are
small swatches beside a number, never a fill, a text or a state: what is on or sounding stays gold.

## Traps

- JUCE's look-and-feel has colours of its own left in it (the buttons of a window's title bar, its
  frame). Look at the standalone app too, not only at the plugin.
- Barlow has no arrows and no signs for sharp and flat. Draw them, or use words.
- A combo box prints its "nothing chosen" text at half strength whatever colour it is given.
- A hairline of one unit vanishes at 60 %. Lines are 1.5 units.
- The picture tool has to put the window on the desktop, or its timers do not run and nothing moves.
