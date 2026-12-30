# Cries: the voices of the hits (`Source/DSP/Cries.h`)

They take the place of `Shouts.h`, which the owner turned down ("sounds more like a crow", "these should be tonal sounds that can be played"). A key is a note here: the pitch is on the key soon after it starts and stays there. Built six times. The first ones passed every blind test there was and still failed the owner's ears ("way too guttural and granular, clearly machine-made, there is a synthetic drony rasp"); the second ones were "better, the hiss/guttural drone is still there"; of the third ones six of fifteen were approved as they were, and the others had to be "fiercer still", less hollow, or less pitchy. One of the fourth ones and one of the fifth were approved after them; the rest still had grain in them and began too softly. This is about the sixth ones; what was wrong before is under "What the tests had missed". The eight (Leading Man Belt, Hero's Call, Trailer Crowd Hit, Strike Hah, Raid Horde, Startled Gasp, Lone Woman Cries, Death Growl) must keep every sample of their voices.

## What sings
- The pulse, the mouth and the life of the approved soloists of the chants (`VoicesChoir.h`, `ChantMouth.h`, `ChantLife.h`), at full force: folds that shut harder, a jaw that drops for Eh and Ee (`kJaw`: closed ones bleat like sheep when they are shouted, Oh and Oo stay round), an Ah that is wide and in front (`kFronts`, `kWiden`), a ring from 2 kHz on (`kRings`).
- Three postures: who belts, who growls, and everybody else (`set`, six figures a constant: his and hers of each). What makes a belt angry is fitted to fifty people who sing and shout in anger, overtone by overtone; a growl to 25 growlers. A growler's mouth is nothing like a singer's: it is long and covered, its first resonance near 400 Hz, and from 1.3 kHz up it is 25 to 35 dB under its loudest.
- A performance in every note: it comes from under the key (Scoop), goes a little past it and settles, swells, gets a vibrato that grows, and falls away from the key when it ends (Fall): first the pitch, then the loudness. Every figure is drawn anew for each note, around what is this singer's own. Real shouts were measured for it (400): they rise 1.5 to 3.6 semitones in the first fifth, and fall 3 to 7 in the last third. An angry voice is fierce from its first moment: the mouth is open and the tone bright before the note has landed (`kAtOnce`), and the voice is torn for its first tenth of a second (`kAnger`), also in a belt without Grit.
- How fierce a voice is (`voiceCryFierce`; `bite` in the code) is a matter of its own, apart from Grit. Recorded people who get angrier get sharper and louder, not rougher: the folds snap shut faster (`kBiteClears`, `kBiteSnaps`), more of the top comes with it (`kBiteTops`), the ring is stronger (`kBiteRings`) and the teeth show (`kBiteFronts`); the first moment is harder (`kBiteHits`) and a crowd comes in closer together (`kBiteAtOnce`). It tears nothing: that is Grit's alone, and from Fierce .25 on even the trace of anger that stays in a held belt (`kAngerStays`) is gone from a growl (`kBiteStills`). At nothing none of it leaves a trace.
- The uppermost of a fierce voice frays (`frays`; growls were settled before and do not). Up there recorded people are air more than voice, 5 to 12 dB weaker than ours were, and no swing of theirs is a copy of the last. So the folds are heard up to `kTopHz` (4.7 kHz of a man who belts, 5 of a scream, 5.5 of a shriek) and round off there (`kTopRound`), and the air that rushes through them goes on alone (`kTopAir`, `kTopRush`), as loud as the voice is at that moment. While a note is held a little of its tear stays (`kFraysStays`), and every overtone comes and goes by itself, ten times a second (`kRestless`): a voice in which nothing moves is a machine. A crowd has neither (`kFewOf`): its people rub against each other, and that is unrest enough. And nothing drives a fierce voice into distortion any more: `kBiteDrive` is left to the growls alone.
- How clearly the word begins (`voiceCryDiction`, the last parameter), fitted to fifty very loud people. A Y stays where it is for 50 ms with the voice already there, a little under it (`kStaysClear`, `kUnderClear`), and opens into its vowel in 80 more (`kOpensClear`); an H takes 55 ms, not 28 (`kAitchClear`), and is louder in a scream or a shriek (`kAitchLouder`); the voice is there within 20 (`kRisesClear`), and its blow is 3 dB harder (`kLeansClear`). However short the key, the word is said (`said`). A gasp has no word. At nothing none of it leaves a trace.
- Vibrato is one of pitch and loudness (`kPulses`): 42 to 48 cents to either side in the presets of solo belts, as in recorded people (39 men, 45 women, median). Twice that was "too much pitchiness". Of a woman who belts alone even that was still "some of the pitchiness" too much. What was heard was not the vibrato alone but the way into the note, 35 cents over it in the first half second: so she strays half as far as others (`kStrays`: her offset, her wander, and the overshoot by its square), and stands within 16 cents of her note with 8 of vibrato. The quick tremble of the folds stays, or she becomes a trumpet.
- How still they hold a note (`voiceCrySteady`): the pitch gives up vibrato (`kSteadyShakes`), wander and tremble, a crowd most of all, whose singers come closer to the key as well (`kSteady`, his takes and a crowd). What the vibrato gives up the loudness takes: the takes of one voice swell and give way as one, at the speed of the vibrato (`kTogether`; a tenth of a dB for each cent is a swell, a quarter makes a wind instrument of her). Two takes that are equally loud rub against each other, and where they cancel the pitch jumps by a semitone for a moment; so with Steady the others stand behind the first (`kBehind`). Few fierce voices are held much stiller by it than others (`kFraysSteady`, `kFraysShakes`). At nothing none of it leaves a trace.
- The tear of screams, growls and shrieks (`tears`): every overtone has an unrest of its own, hardly any near the note and more the further up, and takes the power for it from itself. No noise is added anywhere. Up to `kCleanTo` Hertz the overtones stay clean; above middle C a note gets no dirtier (`kCleanMost`). A slower throat above the folds shuts on all of them every few swings, never twice alike (`kSlow`).
- A shriek goes over into the head voice on its way up (`kHead`, from 280 Hz on): its first overtone carries it there. Screams on Ah have none of it, nor have the recorded ones.
- One to four people are the takes of one voice, on top of each other as on records; more are a crowd, all of them up to 0.3 semitones beside the key (`kApart`).
- A gasp: breath in, the voice catches on the note, and it dies away for a second and more: first the voice, then the breath, through a mouth that slowly comes to rest (`kGaspFalls`, `kGaspAfter`, `kGaspShuts`).
- No instrument plays with them: the owner heard the strike of the strings under the second ones as a piano, "remove from all". Only Strike and Shout has strings, one of the string hits. There up to four people sing the note of the key alone (`kTakes`, `strikeKey` in `JousimiesEngine.h`), so a lone singer who is added to a string hit is a hero over the chord, not five of him.

