# The window

Read this to change controls, layout, colors or texts. The rules of the look and their reasons are in [V12_LOOK_NOTES](../V12_LOOK_NOTES.md), those of layout and words in [V06_LOOK_NOTES](../V06_LOOK_NOTES.md).

- **Places** are in units of the 1840 x 880 design, and the window scales as a whole. The keyboard adds to its height (`designHeight` in `Source/Plugin/PluginEditor.h`). Controls come from `Source/Plugin/Widgets.h`; an addition looks like its neighbors.
- **Sizes,** to see whether things collide: a large knob takes 120 x 160 (disc radius 40, its middle 58 from the top), a small one 80 x 102 (21, 33), a lamp 28 high and its word plus 24 wide (`kKnobShapes`, `Lamp::bestWidth` in `Source/Plugin/Widgets.cpp`).
- **Three looks,** a setting of the computer (`Looks`), never of a parameter, preset or project: Scene (the default), Dark, Light. Every change is looked at in all three.
- **Colors and letter sizes** only in `Source/Plugin/JousimiesLookAndFeel.h`. Gold only for what is on, chosen or sounding now, red only for what calls for care, green only for the northern lights.
- **To be read:** Dark and Light have words at 7 to 1 (4.5 on gold, and soft ones on a raised field), switched off 4.5, lines that mean something 3 to 1, and never tell a state by color alone. The Scene has words at 4.5 to 1. Nothing is smaller than `Size::small`.
- **Letters:** Barlow Semi Condensed for all words but the name (Uncial Antiqua) and, in the Scene, the preset's name and the titles (Almendra). Barlow has no arrows, sharps or flats: draw them.
- **Texts:** US English, sentence case, whole words, a tool tip of one sentence that says what it does to the sound. Browser, not Presets; Style, not genre. What exists as a parameter's or preset's name stays ([D6](../DECISIONS.md)).
- **Menus** show the entries in the order of the list, and must ([choice-lists](choice-lists.md)).
- **No** team logo or artwork, stock picture or picture generator.
- **Moving a control that stands in the Scene's picture** (nearly all knobs, frames, the ground of the graphs) means its room has to be rendered again with `tools/art/shop.py`, which needs Blender as a Python module, about seven minutes a room on four cores, then `tools/art/pack.py` ([commands](../V12_LOOK_NOTES.md#how-the-scene-is-made)). The places of the knobs are lists in `shop.py`: `KN` (Synth), `KFX`, `KBOW`; keep them equal to the page's code. `pack.py` reads all six renders and writes every picture, and the renders are not in the repository: for one changed room render all six, or run only that room's part of the script. If you cannot do that, place the control where the picture has nothing, or tell the owner.
- **The Browser** follows TapparSAW's words and pictures (owner, 2026-12-28), and Vaskikas and Pelimanni have it too. What a preset does by itself (`Plays`) is read from its settings by `playsOf` in `Source/Plugin/PresetManager.cpp`, never written by hand, so users' own presets are marked too.
- A moved control may be in the reel's film (`SHOTS` in `tools/make_reel_video.py`) and in the guide's pictures.

- **Fonts and pictures** are built in: [build](build.md#cmake). The keyboard, the letters and the app: [input](input.md).

## Another look

Read in the code; nobody has added one since the three were made. Append to `Look`, `kLookNames` (`Look.txt` keeps the name) and `kPalettes` (17 colors) in `JousimiesLookAndFeel.h`. **The number 3 is written out in three places:** the constructor of `Looks`, the menu of looks in `PluginEditor.cpp` with its texts, and `look` in `tools/bench/window.cpp`. `contrast.py` has the names in a `zip`, so a further row is skipped without a word. `scenic()` asks for the Scene only, so a new look is a plain one.

## Check

```sh
python3 tools/bench/contrast.py          # "contrast is as it should be": Dark and Light, from the code

# Pictures, after a full Linux build in build-all
python3 tools/bench/build_window.py build-all/window build-all
xvfb-run -a -s "-screen 0 2000x1100x24" build-all/window look Dark preset "Leading Man Belt" click 1308 36 on 57 0.8 wait 800 shot synth.png 1    # (the click opens Synth: a new window shows the Browser)
```

The tool takes about three minutes to build. Rebuild `build-all` first if a header changed since. Commands for the mouse, keys and menus are at the top of `tools/bench/window.cpp`. Look at all three looks (`look Scene`, `Dark`, `Light`), and at a small window (`size 1104`). `look` is kept in the user folder like a user's own choice, so name it in every run. `JOUSIMIES_IN_FL=1` before it shows it as in FL Studio, `JOUSIMIES_APP=1` as the app. For the Scene, `tools/bench/contrast_scene.py` measures the words on pictures (needs numpy, scipy and pillow).

Then MIDI test and FL host test. A knob that the FL host test no longer finds usually means the wrong page is open ([TRAPS](../TRAPS.md), T11).

## A complete answer or change also covers

- All three looks, a small window, the keyboard shown and hidden, FL Studio and the app.
- Right-click menu, double click for the default, wheel, typed values ("nan" too), tool tip.
- What is switched off or unheard is dimmed, and comes back.
- Parameters keep their names in the host, whatever the window prints.
- Tests that click or look for a place, the reel's `SHOTS`, the guide's words and pictures.
- Vaskikas and Pelimanni, if the Browser or a shared control changed.
