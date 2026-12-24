# The chants of the choir (0.8.0)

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
| Hard | Torrak (thunder), Vihkar (oath), Skarro (cliff), Rekkor (stone), Tahkur (wolf), Murrok (mountain), Verrak (blood), Kettor (ember), Raskor (iron), Tsarrik (crown), Jahkur (hunter), Sõrrak (ash), Hurrok (storm), Kõrrun (hail), Nahkor (armour), Äkkär (anger), Iskor (strike), Uhkor (threat), Tyrrek (tower), Hõrkan (owl), Kauhtor (dread), Särrök (shard), Louhkan (rock), Drohkan (dragon) |
| Bright | Sielva (clear), Aurrin (sun), Nievra (snow), Näiro (mist), Yllen (sky), Väirel (river), Sõina (song), Meiru (sea), Vierno (road), Kaivre (spring), Öirin (night), Tuivor (hope) |
| One syllable | Rahk (frost), Korr (horn), Ruohk (reed), Veihk (brother), Tsirr (spark), Murr (earth), Rõkk (roar), Nesk (nettle), Hyrr (whirl), Järk (mind), Šarr (blade), Čahk (ice) |

Elvish is a language of our own that nobody speaks: no word of it is taken from a book. Its hard sounds are those of Finnish,
Estonian and Sámi: a rolled R, long K and T, a rough H before them, TS and SK, and the vowels Ä, Ö, Y and Õ. The first syllable
leads, as in Finnish.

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
the control starts, they have the vibrato of their voice type, and at its end one 1.6 times as wide. No two notes have the same one: its
width differs by some 22 % from note to note and its pace by 7 %, no swing is as wide as the one before, and it begins at two thirds of its
width and grows. So it is with the recorded singers.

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

**The plan** (`ChantPlan`): when the note starts, the row of sounds becomes a row of gestures, at most 43, each with a time:
what lungs, folds, lips, the tip and the back of the tongue and the nose do from then on, how quickly, and what hisses or puffs.
The first vowel is there some 75 ms after the key at the latest (82 behind two consonants), because a key cannot be known ahead
of time: whatever stands before it is sung as quickly as that takes. What stands before the second vowel comes early enough
for the vowel to be on the beat.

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
| R | 14 to 21 | -11 to -18 | -8 to -14 | one tap in every place, the voice stays |
| L | 11 to 40 | -9 to -12 | -3 to -8 | |
| N | 24 to 71 | -13 | -4 | |
| M | 88 to 110 | -18 to -19 | -4 to -9 | |

The vowel is back 14 to 60 ms after the consonant (30 in the middle). A motet is slow, though: its syllables last 0.3 to
2.5 seconds, and four people on one part begin a vowel 33 ms apart. A chant is sung on a beat. So levels, colours and the way a sound
opens are those of the recordings, and the lengths are shorter.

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

- Something is heard 24 ms after the key at the latest, the voice after 121. A word is over 0.39 to 0.97 s after the key, though it is
  held, and a second after that nothing is left. A held vowel is there after 61 to 87 ms.
- The second vowel stands on its beat: at most 10 ms behind it up to a quarter of a second after the key, 23 at a third. Sung freely it comes
  0.49 s after the key, whatever the tempo is, and as quickly as anybody can sing 0.18 s after it.
- The 101 are within 1.5 dB of their middle, from G2 to G5, the seven voice types within 1.4 dB of whoever sings by note, and from one key to
  the next the level changes by 3.6 dB at most, in every register.
- Ten repeats: no two have more than 0.54 in common, and from the softest to the loudest it is 3.6 dB.
- Of sixteen words tapped a quarter of a second apart all sixteen are sung to the end. In a line that is held from key to key the level falls by
  10 dB at most between two notes, by 21 where a T or a K closes the mouth.
- A soprano who holds her note while three other colours move is never more than 1.2 dB off what she sings alone.
- Against the twenty recorded singers: an U has as much around 3 kHz (-0.7 dB for a man, +2.4 for a woman), a man as much above 4 kHz
  (+0.8). The gap between the two resonances of an I is not as deep (by 7 dB for a man, 3 for a woman), and the ground tone of an A is weaker (by
  4 and 5 dB). The pitch of a held vowel trembles by 1.0 cents (man) and 2.6 (woman); recorded it is 0.6 to 1.6.