## How they are judged
Recordings are measured, never heard and never shipped: 27 metal singers (EMVD), the belts and long notes of 20 singers (VocalSet), actors who sing and speak in anger (RAVDESS), 50 people who are very loud (AVID), cries (VIVAE), game voices and 400 short shouts. A voice is learned from all of them together, never from one.
1. **Overtone by overtone, band by band**, by pitch: how loud every one of them is, and how much stands beside it, against the recorded ones. This found what the owner heard; the next ones did not.
2. **What a listening program hears** (a public network that names 527 kinds of sound, CNN14 of PANNs; not in the repository). Of every sound: how much of it is a person, how much a machine or an animal, and how far it lies from the recorded ones, 1 being as far as one of those people from the others.
3. **How the bands move**: in a recorded voice every band goes up and down by itself; what goes up and down together is one buzz that is shaken.
4. **How much the whole trembles** 16 to 128 times a second, loud bands counting more (in percent): what the owner calls granular. Of all figures that were tried on the sounds of four rounds and on what was said about each, this one and the same of every band by itself went with the words best. Approved ones have 6 to 12.
5. **What a speech recognizer writes** (Whisper, the small English one; not in the repository). For the fifth ones it wrote "Da da da" (Metal Scream), "(gah, gah, gah)" (Woman), "(vocalizing)" and "(buzzing)" (Black Shriek, Battle Line, Showstopper Ensemble). For the sixth it writes "Ya" or "Yeah", nearly at every key. How a word is spelled in the ears of others is worth more than its two resonances: Wah and Woh are "La" to it, so there are none.
6. On the key within 20 cents (30 for torn voices), a scale, a slide, a triad, no clicks (`gate.py`; render test 41).
7. A small program that is asked whether it can tell ours from recorded ones is right when it says no; its yes is worth little.

