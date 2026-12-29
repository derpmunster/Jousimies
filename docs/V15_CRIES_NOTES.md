# Cries: the voices of the hits (`Source/DSP/Cries.h`)

They take the place of `Shouts.h`, which the owner turned down ("sounds more like a crow", "these should be tonal sounds that can be played"). A key is a note here: the pitch is on the key soon after it starts and stays there. Built twice: the first ones passed every blind test there was and still failed the owner's ears ("way too guttural and granular, clearly machine-made, there is a synthetic drony rasp"). This is about the second ones; what was wrong with the first is under "What the first tests had missed".

## What sings
- The pulse, the mouth and the life of the approved soloists of the chants (`VoicesChoir.h`, `ChantMouth.h`, `ChantLife.h`), at full force: folds that shut harder, a jaw that drops for Eh and Ee (`kJaw`: closed ones bleat like sheep when they are shouted, Oh and Oo stay round), a ring from 2 kHz on (`kRings`).
- A performance in every note: it comes from under the key (Scoop), goes a little past it and settles, swells, gets a vibrato that grows, and falls away from the key when it ends (Fall): first the pitch, then the loudness. Every figure is drawn anew for each note, around what is this singer's own. Real shouts were measured for it (400): they rise 1.5 to 3.6 semitones in the first fifth, and fall 3 to 7 in the last third.
- The tear of screams, growls and shrieks: noise in the time of the folds, in every band by itself, which falls off towards the top as fast as the voice does (two poles at `kTearTo`), and a pitch and a loudness that differ a little from swing to swing. No tone under the note. Low keys have less of the noise (`kTearLess`): fewer swings a second carry the voice there, and it drowned. The slow part of what is uneven is taken out (`kWildEvens`): it carried a torn note up to 88 cents off its key.
- A shriek goes over into the head voice on its way up (`kHead`, from 280 Hz on): its first overtone carries it there, 12 dB over the next for a man and 14 for a woman. So it is with recorded ones (24 of men, 16 of women between 430 and 640 Hz), whatever their mouths do; ours had 14 dB less there than the second and were heard as an echo sounder. Screams on Ah have none of it, nor have the recorded ones.
- One to four people are the takes of one voice, on top of each other as on records; more are a crowd, all of them up to 0.8 semitones beside the key (`kApart`). In tune with each other they are an organ.
- A gasp: breath in, the voice catches on the note, breath out. It is over by itself.
- Where the strings strike a chord with them, up to four people sing the note of the key alone (`kTakes`, `strikeKey` in `JousimiesEngine.h`): a hero over the hit, not five of him.

## How they are judged
Recordings are measured, never heard and never shipped: 27 metal singers (EMVD), the belts and long notes of 20 singers (VocalSet), 50 people who are very loud (AVID), game voices and 400 short shouts. A voice is learned from all of them together, never from one.
1. **What a listening program hears** (a public network that names 527 kinds of sound, CNN14 of PANNs; not in the repository). Of every sound: how much of it is a person, how much a machine or an animal, and how far it lies from the recorded ones, 1 being as far as one of those people from the others.
2. **How the bands move** (`grain`): in a recorded voice every band goes up and down by itself; what goes up and down together is one buzz that is shaken.
3. **How loud the bands are** against each other, kind by kind.
4. `gate.py`: on the key within 20 cents (30 for torn voices), a scale, a slide, a triad, no clicks. All kinds pass but for one belt in eight on high keys (22 to 26 cents), and the settled part of a growl, which is too low for the program that follows the pitch: measured by its overtones it is on its key (render test 41).
5. `near.py` and `rough.py` ask a small program whether it can tell ours from recorded ones. They are right when they say no; their yes is worth little (see below).

| How far from the recorded ones (1: as those people from each other) | man, first | man, now | woman, first | woman, now |
|---|---|---|---|---|
| Belt, alone | 1.20 | 0.95 | 1.21 | 1.00 |
| Scream, four takes | 1.29 | 1.04 | 0.79 | 0.80 |
| Growl, four takes | 1.67 | 1.28 | (no measure) | (no measure) |
| Shriek, four takes | 1.51 | 1.41 | 1.31 | 0.90 |

(The first ones alone, Grit 80 %; the ones of now as the presets have them, Grit 60 to 65 %. A man's shriek was at 1.24 before it had its head voice; with it the overtones are those of the recorded ones, and the program hears a person in it twice as often.) Heard as people: 19 to 118 % in the first presets, 76 % on average now; as machines and animals 25 % before, 8 now (the shares of several names of the program add up, so a hundred is no limit).

## What the first tests had missed
- All bands of a note trembled together, 0.5 of it in common against 0.02 to 0.1 in recorded voices: the grain.
- Steady tones between the overtones, from false folds locked to every second swing: the drone.
- Noise at the top: a recorded growl has 25 dB less from 2 to 3 kHz than at its loudest, a scream 18, and both 25 to 30 dB less at 5 kHz. Ours had 8, 11 and 10 to 13: the rasp. It is the last thing that was found, because the program heard torn voices as people long before they were right.
- A hall makes sighs of growls: the noise rings on. So growls in large halls have less Grit.

## In the synth
- Every note is made as loud as the next when it begins: what its own throat lets out of its own spectrum is worked out (`seat`, `ChantMouth::passes`).
- Load while they sound (`bench blow`, the costliest half second): one key 1.6 % of a core alone, 2 to 5 % for a crowd, at most 10 % with a strike of the strings; four keys at most 22 %.
- Vibrato is the choir's control times 3.5 (up to 70 cents): people who belt swing far wider than a choir. At nothing they still have 35 cents of it (`kShakes`): nobody holds a note at full force quite straight.
- Presets: forty, in the category Cinematic Hits (`VOICE_HITS`), and one of strings and shouters, behind the string hits (`late` 8), so that `--last 41` levels only them. What makes a hit of a lone voice there: a strike of the strings under it, two to four takes, a hall.
- What a crowd says matters: Hah, Yah, Oh and Hoh are heard as people at once; Ay is a sheep, a short Heh of a woman an owl.
