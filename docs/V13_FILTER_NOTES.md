# Cutoff on everybody, and the filter types

> **Read this first.** "At the end" was true when written: parameters have been added behind the filter type since. New kinds shift old automation: [parameters](playbooks/parameters.md#add-a-choice-to-a-list).

`Source/DSP/ToneFilter.h`; render test 40, MIDI test 12.

**What was wrong.** Up to 1.2.0 the singers of the Voices engine never got Cutoff, Resonance, Key follow or the filter envelope: `PerNoteVoice::sing` handed them only what pressure, brightness and the matrix add to the cutoff, and that makes them sing louder. 302 factory presets sing that way. They were made and approved like that, with cutoffs from 1.8 to 12.9 kHz that nobody heard.

**Home.** So a singer's low-pass is measured from where the preset has Cutoff, its home (`cutoffHomeHz`). There it rests and every sample is what it was. It is not a parameter: it is the property `cutoffHome` of a project and the attribute of the same name of a saved preset. Where it is missing (the factory bank, everything from before) it is the Cutoff that is stored beside it, so older songs sound as they did, whatever their knob says.

- Below home the filter goes from open to 40 Hz at the left end of the knob, along the whole way that is left. It starts from 4 kHz, not from the number on the knob: most of a voice lies below 3 kHz, and a filter that begins at 12 kHz is not heard for two octaves.
- Above home everything over 2 kHz comes up, 9 dB at the right end.
- Envelope, velocity, key follow, pressure and matrix move that filter as soon as it closes (all of them an octave below home). Envelope and velocity close it from where the knob has it and do not open it further, so the knob is heard however large the envelope is.
- Bowshots automation, pressure and Mod X on the singers do what they did, until Cutoff is turned.

**Type** (`filterType`, parameter 361, at the end). Low-pass 24 dB is the ladder of `LadderFilter.h`, unchanged. The others are a state variable filter. New kinds only at the end of `FilterType`.

- String machine: every type. Classic choir: its saws keep their gentle low-pass with both low-passes, and go through the others.
- Singers: every type; the low-passes with a home, the others at the frequency that Cutoff names.
- Acoustic engine: Cutoff is how bright the bow may get, and both low-passes leave it at that. With another type the bow is as bright as it gets and the note goes through the filter.
- No setting is silent: a band-pass and a high-pass never leave the note altogether (`filterStandsAt`).
- Another type comes in after a few milliseconds of silence, without a click.

**Per note.** Every note has its own filter, as its envelope and pressure are its own. A singer's note is rendered into a stage of its own, filtered there row by row, and added to everybody's. At rest none of that is done.

**Players over the string machine.** All 46 presets that mix layers (18 with Machine under the bows, 20 choirs with strings under them, 8 with bows and singers) were played at eleven settings, layer by layer. The choirs hold together: their layers drift 9 dB apart at most, half way down. The bows did not: as Cutoff closed they fell up to 34 dB further than the machine beneath them, whose filter never closes below the note, and up to 24 dB further than singers. Now a low-pass below home leaves them their lowest overtones as well (`kStaysHeard` in `PerNoteVoice.h`) and lifts them by half a dB per octave: the layers stay within 7 dB of where the preset has them, in most within 5 (Strokes over Pad: 8, half way down). At home not a sample is different, and players without machine or singers follow Cutoff as before. Render test 40 d.