| Away from the recorded ones | second ones | third ones | now |
|---|---|---|---|
| Belts, overtones 1 to 16: man, woman | 6.6, 4.9 dB | 4.3, 4.5 dB | the same |
| Growl of a man, thirds of an octave from 200 Hz up | 9.6 dB | 2.4 dB | no hole at 1.3 to 2 kHz any more |
| Death Growl, as the listening program has it, against 11 growlers | | 1.23 | 0.96 |

| What the ear makes of it: sharpness (acum), roughness (asper), trembling of the whole | third ones | fourth ones | now | recorded |
|---|---|---|---|---|
| Metal Scream | 1.17, 0.11, 14 % | 1.60, 0.17, 18 % | 1.57, 0.05, 9 % | 1.48, 0.18 |
| Metal Scream, Woman | 1.29, , 13 % | 1.63, , 15 % | 1.62, 0.04, 10 % | |
| Black Shriek | 1.33, 0.07, 14 % | 1.62, 0.19, 18 % | 1.62, 0.07, 10 % | 1.53, 0.46 |
| Death Growl | 0.96, 0.21 | 1.29, 0.14, 11 % | 1.29, 0.15, 11 % | |
| Battle Line | 1.39, 0.08, 8 % | 1.52, 0.07, 9 % | 1.52, 0.09, 6 % | |
| Showstopper Ensemble | 1.54, 0.07 | 1.62, 0.07, 10 % | 1.62, 0.05, 7 % | |
| Lady with an Edge | 1.56, 0.12 | 1.65, 0.02, 5 % | 1.65, 0.02, 5 % | |

("Now" is the fifth ones there.) The sixth against them, on three keys of the listening page, in their halls:

| | sharpness | every band trembles | the whole | above 5.2 kHz | the first 0.3 s, 1.5 to 6 kHz, over the held note |
|---|---|---|---|---|---|
| Metal Scream | 1.53, now 1.47 | 29 %, now 20 | 10.5 %, now 6.3 | | 7.8 dB, now 12.3 |
| Metal Scream, Woman | 1.67, 1.57 | 29, 18 | 10.0, 5.0 | | 4.6, 5.9 |
| Black Shriek | 1.62, 1.55 | 30, 19 | 9.9, 6.0 | | 0.1, 4.5 |
| Battle Line | 1.51, 1.41 | 21, 19 | 6.4, 6.3 | | 6.9, 11.2 |
| Showstopper Ensemble | 1.60, 1.51 | 26, 20 | 8.3, 5.3 | | 5.5, 9.0 |
| Leading Lady Belt | 1.68, 1.54 | 15, 12 | 5.4, 3.6 | 10 % of her loudness, now 7 | 2.8, 4.4 |
| Lady with an Edge | 1.69, 1.48 | 14, 14 | 4.8, 3.9 | 11 %, now 8 (recorded women 5 to 7) | 1.8, 3.2 |

Leading Man Belt and Hero's Call, both approved, tremble by 22 and 23 % in every band and by 7 and 8 as a whole. The pitch of Leading Lady Belt stays within 13 cents of its middle for 95 % of a held note; it was 25.

They are also louder at the same power (54 sone for Metal Scream, it was 42): what is fierce fills more of the ear.

A crowd is further away than anybody alone, and a shriek further than a scream (1.5 for a man): no recorded one stands in for a crowd, and few shriek on a note.

