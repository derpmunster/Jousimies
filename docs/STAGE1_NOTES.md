# Stage 1 notes: what was built, what was verified, what is next

> **Read this first.** Old notes (0.1 to 0.2). Superseded since: 16 voices are 32, and the native FL Studio plugin, Windows and Mac builds exist. What holds now: [ARCHITECTURE.md](ARCHITECTURE.md). Still worth reading: the finding about FL Studio.

## Built

- **Engine A**
  - 2 PolyBLEP saws per voice, detuned ±N cents (default ±6), plus a sub square one octave down.
  - Per-voice analog drift. This is a bounded Ornstein-Uhlenbeck random walk, not an LFO: one common walk and one per oscillator, with unique seeds per voice, ±4 cents at 100%.
  - "Voice-card" tolerance: each voice's filter sits up to ±0.08 octave off.
  - 24 dB/oct zero-delay-feedback ladder lowpass. The resonance knob is limited to 0-0.2 and the feedback junction has a soft tanh.
  - Analog-style exponential amp and filter ADSRs.
  - 16 voices with last-note priority. Stealing takes the quietest releasing voice first, then the oldest held voice, after a 3 ms fade.
- **Engine B: triple BBD ensemble**
  - 3 Hermite-interpolated delay lines per channel. Their LFOs are 120° apart, and the right side is offset 60° from the left.
  - Slow sweep at 0.3-1.2 Hz, 1-4 ms deep, plus a small 6.1 Hz shimmer like the original circuits.
  - BBD anti-alias and reconstruction lowpass filters, and wet-path soft saturation.
  - Placed after Engine A and before master saturation.
- **Master bus:** asymmetric tape saturation (0-12 dB, default 2.5 dB) with HF softening and a DC blocker, then a 1.5 ms look-ahead soft limiter at a -0.1 dBFS ceiling. The latency is reported to the host.
- **Per-note voice system:** see the "FL Studio" section below for why this matters.
  - Host-independent `NoteKey` API: `noteOn`, `noteOff`, `setNotePitchBend`, `setNotePressure`, `setNoteTimbre`, `setNotePan`, `setNoteVolume`.
  - Each voice smooths its own bend (5 ms), pressure, timbre, pan and volume.
  - Aftertouch drives this note's filter cutoff and this note's vibrato depth only.
- **MPE:** lower zone with a ±48 st per-note bend range and a ±2 st master channel. MPE Configuration Messages are honoured, and polyphonic aftertouch maps to per-note pressure. Turning MPE off falls back to standard per-channel MIDI.
- **Parameters:** 30 automatable parameters, all smoothed. Filter cutoff is smoothed in the log domain.
- **Presets:** "Solina Strings 77" and "Vapor Strings" are human-readable `.preset` XML files. They are exposed to hosts as programs, and you can save your own user presets.
- **UI:** single page, resizable 60-200% with a fixed aspect ratio, all vector so it is HiDPI-crisp. Dark, warm theme with a bow-over-strings logo.

## Verified (Linux build box)

- `JousimiesRenderTests`: all checks pass.
  - Per-note slide: E4 glides +12 st inside a C-E-G chord while C4 and G4 deviate by **0.000 st**.
  - ±48 st range: measured from the rendered audio, every bend is within 0.03 cents of the target.
  - Two voices on the same key bend in opposite directions at the same time.
  - Drift stays within ±4 cents, and the two voices' walks are uncorrelated (r ≈ 0.26).
  - 24 notes into 16 voices: the 16 newest notes sound and there are no discontinuities.
  - The limiter holds -0.1 dBFS under +12 dB drive, +6 dB output and 16 voices at full velocity.
  - CPU: 16 voices with ensemble and master use **about 3% of one core** (container CPU, 48 kHz).
- `pluginval` at strictness level 7 passes on the VST3: state, automation, parameter fuzzing, thread safety, bus layouts and the Steinberg vst3 validator.
- Windows and macOS have **not** been built yet. The CMake is set up for both (Universal Binary on macOS, static MSVC runtime on Windows), but it needs a Windows or Mac machine, or CI.

## FL Studio: important finding

Image-Line's knowledge base says VST plugins receive **only per-note velocity**
from the FL Piano Roll. Slide notes and per-note automation of pan, release and
Mod X/Y are exclusive to **native FL Studio plugins**. The only per-note
data a VST can get is polyphonic aftertouch, through the wrapper option "Send MOD X as polyphonic aftertouch". This plugin already supports that.
(Source: https://support.image-line.com/action/knowledgebase/?ans=592)

Consequences:

1. Per-note slides in FL Studio **cannot** be proven with the VST3 build. FL
   does not send them to any third-party VST3, whatever the plugin implements.
2. Your requirement (independent per-note bends in FL) therefore needs the
   **FL Studio native plugin** built with the FL Studio SDK. The SDK ships
   with FL Studio, in `FL Studio/Plugins/SDK`.
3. The engine was designed for this. The FL native wrapper will create one
   engine voice per FL voice handle and write FL's per-voice pitch, pan,
   volume and release straight into `setNotePitchBend` / `setNotePan` /
   `setNoteVolume` / `noteOff(releaseVelocity)` for that handle only. Nothing
   in the engine can apply a bend globally.
4. The FL SDK is proprietary (Image-Line). It is free to use for FL plugins,
   but check its redistribution terms before you open-source the FL wrapper.

## VST3 Note Expression

JUCE 8's VST3 wrapper drops `kNoteExpressionValueEvent`. You can see this in
`juce_VST3Common.h` in JUCE 8.0.10. Stage 3 adds a small patch to the wrapper
that advertises the Tuning, Volume, Pan, Brightness and Pressure note
expressions and forwards them by note id to the same `NoteKey` API. Until
then, VST3 hosts get per-note expression through MPE (Bitwig, Cubase 12+,
Studio One, Ableton Live 11+, Reaper).

## Deviations from the brief (deliberate)

- **The filter is a custom ladder rather than `juce::dsp::LadderFilter`.** JUCE's
  ladder smooths its cutoff over a fixed 50 ms, which smears filter envelopes
  and per-note aftertouch. Keeping `Source/DSP` JUCE-free also lets the FL
  native wrapper reuse the engine directly.
- **The amp attack and release knobs go beyond the 80-800 ms and 0.4-2 s ranges.**
  The defaults and the string presets stay inside those ranges, but "Glass Pad" needs a 4 s release.

## Licensing of dependencies

- JUCE 8: the free Starter tier covers freeware distribution, and JUCE 8 has no
  splash-screen requirement. Check the JUCE EULA before release.
- VST3 SDK: MIT licence since VST 3.8 (October 2025).
- No networking. `JUCE_USE_CURL=0`, `JUCE_WEB_BROWSER=0` and `JUCE_REPORT_APP_USAGE=0`.
