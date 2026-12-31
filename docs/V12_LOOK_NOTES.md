# The look of the window: a violin maker's workshop, and two plain looks

The layout, the controls and what they do are those of 0.6.0 (`V06_LOOK_NOTES.md`). The surfaces are new. The owner, 28 Dec 2026: "Let's rework the
Jousimies look to align with Vaskikas", then picked "Fox fires" from three lights, asked for the pad's pictures in "a more anime/manga style still"
("rest of the look can stay as is"), and approved the pad and then all four pages with Dark and Light.

## The three looks

`Look` in the header, right of Keyboard. The choice is one for the computer (`Documents/Jousimies/Look.txt`, class `Looks`): it is in no preset, no
project and no parameter, and all windows change at once. A window that hears of another look builds itself anew (`JousimiesEditor::build`), so no part
needs to know how to change its colors. The names and the places of the three are the same in Vaskikas.

| Look | What it is |
|---|---|
| Scene | A workshop on a winter night in Finland. Synth is the bench under a window with northern lights (in Finnish *revontulet*, fox fires), FX a log church, Bowshots the bow maker's table, the Browser (Presets, when it was drawn) the store. |
| Dark | The printed front panel of 0.6.0 to 1.1, with bars and red a little lighter. |
| Light | The same on paper. |

**Dark and Light** are for clarity, and `tools/bench/contrast.py` checks them from the code: every word 7 to 1 with all it can stand on, a word that is
switched off 4.5 to 1, a line that means something 3 to 1. What is on or picked is never told by color alone: a lamp is filled or hollow, and what is
picked has a bar under it or beside it (`picked`).

**The Scene** is measured on the picture by `tools/bench/contrast_scene.py`: words at least 4.5 to 1, also when switched off, and the two words on the
pad on the brightest lights at nine places.

## How the Scene is made

What is a picture (instruments, bows, tools, lamp, candles, fox, sky) is drawn flat with ink lines, as anime is. What is the room or is touched (wood,
knobs, frames) is a painted 3D rendering. Nothing is taken from anywhere: no stock, no picture generator.

1. `tools/art/shop.py` builds and renders the rooms with Blender as a Python module (`pip download bpy`; 5.3.1 needs Python 3.13), with `kit.py`:

       python tools/art/shop.py foxfires renders/synth.png    2 24             (about 7 minutes a room on 4 cores)
       python tools/art/shop.py foxfires renders/bare.png     2 24 bare        (the window with an empty sill)
       python tools/art/shop.py foxfires renders/plain.png    2 24 plain       (the instrument panel without its ten knobs)
       python tools/art/shop.py foxfires renders/fx.png       2 24 fx          (and bowshots, presets)

2. `tools/art/pack.py renders Resources/Art` draws the pictures over them (`pad.py`, with skia-python) and writes the seven files the plugin has: 3.6 MB.

**The knobs are in the pictures**, but for the ten places of the instrument panel, which has other knobs on every tab: there the knob draws its own face
(`Rooms::drawKnob`, `knobs.png`). Move any other control, and its room has to be rendered again. The ground of the two graphs that are drawn often (the
envelopes, the EQ) is in the picture too (`well` in `pack.py`).

## The sky

`Source/Plugin/Sky.h` works the lights out while the synth sounds, ten pictures a second. Toward Strings they are thin upright rays, toward Voices one
broad curtain, toward Ensemble there are more curtains, toward Granular they break up into sparks. Brightness and height follow the level. In silence
nothing moves and nothing is worked out. The folds are those of the drawing the owner approved (`SkyFolds.h`, written by `pack.py`).

## What it costs

Drawing with two notes held, window at 90 %, in per cent of a core of a cloud computer (`load` in `tools/bench/window.cpp`): 1.1.0 2.6 on Synth and 7.6 on
FX; Dark 2.5 and 7.3; Scene 4.0 and 7.6. What helped: pictures are copied pixel by pixel, never resampled while they stand (`Rooms::copy`); the lights are
worked out with one row for two units and only where the sky is seen.

## The rules

They are written down in `Source/Plugin/JousimiesLookAndFeel.h`, each color, letter size and distance under the name of the job it does (`Palette`, three
rows of it). No other file has a color or a letter size of its own.

- **Letters.** Barlow Semi Condensed in three weights: 15 for values and small knobs, 17 for names, lists and buttons, 22 for titles, 40 for the preset.
  The name is in Uncial Antiqua in every look. In the Scene the preset's name is too, and titles are in Almendra.
- **Gold is what is on or sounds, red what calls for care.** Green belongs to the northern lights alone: no control is ever green.
- **Where a picture and a word compete, the word wins.**
- No team logo or artwork. No light without a source, no ornament on a control.

## Traps

- `Colours::well` is half clear in the Scene. What lies over everything (menus, About, a title bar) takes `sheet()`.
- JUCE copies an image pixel by pixel only if it lands on whole pixels or the quality is set to low. With the best quality every repaint of the sky was
  resampled.
- In the Browser the lists of styles and packs are shorter in the Scene, since instruments hang under them: a longer list is scrolled.