## What the tests had missed
The first ones:
- All bands of a note trembled together, 0.5 of it in common against 0.02 to 0.1 in recorded voices: the grain.
- Steady tones between the overtones, from false folds locked to every second swing: the drone.
- Noise at the top, 10 to 17 dB more than recorded ones have from 2 to 5 kHz: the rasp.

The second ones:
- The tear was noise beside the voice, in the time of the folds. However well its color fitted, noise in a place of its own is heard as hiss, and most on high notes, where the overtones are far apart: at 554 Hz the third and fourth had 9.7 dB more beside them than in them; recorded ones have 1.7, ours have 4.9 now.
- The slow throat was too regular: 0.32 to 0.50 of the movement of all bands in common; it is half as deep now.
- Growls had a singer's mouth with a dark voice in it, and were then made as loud as any other note: that lifted their breath until it was the loudest thing in them, 25 dB above recorded ones at 3 kHz. Their hiss was this breath, not the tear. Whoever makes a source darker has to look at what the evening out does to all that is not the source.
- With less vibrato the belts were heard as sheep. Not because of the vibrato: put into a recorded voice, the same movements were a person. Their first overtone was 17 dB too weak near 250 Hz, and 640 to 1,300 Hz 9 to 13 dB too strong.

The third ones (six approved, nine not):
- "Fiercer": they were as torn as recorded screams on the whole, but not where it is heard. Against 15 people who scream, everything from 3 kHz up was 7 to 19 dB too weak and the lowest overtone 7 dB too clean, so the listening program had Metal Scream as a chant, as it has a monk; and it began softly, with its first 20 ms 10 dB under the rest. All of that is Fierce now: from 4 kHz up they are within 5 dB of the recorded ones.
- "Hollowness" of the growl: a hole from 1.3 to 2 kHz, 12 to 19 dB deeper than in 25 growlers, and hardly anything above 4 kHz. Oh with a growler's mouth has no second resonance there; Ah has. A little breath goes with a chorus of growlers too (`kGrowlBlows`).
- "Granular": Lady with an Edge had Grit. In a belt it is heard as grain, not as anger: 14 to 17 % of trembling from 15 to 70 Hz, now 3 to 5. Her edge is Fierce.

The fourth ones (seven approved, eight not; "fierceness ok"):
- "Granular", of all three metal voices and of the two crowds: Fierce tore them deeper, as it does in recorded screams, and the whole voice trembled a third more than in the third ones (18 % against 14). In the crowds it was the Grit they had been given (every band 24 to 30 %). Recorded screamers tremble more than ours ever did; but the calmer of them are themselves heard as music, and so are ours now. Nobody asked for more of it, in four rounds.
- "A granular drone in the sustain" of Lady with an Edge, who had no Grit at all: the anger that stays in every belt (`kAngerStays`), 0.08 of a tear under a bright voice. Without it the noise between her overtones is 5 dB lower on low keys and 7 on high ones, and she trembles less than any approved voice.
- "Pitchiness on the sustain": of a crowd its singers beside the key and their vibratos, of the growlers their wander, of Leading Lady Belt mostly her two takes, which jump where they cancel (2.3 % of the time, 0.8 now).

The fifth ones (eight approved, seven not: "getting closer, fix granularity, stronger sounding at start"):
- "Granular", and of Lady with an Edge "a machine-like granular presence": every sound that was called so had Fierce, and none without it was. She hardly trembles, so it was not that. In a spectrogram of her long notes the overtones stood like a fence up to 10 kHz, every swing a copy of the last, louder than anybody has them. And `kBiteDrive`, one figure over the top for every voice, put ticks up there at every swing.
- "Subdued": there was a Yah, but its Y was over in 20 ms and as loud as its vowel. No recognizer heard one either.
- Two takes beat, 16 to 40 times a second from 2.5 kHz up, and nearly twice as much as two recorded women do; Steady puts the second behind the first, and at .5 a quarter of it is gone. That is not what was heard, though: Lone Woman Cries, approved, has more of it than anybody.
- The unrest that makes one voice alive makes a crowd granular: every band of Showstopper Ensemble trembled by 21 % with it, and by 16 without.

