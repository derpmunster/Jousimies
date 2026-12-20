Jousimies is a freeware synthesizer for strings, pads and choirs: the sound of the string machines of the 1970s and 80s, crossed with a granular layer and a formant choir. Everything is synthesis, there are no samples. No installer, no activation, no account, and it never goes online.

**This is a test build** on the way to 0.4.0. It has the new engine and the fixes; the bigger window, the preset browser, the 900 presets and the 1,200 Bowshots sequences come with 0.4.0. Most presets in it are still test presets.

## Download and install (Windows)

Download `Jousimies-0.3.9-Windows.zip` below and unzip it. `INSTALL.txt` in the zip has the steps. In short:

- **FL Studio (recommended there):** copy the folder `FL Studio\Jousimies` into `...\Image-Line\FL Studio <version>\Plugins\Fruity\Generators\`, then scan for plugins. Only this native version gets FL Studio's slide notes and per-note pitch, pan, volume, Mod X and Mod Y.
- **VST3:** copy `VST3\Jousimies.vst3` to `C:\Program Files\Common Files\VST3\`.
- **Standalone:** run `Standalone\Jousimies.exe`. It can be played from the computer keyboard.

## New in 0.3.9

**Sound**
- Chords no longer distort when Cutoff is low.
- Cutoff has a much wider sweet spot: a note never closes below its own pitch, and darker settings keep their level.
- The choir goes through the filter and its envelope too, and a vowel envelope can open the vowel on every note.
- Ten vowels instead of five, with a clearer morph. The choir is as loud as the strings on every vowel and along the keyboard.
- A slower ensemble, more drift at full, a cleaner and stronger saturation, 32 voices.

**Bowshots**
- On: a key you hold plays the phrase in that key's chord (Hold keeps it going). Off: keys play the synth as usual.
- Play, Pause and Stop are on the BOWSHOTS page, for trying a phrase out without a key.

**Effects**
- Distortion has a Level knob, the chorus has Noise and a noise gate, the EQ has up to six bells that you add and remove, and the compressor names the style in use.

**FL Studio and standalone**
- Right-click on any control opens FL Studio's own menu for it (Edit events, Create automation clip, Link to controller).
- A safety net against the synth going silent until it is reloaded.
- The standalone app plays from the computer keyboard, laid out like FL Studio's typing keyboard.

Free for everyone. Licence: see `LICENSE.txt` in the zip.
