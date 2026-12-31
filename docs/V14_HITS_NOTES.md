# Cinematic hits

> **Read this first.** "The last three parameters" was true when written: the eleven of the cries stand behind them now. New chords shift old automation once 1.4.0 is released: [parameters](playbooks/parameters.md#add-a-choice-to-a-list).

`Source/DSP/Hits.h`; render test 41. Vaskikas has the same three controls, and the hit of the full orchestra.

**Three controls,** the last three parameters, on the tab Hits of the envelopes.

- `hitChord` (One key strikes): one note, octaves, open fifth, minor, major, cluster. Every note of the chord is a voice with a key of its own (the engine's Struck table says whose it is), so pitch bend, pressure and volume of the key reach all of them, and all go with it. They are apart by a few milliseconds and a little in level, never twice alike. New chords only at the end of the list.
- `hitOneShot`: the key only strikes. The note goes after Attack and Decay of the volume envelope, however long the key is held.
- `hitTail`: a hall behind the hit, in front of the effects. It is dry at nothing and rings longer the further it is turned.

At one note, off and nothing, not a sample is different: `tools/bench/hash_presets.cpp` gives the 1,275 presets before the hits the same sums.

**The presets** are at the end of `tools/make_presets.py`. They are leveled as one hard key, struck six times (`Tests/PresetStats.h`), where the others are leveled as chords.

**Voices that cry out.** `Source/DSP/Cries.h`, see `docs/V15_CRIES_NOTES.md`. A first engine (Shouts.h) was turned down by the owner on 29 Dec 2026, not human and not tonal enough to be played, and is gone.

**One blow of one section.** Keys struck within 60 ms are one blow (`strikeKey`, `blowAge`), where a key plays a chord of the Acoustic engine: the first key has all of its players, each note of the others two in front and at most four behind them, and two singers with two behind them where a choir sings along (`PerNoteVoice::shareChairs`). Four keys then have twice the players of one, not four times, and are as loud as four that were struck alone (within 1 dB, render test 41 g). A key that comes later has all of its players again. One key at a time is sample for sample what it was for all 64 (`hash_presets .. keys`), and every clip anybody has heard so far played one key at a time. The hits of voices do not share: they are light.

**Load.** Measure a hit with the `blow` mode of the bench, half a second at a time: `cpu` has the average of ten seconds, nearly all of them silent, and makes a hit look five times lighter than it is. At the blow (29 Dec 2026, a slow shared machine of 2.1 GHz, so the figures move by a third) one key takes up to 27 % of a core and 59 of the 64 stay under 15 %. Four keys took up to 72 % before they shared their players and take up to 43 % now (Last Chord), about 40 % less all in all; only Last Chord and Low Cluster Blow (40 %) are still over the aim of 35 %. What is left has no large piece: strokes, held notes, singers, boxes and the stage are a tenth to a fifth each.
