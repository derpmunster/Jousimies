# The chants of the choir (0.8.0)

> **Read this first.** "At the end of the list" and "the last parameter" were true when written. New chants go to the end of a list that is full: [parameters](playbooks/parameters.md#add-a-choice-to-a-list).

A key can sing a word: one of 96 short chants of one or two syllables, 48 in Latin and 48 in Elvish, sung by one trained
singer or by the whole choir of 0.7.0 ([V07_CHOIR_NOTES.md](V07_CHOIR_NOTES.md)) and over by itself a moment later. Or it holds
one of five vowels for as long as it is down. A sound has up to sixteen of these. They are sung in turn, as a verse, or every note says
by its colour which one it is, and four voices sing four words at once. Seven kinds of voices sing them, from the bass to the soprano, in
six registers, from vocal fry to the whistle voice. A robot can say the same words. It is synthesis like everything else in here.

"Starts with" puts one consonant in front of a held vowel, and a stab lasts as long as its key. A chant is another thing:
its consonants stand between two vowels or at the end as well, every sound in it has a time, and it stops the way a
breath does.

## The words

| Latin | |
|---|---|
| Creed | Resu, Domi, Incar, Lumi |
| Triumph | Glori, Victo, Magni, Regna, Omni, Fortu, Exul, Credo |
| Light | Sanctu, Hosa, Lauda, Stella, Caeli, Alle, Bene, Salve |
| Dark | Mise, Dies, Irae, Lacri, Morti, Tene, Noctu, Libe |
| Calm | Kyri, Agnu, Pace, Aeter, Requi, Dona, Ave, Amen |
| One syllable | Rex, Lux, Pax, Nox, Vox, Crux, Sol, Mors, Cor, Sanc, Glo, Dom |

They are sung as in church: pure vowels, a rolled R, C before E and I as "ch", GN as "ny", X as "ks", QU as "kw", no H.

| Elvish | |
|---|---|
| Hard | Torrak (thunder), Vihkar (oath), Skarro (cliff), Rekkor (stone), Tahkur (wolf), Murrok (mountain), Verrak (blood), Kettor (ember), Raskor (iron), Tsarrik (crown), Jahkur (hunter), Sörräk (ash), Hurrok (storm), Körryn (hail), Nahkor (armour), Äkkär (anger), Iskor (strike), Uhkor (threat), Tyrrek (tower), Hörkän (owl), Kauhtor (dread), Särrök (shard), Louhkan (rock), Drohkan (dragon) |
| Bright | Sielva (clear), Aurrin (sun), Nievra (snow), Näirö (mist), Yllen (sky), Väirel (river), Söinä (song), Meiru (sea), Vierno (road), Kaivre (spring), Öirin (night), Tuivor (hope) |
| One syllable | Rahk (frost), Korr (horn), Ruohk (reed), Veihk (brother), Tsirr (spark), Murr (earth), Rökk (roar), Nesk (nettle), Hyrr (whirl), Järk (mind), Šarr (blade), Čahk (ice) |

Elvish is a language of our own that nobody speaks: no word of it is taken from a book. Its hard sounds are those of Finnish,
Estonian and Sámi: a rolled R, long K and T, a rough H before them, TS and SK, and the vowels Ä, Ö and Y. It is sung with a
Finnish accent ([Finnish phonology](https://en.wikipedia.org/wiki/Finnish_phonology)): the first syllable leads and the second is
lighter, every R is rolled with two taps at least, P, T and K are dry, with the T at the teeth, KK and TT are silent for twice as long
as K and T, IE and UO begin on a real I and U, a V is next to a vowel and has no hiss, an H is dark and rough behind A, O and U and lighter
behind I, and no word has A, O or U beside Ä, Ö or Y.

**Held vowels:** Ah, Eh, Ee, Oh and Oo. They sound until the key goes up, whatever Length says, and each of them can stand among the words.

The list is `kChants` in `Source/DSP/Chants.h`. Presets and automation store the number, so a new one goes to the end.

## Twenty-three parameters

Appended after `voiceModel` (306 in all; the first 283 are where they were). A chant needs the lamp of Voices.

| | |
|---|---|
| `voiceChant`, `voiceChant2` to `voiceChant16` | None, or which word or vowel: sixteen numbered places. They take the place of the two vowels, Morph, the vowel's envelope and LFO, "Starts with" and Nose. Everything else shapes the people who sing them. |
| `voiceWordsBy` | How a key finds its word: in turn, by its colour (in FL Studio's plugin; everywhere else by its MIDI channel), or by a low key |
| `voiceChantPace` | When the second vowel comes: as a choir sings the word, or a 1/32 to a 1/8 after the key, by the tempo of the song |
| `voiceChantLength` | How long a vowel lasts: 0.15 s at 45 %, 0.23 at 75 % (where it starts), 0.47 at 90 %. At its top the last vowel lasts as long as the key; where a sound has several words it does so from 60 % up, because a line has no holes in it. |
| `voiceChantKeys` | Every key sings a whole word, or one syllable |
| `voiceType` | Who sings: By note, Bass, Baritone, Tenor, Countertenor, Contralto, Mezzo-soprano, Soprano. In the window it stands in the place of Variety while a chant is set. Whoever is asked for by name is a man or a woman already, so Voices rests then. |
| `voiceRegister` | How the vocal folds swing: By note, Chest, Mixed, Head, Falsetto, Whistle, Fry. In the window it stands in the place of Nose while a chant is set. |
| `voiceRobot` | A machine says the words. Singers is how wide it is, Section a voice an octave below, Effort how hard; Size and Stage act as on people. |

**In turn** (`ChantTurns`): every key, or every chord, sings the next word. Keys within 50 ms are one chord, a strummed one too.
After four seconds of rest, or nine beats of a song that runs, the verse begins again; so it does when a song starts or a preset
is loaded. With one syllable a key it goes through all the syllables, and after a second of rest nobody goes on in the middle
of a word. A Bowshots phrase always sings one syllable for every note or chord. A slide note bends the pitch and sings nothing.
Sixteen verses are ready in the window's menu: the Latin ones follow the parts of a Mass, the Elvish ones tell of a storm, a
hunt, a forge, a crown, a dawn, a snow and a road. The words by colour and by low keys have a chapter of their own below.

**No word is cut off.** A word that has begun is sung to its end, also when its own key is struck again. When a key comes no later
than 30 ms after the last one went up, the two words belong to one line, and one singer sings both of them (`takeOver` in
`PerNoteVoice.h`): the throat of the last note goes on into the next with all that sounds in it. The last vowel lasts until the
next word is there, the mouth goes straight on to its first consonant, and the pitch is a body on a spring: it sets out before
the consonant and has arrived soon after it, a little past the note at first. Voice and vibrato never stop.

**Vibrato** (Choir Vibrato) means something else to somebody who sings alone: at nothing they sing a straight tone, at 8 cents, where
the control starts, a man has the vibrato of his voice type and a woman seven tenths of hers, and at its end both have one 1.6 times as wide
as the type's. No two notes have the same one: its width differs by some 22 % from note to note and its pace by 7 %, no swing is as wide as
the one before, and it begins at two thirds of its width (a woman's at half) and has grown 0.4 s later (0.6 s). So it is with the recorded
singers.

## Voice types and registers

Seven kinds of voices differ in what nobody can train away: how long the throat is and what shape it has, how thick the vocal folds
are, and where along the keyboard they change from one way of swinging to the next. All of it is a table in `ChantSingers.h`:

| | At home from | The passage lies around | Throat | Vibrato, either way |
|---|---|---|---|---|
| Bass | E2 to E4 | G#3 and C#4 | 18.4 cm | 50 cents, 4.7 a second |
| Baritone | A2 to A4 | B3 and E4 | 18.4 cm | 54 cents, 5.0 |
| Tenor | C3 to C5 | D4 and G4 | 17.7 cm | 58 cents, 5.4 |
| Countertenor | E3 to D5 | G#3 and C4 | 17.0 cm | 42 cents, 5.5 |
| Contralto | F3 to F5 | F4 and D5 | 16.2 cm | 74 cents, 5.0 |
| Mezzo-soprano | A3 to A5 | F4 and E5 | 15.5 cm | 80 cents, 5.3 |
| Soprano | C4 to C6 | F4 and F#5 | 14.8 cm | 86 cents, 5.7 |

The vibrato is the type's own. A man who sings alone has it where Choir Vibrato starts, a woman seven tenths of it, and in a choir everybody has
what the setting says.

**No key is silent.** Where the reach of a voice ends, the next one that can sings on. Over four keys the one goes over into the other,
through three throats that lie between theirs: there is no key on which the singer changes. By note works the same way: it goes from the
bass to the tenor and from the contralto to the soprano by the key, with a man or a woman but nobody in between, as Voices says.

**In a choir** baritones stand with the basses or the tenors, mezzo-sopranos with the altos or the sopranos, and everybody of one type
still has a throat of their own.

**A register** is how the folds swing (`swingOf`):

- **Chest** (M1): thick folds that touch along all their depth and stay shut for a good part of every cycle. Rich and weighty. It goes on some
  nine keys over the first passage and then gives way.
- **Head** (M2): only their thin edges swing. They close later and more softly, and the lowest overtones carry the voice.
- **Mixed**: half of either on every note.
- **Falsetto**: the head voice of folds that do not quite meet. Rounder still, with a little air.
- **Whistle** (M3): only the front of the folds moves. Next to nothing but the note itself is left. It begins at C6 and is all there at D6;
  below that the head voice sings.
- **Fry** (M0): slack folds that let go one pulse at a time. A word begins with them and turns into the chest voice.
- **By note** is what trained singers do: the chest gives way to the head over two passages of five keys each, men only partly, women
  altogether. A soprano's mouth opens with the note where that would lie above its first resonance, so the resonance goes up with it.

## Words by note colour

The colours of FL Studio's piano roll choose the words: a note in the third colour sings the third word. So one pattern holds a whole
arrangement, basses on one word, sopranos on another and the tenors on a long vowel between them.

- **Note colour** is what the FL Studio plugin reads (`FPV_GetColor`, sixteen colours). In every other host the MIDI channel stands for it: FL
  Studio gives a coloured note of a wrapped VST3 the channel of its colour, and in most other programs a clip or a track has one. MPE rests
  meanwhile, because there the channels mean something else.
- **Low keys** are for programs that know neither: the sixteen keys from C1 up (24 to 39, as FL Studio counts them C2 to D#3) are silent and call
  for a word, and every note after that sings it.
- **Every colour is a part of its own** (`colourDown`, `settleLines`). It has its people, who go on from note to note of their colour. With one
  syllable a key it goes through its own word, whatever the others do. A colour that is held sings on while others move, and a slide note
  bends only the notes of its colour, as it does in FL Studio.
- **A word fits its note.** FL Studio knows how long a note will be, so both syllables have their share of it: the strong one a little over half,
  but no more than anybody would hold it for. A key that goes up sooner brings the second syllable then and there, and a length that turns out
  to be wrong does no harm.
- A place without a word, or a colour beyond the last one, sings the first word: no note is silent for want of a word.
- FL Studio learns the words: the plugin gives every colour and every low key the name of its word (`FPN_VoiceColor`, `FPN_Semitone`).

**The panel** (`Source/Plugin/ChantView`): sixteen numbered words, those that sound in gold, a menu for how a key finds its word. A chosen word is
sung at once, on the key that was played last. **Sets** fill all sixteen places: a Mass, a requiem, a feast, the storm, the hunt, the dawn,
and vowels with Amen. In a set the eighth word closes, and the last four are Ah, Eh, Oh and Oo for whoever holds the chords.

**To piano roll** (`Source/DSP/ChantScore.h`) writes four bars into FL Studio's pattern, ready to be changed: A minor, F, D minor over F, E, for four voices.
All begin with the first word, the men go on to a long vowel while the women sing the second and third word, and everybody meets on
the eighth. The parts go by step, never cross, and never move in parallel fifths. In other programs the same bars are dragged into the song as a
MIDI file.

## How it is made

**The plan** (`ChantPlan`): when the note starts, the row of sounds becomes a row of gestures, at most 46, each with a time:
what lungs, folds, lips, the tip and the back of the tongue and the nose do from then on, how quickly, and what hisses or puffs.
The mouth opens for the first vowel 75 ms after the key at the latest, 12 ms later for each further consonant before it and
27 ms later behind an R that rolls in, because a key cannot be known ahead of time: whatever stands before the vowel is sung as
quickly as that takes. What stands before the second vowel comes early enough for the vowel to be on the beat.

**The directions** (`ChantDirections.h`): what a choir director writes over a word is written down for all 96: which syllable
leads, how much time it takes, whether it swells or falls, how it is begun, coloured and let go. The leading syllables are the
accents of church Latin. For every chord the hand of the director draws one gesture, a little quicker or broader, darker or
brighter, and all notes and all singers go along with it. So a word is never sung the same way twice, and yet it is always one
choir. A verse is sung in phrases of two to four words (`placeOf`): each has one word it goes to, louder from word to word by 1.4 dB, and
falls away behind it. The voices of a phrase sing on one breath, and the last word of the verse broadens before it rests.

**The mouth** (`ChantMouth.h`): a held vowel can be sung through resonators, a word cannot: resonators that slide from one sound to
the next sound like a filter that is being turned. So a chant is sung through a throat: a pipe from the folds to the lips in pieces,
wide here and narrow there, in which sound runs up and down. Lips, the tip and the back of the tongue come down on it like
fingers, and whatever that does to a voice happens by itself: the first resonance falls before the mouth shuts, and it is all
there again at once when it opens. A mouth that moves never jumps: it glides from block to block in eight steps. The nose is a second pipe that leaves the first one at its fork, and all
that is soft in there swallows what is higher than 420 Hz, twice over: that is what tells an M from the vowels beside it. The hiss of an S begins where the
tongue leaves next to no room. On an M, L, B, D or R between two vowels a voice sings on: enough of the way stays open for it.
Breath comes from the lungs, through the windpipe and through folds that are open or not, and then through the same mouth. The shapes (`ChantShapes.h`, written by `tools/bench/chant_shapes.py`) belong to seven kinds of voices, and three more lie
between each kind and the next. This very pipe was bent, overtone by overtone, until it sounded as twenty recorded professionals do, for
all singers of one kind at once. Only every other piece is worked out for a sample, as on one colour of a chessboard: the rest is a mirror of it.

**The folds** meet gently and swing wide: they are open for 56 to 68 % of a cycle, the less the harder somebody sings. Folds that are pressed
together buzz, and that is what a throaty voice is. A word that begins with a vowel is begun softly, with folds that are still a little
apart. A louder voice is a brighter one, by about as much as the recorded singers' are.

**Air goes with a voice that sings alone.** No swing of a singer's folds is the last one over again: air rushes through them while they
swing, and it lies between the overtones as a soft noise, the more the higher up. A voice without it repeats itself more exactly than any
singer can, and one voice alone then drones like a machine. So whoever sings alone has air under the voice (`kBlows` in `VoicesChoir.h`),
and a second and a third singer on the note have two thirds and one third of it. It is noise that begins above the ground tone (at 1.8
times its pitch, so next to none of it is at the ground tone or under it), follows the level of the voice, comes and goes with every swing
of the folds and passes the same mouth as the voice. A woman has three quarters of a man's. A soft voice has less of it than a loud one, but
its overtones are weaker still, so more of it shows between them, as in the recordings. Above the C over middle C it falls away fast,
because the highest notes are next to pure tone. Breath sets it too: below 20 % it goes down with the rest of the breath, and at nothing it
is gone. Four or more on a note hide all this in each other: for them not a sample of it is there, and they sing as they did before.

**Every sound has a beginning.** Air comes first: the lungs press, a little breath passes folds that still stand apart, and then the folds
begin to swing and grow over several swings. An L, an M or an N at the start of a word hums in, with as much room as between two vowels.
Behind a D, a B or a G the voice murmurs behind the shut mouth before it opens, a woman's lungs pressing a little harder for it, because her
folds need more air to begin. A T, a K or a P is held lightly when the key comes, the tongue of a T or a K begins to let go before it
opens, and 65 % of the push is there then: the rest builds up. Their hiss lasts as long as the stream is narrowest at the tongue. Once the tongue is twice as far off as the
folds are apart, the folds are the narrowest place and the burst is over. So a burst is the same for every voice: before that it hung on how
far a vowel's own narrowest place lay under the jaw, and the same K was a click for a contralto and next to nothing for a tenor. A jaw that is
up for a consonant never shuts a vowel's way out.

**Between two syllables** of a line the voice dies away, rests and begins again wherever a consonant stands between two vowels: an eyeblink.
Before a T, a K or a P it is silent for a moment, through an M, an N, an L or a V it sinks and hums on. The breath rests with every
consonant: the lungs let go to about a third of their push between two words and to about half inside one, and wake again as the mouth
opens, where the folds meet softly. A woman's rest half as far: next to nothing of a high voice gets through the nose, and with lungs that
rested as a man's do her M, N and L sank by 16 dB, and by 24 on a high note, where his sink by 10. A choir's rest a little less too. In fast
music the rest is shorter, and two vowels that meet, as in Dies, have none.

**A rolled R** is a tongue that the breath makes flutter, about 24 times a second, no two taps alike, with the voice going on underneath.
Between two vowels it taps twice, light and quick (Glori, Kyri). Beside a consonant and at the end of a word three times, strongly (Morti,
Cor). At the start of a word the tongue lies on the ridge when the key comes, the breath pushes it off, which is the first tap, and it
taps twice more with the voice (Rex, Regna). A long R taps four or five times (Torrak, Korr). Every tap shuts the mouth and lets a little
breath out as it opens. The R takes its time from the vowel before it, and in music quicker than a word every 0.4 s it taps once less,
so the next vowel is on time. A man's taps are 8 to 10 dB deep between 300 and 4000 Hz and come back by 8 to 9 dB in 5 ms, as those of the
recorded men do (9 dB, 8 in 5 ms). A woman's are deeper, 12 to 14 dB and 9 to 11 in 5 ms, where the recorded women's are shallower (7 and 5):
a tongue that shuts the mouth cuts a high voice off, while a low one hums on through neck and cheeks. A slit that her tongue leaves at each tap
(0.18 cm2) brings Glori and Meiru down to 10 dB, but the second tap of Kyri goes under with it, and an R that is too weak was the complaint:
it was tried and left out.

**Neck and cheeks** let the lowest of a voice through, and they sound only as they move. Air that stands behind a shut mouth or behind a
tongue that taps presses them outward, and walls that are pressed are stiff: whatever is slower than 60 Hz stays inside then. Without that
a group that let go of a K together, or rolled a long R, sent a thud below the voices out with it, up to 17 dB over them. Under a vowel
the walls are at rest and keep back only what is slower than 8 Hz, so a held note has all of its ground tone.

**The floor** (`ChantFloor` in `VoicesChoir.h`): a singer stands on one, and what comes back from it reaches the ear 6 and 14 ms later. With a
pitch that never stands still every overtone goes up and down by itself then, as it does in every recording of a voice, however dry.

**The singers** (`ChantSingers.h`): whoever sings alone is a trained man or woman whose vibrato is there from the first moment. Beside it
their pitch wavers by 8 to 9 cents, as that of the recorded ones does, half as much as a chorister's. In a choir everybody has a throat, a
pitch and a clock of their own, a place on the stage by the note's place in the chord, and they begin a vowel some 28 ms apart. The notes of
a chord go 60 % of the way to where their intervals are pure.

**Breath** lasts seven seconds. Whoever sings alone breathes where a phrase ends, the singers of a choir take turns, and where there
is no time between two words nobody breathes. Once a rhythm has been heard, a choir knows when the next key is due.

**The robot** (`ChantRobot.h`) is everything a choir is not: exact pitch from the first moment, the first vowel 40 ms after every key
and the second one a note value later (with Pace on Free the one nearest to a quarter second), a mouth of five formants that jumps from
sound to sound, a hiss of one bit, two saws at either side and two more an octave below. The same word is the same sound, sample for
sample.

**Every note as loud as the next** (`evenWords`): when a note begins, its first 28 overtones are sent through the mouth on paper, each weighed as
the ear hears it, and the voice is sung louder or softer by that. A ground tone that stands right on a resonance would be 20 dB over its
neighbour otherwise.

**Loudness** (`ChantTrims.h`): every word, and every syllable alone, has a trim, so that all of them are equally loud to the
ear. The measure is the loudest fifth of a second, weighted as in ITU-R BS.1770. `tools/bench/chant_trims.py` writes the
file; run it after any change to a sound, twice, with the bench built anew in between.

## Set against recordings

Sixteen singers of the Choral Singing Dataset (Zenodo 1286570, CC BY 4.0) sing a Latin motet, one by one: the words of the choir are
set against theirs. The seven voice types are set against twenty professionals of VocalSet (1442513, CC BY 4.0), who sang A, E, I, O and U as
long notes, softly, straight and loudly. Only numbers were read off the recordings. On the same vowel and note one recorded singer is 4 to 5 dB
from the next (the level of every overtone, against the whole). The singers here are 4.4 dB from the middle of the recorded ones; with the
throats they had at first it was 7.4. For the consonants 27 places of the motet were measured, each
in all the voices that sing it. The middle half of the singers, levels against the vowel beside the sound:

| Sound | Lasts, ms | 0.5 to 4 kHz, dB | All of it, dB | What rushes, puffs or goes on |
|---|---|---|---|---|
| S | 118 to 180 | -17 to -36 | -17 to -33 | a hiss of -12 to -17 dB over 4.5 kHz, highest at 6.3 to 8.5 kHz |
| F | 155 to 209 | -33 | -30 | -27 dB over 4.5 kHz, flat, from 7.3 to 11 kHz |
| T | 178 to 191 | -30 to -39 | -28 to -39 | a puff of -17 to -27 dB, the voice 0 to 28 ms after it |
| K | 98 to 128 | -19 to -26 | -19 to -23 | a puff of -32 dB, the voice 0 to 33 ms after it |
| D | about 106 | -17 | -12 | the voice stays: -3 dB below 500 Hz |
| B | 10 to 77 | -2 to -16 | -1 to -13 | the voice stays: -3 to -8 dB |
| R | 14 to 21 | -11 to -18 | -8 to -14 | one tap in every place of this motet, three to five where it is rolled; the voice stays |
| L | 11 to 40 | -9 to -12 | -3 to -8 | |
| N | 24 to 71 | -13 | -4 | |
| M | 88 to 110 | -18 to -19 | -4 to -9 | |

The vowel is back 14 to 60 ms after the consonant (30 in the middle). A motet is slow, though: its syllables last 0.3 to
2.5 seconds, and four people on one part begin a vowel 33 ms apart. A chant is sung on a beat. So levels, colours and the way a sound
opens are those of the recordings, and the lengths are shorter.

**Beginnings, pauses, a rolled R and vibrato** were measured in the same recordings. As a sound starts, the level of a chorister rises by
7 dB in 5 ms at its fastest (the middle half 5.6 to 8.8), that of an opera singer on a vowel by 12. Between two syllables of a line the level
dips for 60 ms (a quarter of the dips for over 92) and by 8.5 dB (a quarter by over 16). A rolled R ("irreprehensibilis") has 3 to 5 taps
42 ms apart, each 16 ms wide and 8.4 dB deep between 300 and 4000 Hz (up to 16), and the voice goes on below. Where three taps or more follow
each other evenly, those of the men are 9.0 dB deep (the middle half 7.2 to 13.5) and the level comes back by 7.7 dB in 5 ms at its fastest,
those of the women 6.9 dB (6.1 to 10.3) and 5.0. Every singer has three neighbours and the room in the microphone, so a dry voice dips a
little further than that. The vibrato of opera women is
200 cents from top to bottom, that of choir sopranos 25, and the level swings by 3.6 dB with it.

**What lies between the overtones** was measured on the straight long notes of the twenty professionals, cut into single notes (C3, C4 and
F4 of the men, C4, C5 and F5 of the women), overtone by overtone: each overtone is brought down with the slow course of the ground tone, and
what its level and its timing still do thirty times a second and faster is read, with windows, so that a slow drift leaks nothing in. In
every band it is noise that was added: the level of an overtone trembles by as much as its timing does, neighbours have nothing in common,
it is the same at every speed, and only a fifth to a third of it goes with the ground tone. The ground tone itself hardly moves (its level
by 0.4 to 0.7 %, its timing by a thousandth of a swing). The level of an overtone trembles by 1.2 to 1.9 % below 1 kHz, by 1.8 to 7.1 %
from 1 to 2 kHz, by 3.9 to 8.7 % from 2 to 3.5 kHz and by 8.6 to 16 % from 3.5 to 5 kHz; on soft notes by about twice as much. Whoever
sang alone here had 4 to 6 dB less of that in every band, a low man 7 to 12 dB less, and at the faster speeds 8 to 15 dB less: one voice
repeated itself too exactly. Folds that meet a little early or late in every swing were tried first and thrown away: they close that gap
in one measure, but they move the ground tone 7 to 9 dB more than a singer's moves, and all overtones together, which the recordings do
not show.

**From print, because the recordings do not have them:** V ([Jongman, Wayland and Wong 2000](https://core.ac.uk/download/213404718.pdf)),
the taps of a rolled R ([a study of Spanish trills](https://arxiv.org/pdf/2609.17424)), G, NY and NG (as K and N with the tongue
in another place). How long the throats are, 18 cm for a man and 15 for a woman, is from [this
study](https://pmc.ncbi.nlm.nih.gov/articles/PMC3281965). Vocal fry, the whistle voice and the countertenor's U are not in the recordings either.
What the registers do is from [a study of chest voice and falsetto in opera singers](https://www.phys.unsw.edu.au/jw/reprints/m1m2.pdf),
[one of the mixed voice](https://www.lam.jussieu.fr/Membres/Castellengo/publications/2004d-Voix%20mixte-ISMA.pdf) and
[one of how singers tune their resonances to the note](https://www.phys.unsw.edu.au/jw/reprints/SATB.pdf), and the reach of the types is the
[usual one](https://en.wikipedia.org/wiki/Voice_type). The pronunciation is that of
[church Latin](https://canticanova.com/latin_pron.htm), and that a choir puts its vowels on the beat and its consonants before it
is measured in [Hauck 2020](https://boris.unibe.ch/149910).

## Figures

At 48 kHz, groups of four unless it says something else:

- Something is heard 32 ms after the key at the latest. The voice of the first vowel is within 10 dB of its loudest after 108 ms behind
  one consonant, after 132 behind two, and after 104 where a word begins with a vowel, which grows out of the breath. A word is over 0.39 to
  0.94 s after the key, though it is held, and a second after that nothing is left (-72 dB). A held vowel is there after 61 to 85 ms.
- The second vowel stands on its beat: within 2 ms of it up to a quarter of a second after the key, 12 ms behind it at a third. Sung freely it
  comes 0.47 s after the key, whatever the tempo is, and as quickly as anybody can sing 0.17 s after it.
- The 101 are within 1.6 dB of their middle. Single notes of them from G2 to G5 lie 4.7 dB under it to 4.9 over (Öirin on a high G, Tsirr on a
  low one; before the walls of neck and cheeks were stiff a Rökk in the bass was 9.5 over). The seven voice types are -0.2 to +1.5 dB as loud as
  whoever sings by note, and from one key to the next the level changes by 3.6 dB at most, in every register.
- Ten repeats: no two have more than 0.50 in common, and from the softest to the loudest it is 4.5 dB.
- Of sixteen words tapped a quarter of a second apart all sixteen are sung to the end. In a line that is held from key to key the level falls by
  19 dB at most between two words, where an S and a T close the mouth; keys that are let go early leave gaps of 55 dB.
- Two colours side by side, Dona over Alle: from key to key the level falls by 4.7 dB, inside the words, where both sink through their N and L
  for an eyeblink, by 14.7, and by 47 where keys are let go early. A soprano who holds her note while three other colours move is never more than
  0.9 dB off what she sings alone.
- Against the twenty recorded singers: an U has as much around 3 kHz (-0.7 dB for a man, +1.5 for a woman), a man as much above 4 kHz
  (+0.8). The gap between the two resonances of an I is not as deep (by 7 dB for a man, 3 for a woman), and the ground tone of an A is weaker (by
  4 and 5 dB). Thirty to 150 times a second the ground tone of a held vowel trembles by 0.7 to 2.4 cents, from the bass to the soprano
  (most notes 0.8 to 1.5); on the recorded straight notes it is 0.6 to 1.6 in the middle and up to 2.4 for a tenth of the notes.
- Who sings alone, against the straight long notes of the recorded singers, overtone by overtone: the level of an overtone trembles by
  1.1 dB less below 1 kHz, 1.4 less from 1 to 2 kHz, 1.9 less from 2 to 3.5 kHz and 1.1 less from 3.5 to 5 kHz (the middle of six groups
  of notes from C3 to F5; without the air under the voice it is 6.4, 4.8, 4.2 and 4.0 less), nowhere more than 2.1 dB over the recorded
  singers and nowhere more than 5.6 under. Sung softly against their soft notes: 1.0, 0.1, 0.0 and 0.5 less, at most 2.8 over. In a line
  of words, what does not repeat against what does, in six bands up to 12 kHz: a woman is inside the range of the recorded singers in every
  band, at its upper end from 5 to 8 kHz (without the air 3 to 4 dB under it from 2 to 8 kHz), a man up to 3.5 kHz and 1 to 5 dB under it
  above (without the air 3 to 9). Against the whole voice there is as much of it as the loudest of the recorded singers have, or less: at
  most 0.3 dB more in a man's line, and 1 dB more from 5 to 8 kHz in a woman's. It is the same at 44.1, 48, 88.2 and 96 kHz within 2 dB.
  One singer costs 5.57 % of a core in place of 5.54, and the presets of one to three singers are as loud as without it, to 0.01 dB.
- A whistled F6 is 24 dB over all of its overtones and the breath.
- Eight notes twice a second, in per cent of one core of the machine it was built on: one singer 6 to 8, a group of eight 8 to 13, the largest
  choir 15 to 18, the robot 3. It goes by the word: one that ends on a held vowel (Domi, Credo) costs the most. A chant costs a little over twice
  as much as the same choir on a vowel, and eight words at once cost no more than one.

**Beginnings, pauses, the rolled R and the vibrato**, against the recordings and against the version before (0.8.0 as it stood on 23 December):

| | Recorded | Before | Now |
|---|---|---|---|
| Fastest rise of the level in 5 ms as a word begins with L, M or N, dB | 7 (choristers, any sound) | 17 | 7 |
| With D, B or G | | 15 | 9 |
| With T, K or P | a T 13, a K 8 | 21 | 10 |
| With a vowel | an opera singer 12 | 5 | 5 |
| The pause between two syllables of a man's line: how long, how deep | 60 ms, 8.5 dB | 22 ms, 3.8 dB | 39 ms, 9.5 dB |
| The sharpest switch in that line, dB in 5 ms | | 22 | 8 |
| The same pause in chords, a word a chord | 28 ms, 7 dB | 9 ms, 4.1 dB | 18 ms, 5.5 dB |
| A syllable a chord | | 8 ms, 3.1 dB | 17 ms, 7.0 dB |
| Taps of a rolled R: Glori, Morti, Cor, Torrak, Korr | 3 to 5 where it is rolled | 1, 0 or 1, 2, 2, 2 or 3 | 2, 3, 3, 4, 5 |
| How far apart they are, ms | 42 | | 45 (34 to 55) |
| How deep, a man's and a woman's, dB between 300 and 4000 Hz | 9.0 and 6.9 | | 9.8 and 13.5 |
| How fast back, dB in 5 ms | 7.7 and 5.0 | | 8.8 and 10.3 |
| An M or an N against the vowels beside it, a man's and a woman's, dB | -4 to -9 | -3 and -6 | -10 and -11 |
| The vibrato of a woman's line from top to bottom, cents | opera 200, choir 25 | 152 | 109 |
| How far the level swings with it, dB | 3.6 | 3.6 | 2.5 |
| The loudest hundredth of a second below 150 Hz under a group, against the word, dB | | up to +17, over it in 21 words | up to +6, in 4 |

A word that begins with a dry T or K of Elvish rises by up to 23 dB in 5 ms for single voices: a burst from silence reads high in this measure,
and the version before, whose bursts stood at the key with no beginning at all, cannot be read by it. Behind a rolled R at the start of a word
the mouth opens for the vowel 27 ms later than before, for the voice is up after 35 ms and taps twice more. Heard, 89 of the 96 words keep
the time of their first vowel within 20 ms of the version before; Ruohk, Rahk, Rökk, Raskor, Crux, Cor and Korr come 21 to 33 ms later. The
taps of Kyri do not show in the loudness on every key for a man: where an overtone of the note stands on the first resonance of its close
vowels, that overtone hums on through neck and cheeks. Above 600 Hz, where a tap is heard, they are 10 to 15 dB deep there too. A woman's
vibrato on a long held note is still about 200 cents wide where the setting starts (a third less than before): in a line her notes are over
before it has grown.

**From one syllable to the next**, against the choristers of the motet:

| | Recorded | At first | Before | Now |
|---|---|---|---|---|
| Fastest change of sound within a word, dB in 10 ms (the middle of 72 words) | 7 to 8 | 12.4 | 8.6 | 8.5 |
| How far the voice falls on M, L, B and R between two vowels, dB | 4, 5, 0, 14 | 17 to 27 | 10, 8, 7, 17 | 15, 12, 10, 22 |
| How far the pitch sags through one of those on the same note, cents | 101 | | 82 | 95 |
| The way to the next note over one of those, ms | 65 | 18 | 47 | 45 |
| How far the pitch shoots past that note, cents | 70 | | 14 | 45 |
| How far every overtone of a held note wanders by itself, women, dB | 1.0 to 1.2 | 0.5 to 0.85 | 0.9 to 1.1 | 0.8 to 1.0 |
| The same, men | 0.7 to 1.6 | 0.4 to 0.5 | 0.5 to 1.35 | 0.5 to 1.35 |

The falls are deeper again than before, and on purpose. The owner heard both and found the line with the deeper falls the more natural one:
an eyeblink of rest wherever a consonant stands between two vowels. A motet is sung legato in a church, with three neighbours and the room in
every microphone, and a chant is marked.

What is left: the two lowest overtones of a man lie too still (0.5 and 0.6 dB, recorded 0.8 and 1.0), behind a K with a T a woman's voice
comes back 40 to 60 ms late, a woman's taps are deeper than those of the recorded women, and a V at the start of a woman's word is all but
silent before the vowel leaps up behind it (Vox: 16 to 19 dB in 5 ms).

**Does it sound like people?** A listening program that has learnt 527 kinds of sound (Cnn14 of
[PANNs](https://zenodo.org/records/3987831)) hears the 53 presets with singers as singing, a choir or a chant 71 % of the time, and as a
machine or an instrument 13 % (before the beginnings and pauses 72 and 11: no difference it can tell); the 22 that sing by note colour were 74
and 17 % then, with four words at once. It is a judge that must not be trusted alone: a room and long vowels please it, a head voice on Oo or a
whistle voice do not, nor do words made only of E, I, Y, Ä and Ö, not even recorded ones, chords of held vowels are an organ to it, and whether it
hears a man or a woman goes by the pitch. Following it once brought a rough, pressed sound into the voices. The recorded singers are the yardstick.

**Can the words be understood?** A speech recogniser (pocketsphinx, a small one for English) had to pick each word out of the 48 of its
language, sung by a man and a woman, two people each, on four notes: 768 words, of which guessing gets 16. The singers get 260, 150 in Latin and
110 in Elvish; before the beginnings and pauses it was 245. The robot got 140 and 124 of 192 with one voice. It is a weak judge of singing: it
got 10 % of the words of the sixteen recorded singers.

## Presets

84 behind the forty choirs, in a category of their own ([PRESETS.md](PRESETS.md)): sixty, twelve for each genre, and 24 for writing by note colour,
each with sixteen words. What a chant needs from the rest of a preset: a short attack and Sustain at the top, or the envelope of the synth
cuts into the word; no air of the classic choir (`choirAir` 0); no chorus and no echo; a room, because nobody has heard a choir without one.

**Thirty held choirs.** Thirty more presets, at the very end of the bank and in the category Choirs, hold a vowel with these voices
(`HELD_CHOIRS`). They stand beside the choirs of 0.7.0, which keep the voices they had. What was measured for them:

- *One singer on a held vowel, against the recordings.* The levels of the overtones up to 5 kHz stand 8.4 dB from a recorded
  professional's with the voice of the choirs of 0.7.0 and 7.2 dB with the throats of the chants (a hundred long notes of VocalSet,
  the same vowel and note; the throats were fitted to these singers, so this alone proves little). From the sixteen singers of the
  Choral Singing Dataset, to whom the voices of 0.7.0 were fitted and whom the throats had not seen, they stand 6.3 and 5.7 dB, and
  the throats are nearer in 80 of 128 notes. The nearest other recorded singer is 5.8 dB away.
- *How still a note stands.* A recorded professional who holds a note without vibrato wanders by 6 to 8 cents (slower than three
  times a second; the middle of a hundred notes), a singer here by 9 to 11 at Human 50 % and by 12 to 15 at 70 %.
- *A held chord, dry.* How wide it stands between the channels and its colour by thirds of an octave are the same as for the
  choirs of 0.7.0 (0.27 from the width of recorded choirs in the middle of both, 2.5 and 2.6 dB outside their colour).
- *What the listening program hears* in four chords, three rows of them, each preset in its own room. In the middle one of the
  forty choirs of 0.7.0: people 4 %, an organ or a synthesizer 102 %. Chords of held vowels are an organ to it. In the middle one
  of these thirty: 65 % and 5 % with Human at 50 % everywhere, 80 % and 5 % as they are. That is why Human stands at 60 % for a
  section and at 65 to 75 % where a voice is far away, soft or alone without vibrato. A large soft choir on Oo stays an organ to
  it whatever is set (that preset sings Oh), and one soprano with all of her vibrato is a theremin to it (36 %; with half of it
  2 %, and a singer). With all of it she swings 237 cents from top to bottom and with half of it 121, 5.7 to 5.9 times a second;
  recorded women swing 170 cents on soft long notes and 227 on loud ones, 5.2 times a second, a quarter of them 5.7 times or
  more, and recorded men 136 and 184 cents (VocalSet). The program is a weak judge by itself, so it is one measure of several
  here.
- *Three or four on a note, and who sings alone.* Nothing hides how far each of a few is from the pitch, and voices a fifth of a
  semitone apart beat as fast as a vibrato swings. Three singers of one part of a recorded choir on a held note (Choral Singing
  Dataset, a microphone each, added up) are 14 to 23 cents from their middle: the root mean square over a steady second, read
  off the width of overtones two to five, so vibrato, wander and how far they stand apart all count. From the lowest to the
  highest they stand 14 to 18 cents apart, and four of a part read as three do. Three mezzo-sopranos on 'Oo' are 26 cents from
  their middle here with Human at 50 % and a quarter of the vibrato (35 at 60 % and half of it), four on a note 34 to 40 at
  50 % (39 to 46 at 60 %), a section 35 to 47. The recorded figure is reached at 35 %, and there the three are one organ pipe
  to the listening program (people 23 %, an organ 85 %; at 50 % 81 and 12 %). Letting two or three stand half as far apart
  did no better (26 cents, people 49 %, an organ 38 %): what is left is their wander, and that is the life of a held note. So
  three or four on a note stand at 50 % (`CLOSE`; four on a soft 'Oo' at 58 %, where the program hears as little of an organ
  as before), and who sings alone with a vibrato has less of it than the voice type brings along: the soprano swings 121 cents
  from top to bottom, the tenor 174 and the contralto 159. Who sings straight, and the countertenors far away on 'Ee', keep
  all of Human.
- *No two alike.* `tools/bench/likeness.py --choirs --last 30` writes down a row of figures (bands from start to tail, movement,
  width) for the 206 presets of the bank in which the choir holds its notes. The closest pair with a new one is 1.53 apart
  (Colossus Choir and Requiem Vowels, which begins on the same 'Oh'); the closest two that were in the bank before are 0.92
  apart, and the middle of all pairs is 7.7. Eight of the thirty got another vowel on the way. (The scripts play the bench
  that `JOUSIMIES_BENCH` names or `build/bench`, which no build renews: one of an older engine gives other figures.)
- *Cost.* Eight held notes of the largest take 17 to 19 % of one core, as the largest choirs that were in the bank do.

## Tests

Render test section 31 (`JousimiesRenderTests <dir> 31`): the list and the plan of every word at every setting, when they
speak and that they end, loudness, Pace, Length, the verse and whose turn it is, words that are never cut off, Bowshots and
slides, repeats, the held vowels and their vibrato, the seven voice types, the registers, the recorded singers, the robot, every
control thrown under held notes, every sample rate and block size, the cost, the sixty presets and the thirty held choirs; the taps of a rolled R, counted in the sound
of a man and of a woman, and how far apart they are; how fast every kind of sound begins, for one singer and in a chord; the eyeblink
between two syllables, through an M and before a T, in slow and in fast music; the accent of Elvish; the vibrato of a woman and of a man
alone; the air that goes with a voice alone (between the overtones of three bands, for a man and for a woman; gone with Breath at nothing,
far less for four on a note and an octave higher, next to nothing under the ground tone); and that nothing thumps under a group that lets
go of a K or rolls an R. Section 32: words by note colour and by low keys,
one syllable a key, a held colour under moving ones, lines without holes from key to key and with an eyeblink inside a word, notes of known
length, a word chosen in the window, the sets, the four bars, whatever anybody plays, the cost, the 24 presets by colour. `Tests/MidiTest.cpp` plays the VST3's way in: words by MIDI channel, bends on
one channel, MPE, low keys. The stand-in for FL Studio (`Tests/FLHostTest.cpp`) gives notes colours and lengths, reads the names of the colours, slides
one colour, and takes the four bars into its piano roll. The real FL Studio has not been asked yet. Built with a second compiler that fuses
multiplications and additions, as the one for Apple's processors does, sections 31 and 32 print the same figures.

A song made with 0.7.1 or before plays the same samples: `tools/bench/hash_presets.cpp` on the old bank says so.

## Singers whose notes are their own (after 1.0)

Three parameters at the end of the list, all of them at nothing for every sound of 1.0 (proven: 1,275 presets sample-equal):

- `voiceAlive` ("Alive"): `ChantLife.h`. For somebody alone every note has its own beginning, swell, color and way to the next one; for a choir
  (`ChantShades`) each voice gets brighter and duller by itself. The figures come from recorded singers (`tools/bench/singers`).
- `voiceVibSpeed` ("Speed") and `voiceVibBuild` ("Build-up"): how fast the vibrato is against the usual, and how long it takes to grow.

Alive filters a voice (bands for somebody alone, three broad ones for a choir), and a filter still rings when its voice is over. Whoever
starts in another voice of the engine must have none of it: the filters are emptied at `hardReset` and when a soloist goes on to a key in a
new voice (`carryOn`). Without that a word began with a click where keys overlap. A singer who goes on in the same voice keeps them.

What Alive also does for a singer alone:

- **A D, a B or a G shuts the mouth** (`ChantCall::firm`). Before, the voice sang on through a narrow gap, and "Dona" was heard as "luna". Now the
  mouth closes, the voice hums behind it through the nose (12 dB under the vowel) and the tongue peels off before it opens.
- **A quick run stays on one vowel** (`ChantTurns::runsOn`): joined notes shorter than .48 s go on with the last vowel, as the recorded singer
  sang them. Played live nobody knows how long a key will be held, so the first quick key still gets its syllable and the run begins after it.
- **A quick note is reached in time** (`kWayOfNote`): the way to it takes at most .4 of its length, at least 50 ms.
- **The lowest overtone of a woman** (`ChantLife::standsOn`): on an open vowel around A4 ours was 17 to 22 dB under the second, a recorded
  soprano's was the strongest of all. That was the nasal sound. Now it is 6 to 10 dB under it (one note still 17), and the treble falls with the voice.

### Words and choirs set against recordings again (28 December)

Two things under one control, `voiceDetail` ("Detail", beside Alive, the last parameter): what it does depends on who sings. At nothing not a sample is
different, and it does nothing without Alive. It is not part of Alive itself, because five sounds and the phrases of Bowshots were approved without it. The
owner chose the new version of all four clips made with it (Tenor Fortu, Mezzo Lauda, Choir of Dawn, Winter Cloister).

- Somebody alone says the words more plainly (`ChantCall::diction`). `tools/bench/singers/words.py` sets every cluster between two vowels of "Locus iste" against
  sixteen recorded singers. Hisses, the colors of the vowels and vowel to vowel were near already. Two things were not: a T, a K, a P and an F were over
  too soon, and an M, an N and an L sank too far. Silent or nearly so (10 dB under the vowel), recorded / before / now: F 155 / 80 / 115 ms, K 122 / 80 / 110,
  PR 132 / 70 / 88, NS 155 / 95 / 112, KR 158 / 58 / 80. At an N ours is 10 dB or more under the vowel for 55 ms, not 72 (recorded: never, but their
  neighbors are in the microphone); inside a word it sinks by 5 dB, not 11.
- Every voice of a choir changes color by itself, band by band (`ChantShades`). Why the older vowel choirs hardly gained: Alive moved the whole treble of a voice like a tone knob. Bands next to
  each other at 4 kHz went together (correlation .8), in recorded sections they hardly do (.3). Now seven bands of each of the four in front move by
  themselves. Told apart from recorded sections, without Alive / Alive / now: vowel choirs, men 88 / 88 / 83 %, women 88 / 85 / 81; held vowels of the
  chants, men 92 / 80 / 79, women 85 / 84 / 85 (one recorded section against the others: 75 and 71). The figures swing by two or three from run to run,
  and nothing was kept back here: the constants were chosen on the same recordings. Load of eight keys struck twice a second, Choir of Dawn: 9.8 % of a
  core without Alive, 13.3 with everything.
- Corrected: `choir.py` had the voice types of the parts the wrong way round (altos sung by tenors). The figures above are with the right ones.

Where every key sings a syllable, only joined notes under .19 s run on one vowel (before, .48 s, and "bi" of "bile" was lost).

Not solved: from key to key a cluster of two is still shorter than recorded (KT 80 of 175 ms), because nobody can begin it before the key; the N and the L
of ours have 10 to 20 dB less between 1.6 and 6 kHz; and a vowel after a consonant comes 40 to 100 ms later than recorded singers bring it.

Which presets have it: `bring_alive` in `tools/make_presets.py`. The nine sounds the owner has approved stand there as they were heard (`HEARD_ALIVE`).
The owner's yes to the others came on 28 December: 243 more
choirs and chants follow the same two rules. Machines do not, nor do the chants with words by color, whose phrases were approved with the sound they had.
After a change to who gets it, level with `--alive`. Eight keys struck twice a second, against the same sound without Alive (33 choirs and chants): choirs
8.1 -> 10.6 % of a core in the middle and 13.4 at most, chants 4.1 -> 4.8 %.

Clicks: a singer who holds a vowel and goes on to the next key on the same breath (`ChoirNote::goOnFrom`, Lone Soprano and six others) left the life of
the voice behind, filters and all, and the new note began with a step, up to 8 dB under the peak. It takes them along now (render test 36). Left: where a
line goes from a woman to a man their places on the stage change from one sample to the next, 34 to 43 dB under the peak and only now and then. That is
older than Alive, and curing it would change approved choirs.