What was tried for Fierce and thrown away:
- More brightness alone makes a sheep of a man, and cleaner overtones under it a monk or a sheep (126 and a "far" of 2.2 for a Metal Scream). Fierce is bright, torn and hard at once or not at all.
- The teeth of a whole crowd at the same place are a second resonance of its own at 1.6 kHz: everybody shows them another way (`kBiteFronts`).
- A voice driven far over the top (`kBiteDrive` .35) is nearly clipped and no longer anybody. .12 seemed to do no harm; it was the ticks of the fifth ones.
- A low-pass for the uppermost of 12 dB an octave from 5 kHz with one pole at a time: it dulls 2.5 to 5 kHz, where the fierceness is. So it is a filter with a corner (`top1`, `top2`). And with too much air in their place (`kTopAir` 3 for a shriek) it is louder up there than it was.

Always:
- One draw of chance to a statement. Of two in one expression the compiler chooses which comes first: one such line (`q.from`, how far under the note a voice starts) made Windows sing other takes than the page the owner approved them on, up to 1.8 dB louder or softer. `tools/bench/draws.py` finds them, and render test 41 a measures three approved voices against what they were here.
- A figure of `Turn` or `Row` that is never set is nothing here and may be anything on another machine: two of them were left over once, and only reading the code again found them. `-ftrivial-auto-var-init=pattern` on `tools/bench/hash_presets.cpp` must give the same hashes as without it: run it after a change to the engine.
- In a dry room a woman who sings alone is heard as a goat or a sheep more often than in a hall, and one take of her more often than two. So she has a hall, and stands there twice. How far she slides up into her note matters as much: straight on it she is an instrument, from 1.75 semitones under it (Scoop .35) a person.
- A short bright note that rises and falls again is a sheep's, whoever sings it. Fall is what does it: at .2 half of the short notes of Metal Scream were heard as a sheep once its tear was calmer, at .05 none. So screams, shrieks and high belts that are fierce hardly fall, and say Yah rather than Ah.
- What a crowd says matters: Hah, Yah, Oh and Hoh are heard as people at once; Ay is a sheep, a short Heh of a woman an owl. A shriek on Yah, clearly spoken, is twice as much of a person as on Hah. Which singer it is matters as much: `cast.py` tries them all.
- A hall makes sighs of growls and a steam whistle of the torn shrieks of women: what is torn rings on. So growls in large halls have less Grit, and those shrieks half of Fierce.
- Whoever is made too still is an instrument. Leading Lady Belt on Ah was a person with Steady at .35, half of one at .5, and a flute at .8. What she says at the start decides it as well: on Yeah, fierce and clearly spoken, she is a person at .7. Metal Scream, Woman became a steam whistle above C5 (key 72) once her tear was calmer: the ear took her for a person up there again when she slid up into the note from further below (Scoop .55, not .25). More vibrato did next to nothing for it, nor did another singer, another head or more takes.

## In the synth
- Every note is made as loud as the next when it begins: what its own throat lets out of its own spectrum is worked out (`seat`, `ChantMouth::passes`).
- Load while they sound (`bench blow`, the costliest half second): one key 1 to 5 % of a core for most, 7 to 11 % for the largest crowds; four keys at most 28 %. In a crowd the uppermost overtones of the tear are left out (`kSidesTo`).
- Fierce and Grit share a row of the tab Hits. Grit says how torn a voice is, Fierce how angry: on a voice that is not torn it adds 4 to 7 dB to the first moment and half a dB between 2 and 5 kHz (such a belt is fitted to angry people and stands at the edge already), on one that is torn 1 to 4 dB there; above 6.5 kHz it adds nothing (render test 41). Steady and Diction stand under them, Scoop and Fall share the row between.
- Vibrato is the choir's control times 3.5. At nothing they still have 10 cents of it (`kShakes`): nobody holds a note at full force quite straight.
- Presets: forty, in the category Cinematic Hits (`VOICE_HITS`), and one of strings and shouters, behind the string hits (`late` 8), so that `--last 41` levels only them.
- The measuring scripts and the recordings are not in the repository; `tools/bench/cries/cry.cpp` plays single notes with any constant changed (`kName=value`).
