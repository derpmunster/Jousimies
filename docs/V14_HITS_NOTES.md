# Cinematic hits

`Source/DSP/Hits.h`; render test 41. Vaskikas has the same three controls, and the hit of the full orchestra.

**Three controls,** the last three parameters, on the tab Hits of the envelopes.

- `hitChord` (One key strikes): one note, octaves, open fifth, minor, major, cluster. Every note of the chord is a voice with a key of its own (the engine's Struck table says whose it is), so pitch bend, pressure and volume of the key reach all of them, and all go with it. They are apart by a few milliseconds and a little in level, never twice alike. New chords only at the end of the list.
- `hitOneShot`: the key only strikes. The note goes after Attack and Decay of the volume envelope, however long the key is held.
- `hitTail`: a hall behind the hit, in front of the effects. It is dry at nothing and rings longer the further it is turned.

At one note, off and nothing, not a sample is different: `tools/bench/hash_presets.cpp` gives the 1,275 presets before the hits the same sums.

**The presets** are at the end of `tools/make_presets.py`. They are leveled as one hard key, struck six times (`Tests/PresetStats.h`), where the others are leveled as chords.

**Voices that shout.** A first engine (`Source/DSP/Shouts.h`) was turned down by the owner on 29 Dec 2026: not human, not tonal enough to be played. It has no parameters and no presets (`VOICES_READY` in the script), and is replaced by the voices of the next prompt.
