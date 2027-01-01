# Projects, preset files, packs, and the user's files

Read this to store something new, change how sounds are loaded or saved, or explain what a song or a file keeps. Factory presets: [presets](presets.md).

## Who keeps what

| Kept by | What | Where in the code |
| --- | --- | --- |
| Project (all formats) | Every parameter in real units by id; `fxOrder`, `cutoffHome`, `keyboard`; `presetName` and `version` | `getStateInformation`, `setStateInformation` in `Source/Plugin/PluginProcessor.cpp`; FL's header in `SaveRestoreState` |
| Preset, pack | The same parameters, `fxOrder`, `cutoffHome`, its name and tags | `createPresetXml`, `loadPresetFromXml` in `Source/Plugin/PresetManager.cpp` |
| Computer (`Documents/Jousimies/`) | Look, Play on click, favorites, Recent, links of controllers | `Looks`, `PresetsPage`, `PresetManager`, `ControllerMap` |
| The app's own settings | Audio device, switched-off MIDI inputs, the last sound | JUCE; `Source/Standalone/StandaloneApp.cpp` |

`presetName` and `version` are written and never read. A song's sound does not depend on a preset's name: a project loads its values, not a preset. It also means that the window cannot name the preset of a reopened song ([STATUS](../STATUS.md), known faults).

## Store something new

1. Decide whose it is. What is heard belongs to project **and** preset; what the window looks like to the computer; what is wanted for one song to the project (as `keyboard`).
2. If a host should automate it, it is a parameter ([parameters](parameters.md)). Otherwise a property of `apvts.state`, as `fxOrder`: a name that never changes, set in the constructor, read into an atomic for the audio thread by `valueTreePropertyChanged` and `setStateInformation`, written and read by both preset functions.
3. **A file without it must sound as before.** Say what its absence means: without `cutoffHome` the stored Cutoff counts, since songs up to 1.2.0 have none. A value out of range or no number falls back to that.
4. `Tests/PresetLoader.h` reads presets by itself: `fxOrderOf` is the pattern. It looks for `cutoffHome` among the parameters, so the property of a preset file is unknown to it; no factory preset has one.
5. In FL a property change marks the project as changed (`dirty`). Nothing else is needed there.

**Never change** the root names `JousimiesState`, `JousimiesPreset`, `JousimiesBank`, the magic `JSMI`, or a file name in the user's folder (`Favourites.txt` keeps its spelling). An older version ignores what it does not know, and saves the project without it.

## Files

- A user preset is found by its **file name**, and its key is `User/<name>`; a pack goes by the name in its bank.
- Saving under a name that exists writes over that file. Deleting goes to the trash if there is one.
- `importPack` copies the bank into `Packs/`, over one with the same file name. `exportUserPack` writes the user's presets only.
- `refresh` reads the folders again after saving, deleting and importing.
- User text goes through JUCE's XML and `File::createLegalFileName`. Everything here runs on the message thread.

## Check

MIDI test 6 (damaged projects and sounds) and 12 (home of Cutoff), FL host test 6. By hand: save in the released version, open in the new one, and the other way round.

## A complete answer or change also covers

- Old projects (0.3.1 on), old presets, packs; a newer project in an older version.
- FL Studio, VST3, AU and the app, which keeps its last sound at quitting.
- Factory presets of 0.6.0, which render test 25 holds to their text.
- The installers leave the user's folder alone, and their tests check that.
- Two windows open at once: `Recent.txt` is read again before it is written, `Favourites.txt` is not.