- A whistled F6 is 25 dB over all of its overtones and the breath.
- Eight notes twice a second, in per cent of one core of the machine it was built on: one singer 6, a group of eight 9, the largest
  choir 15, the robot 3. A chant costs one and a half times to twice as much as the same choir on a vowel, and eight words at once cost no more
  than one.

**From one syllable to the next**, against the choristers of the motet:

| | Recorded | At first | Now |
|---|---|---|---|
| Fastest change of sound within a word, dB in 10 ms (the middle of 72 words) | 7 to 8 | 12.4 | 8.5 |
| How far the voice falls on M, L, B and R between two vowels, dB | 4, 5, 0, 14 | 17 to 27 | 10, 8, 7, 17 |
| The way to the next note over one of those, ms | 65 | 18 | 43 |
| How far every overtone of a held note wanders by itself, women, dB | 1.0 to 1.2 | 0.5 to 0.85 | 0.9 to 1.1 |
| The same, men | 0.7 to 1.6 | 0.4 to 0.5 | 0.5 to 1.35 |

Between 0.6 and 4 kHz an M falls by 14 dB for 70 ms (recorded 18 dB, 88 to 110 ms), an N by 14 (13).

What is left: the two lowest overtones of a man lie too still (0.5 and 0.6 dB, recorded 0.8 and 1.0), and behind a K with a T a woman's voice
comes back 40 to 60 ms late.

**Does it sound like people?** A listening program that has learnt 527 kinds of sound (Cnn14 of
[PANNs](https://zenodo.org/records/3987831)) hears the 53 presets with singers as singing, a choir or a chant 71 % of the time, and as a
machine or an instrument 11 %; the 22 that sing by note colour 74 and 17 %, with four words at once. It is a judge that must not be trusted alone: a room and long vowels please it, a head voice on Oo or a
whistle voice do not, nor do words made only of E, I, Y, Ä and Ö, not even recorded ones, chords of held vowels are an organ to it, and whether it
hears a man or a woman goes by the pitch. Following it once brought a rough, pressed sound into the voices. The recorded singers are the yardstick.

**Can the words be understood?** A speech recogniser (pocketsphinx, a small one for English) had to pick each word out of the 48 of its
language, sung by one singer on four notes. Guessing gets 4 of 192. The singers get 95 in Latin and 72 in Elvish, the robot 140 and
124. It is a weak judge of singing: it got 10 % of the words of the sixteen recorded singers.

## Presets

84 at the end of the bank in a category of their own ([PRESETS.md](PRESETS.md)): sixty, twelve for each genre, and 24 for writing by note colour,
each with sixteen words. What a chant needs from the rest of a preset: a short attack and Sustain at the top, or the envelope of the synth
cuts into the word; no air of the classic choir (`choirAir` 0); no chorus and no echo; a room, because nobody has heard a choir without one.

## Tests

Render test section 31 (`JousimiesRenderTests <dir> 31`): the list and the plan of every word at every setting, when they
speak and that they end, loudness, Pace, Length, the verse and whose turn it is, words that are never cut off, Bowshots and
slides, repeats, the held vowels and their vibrato, the seven voice types, the registers, the recorded singers, the robot, every
control thrown under held notes, every sample rate and block size, the cost, the sixty presets. Section 32: words by note colour and by low keys,
one syllable a key, a held colour under moving ones, lines without holes, notes of known length, a word chosen in the window, the sets, the four
bars, whatever anybody plays, the cost, the 24 presets by colour. `Tests/MidiTest.cpp` plays the VST3's way in: words by MIDI channel, bends on
one channel, MPE, low keys. The stand-in for FL Studio (`Tests/FLHostTest.cpp`) gives notes colours and lengths, reads the names of the colours, slides
one colour, and takes the four bars into its piano roll. The real FL Studio has not been asked yet.

A song made with 0.7.1 or before plays the same samples: `tools/bench/hash_presets.cpp` on the old bank says so.
