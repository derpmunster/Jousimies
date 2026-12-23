# The chants of the choir (0.8.0)

A key can sing a word: one of 96 short chants of one or two syllables, 48 in Latin and 48 in Elvish, sung by one trained
singer or by the whole choir of 0.7.0 ([V07_CHOIR_NOTES.md](V07_CHOIR_NOTES.md)) and over by itself a moment later. Up to eight
of them make a verse. A robot can say the same words. It is synthesis like everything else in here.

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

The list is `kChants` in `Source/DSP/Chants.h`. Presets and automation store the number, so a new one goes to the end.

## Thirteen parameters

Appended after `voiceModel` (296 in all; the first 283 are where they were). A chant needs the lamp of Voices.

| | |
|---|---|
| `voiceChant`, `voiceChant2` to `voiceChant8` | None, or which word: the verse. It takes the place of the two vowels, Morph, the vowel's envelope and LFO, "Starts with" and Nose. Everything else shapes the people who sing it. |
| `voiceChantPace` | When the second vowel comes: as a choir sings the word, or a 1/32 to a 1/8 after the key, by the tempo of the song |
| `voiceChantLength` | How long a vowel lasts: 0.15 s at 45 %, 0.23 at 75 % (where it starts), 0.47 at 90 %. At its top the last vowel lasts as long as the key. |
| `voiceChantKeys` | Every key sings a whole word, or one syllable |
| `voiceCharacter` | Who sings: By note, Deep, Warm, Bright, Pure, Heroic. In the window it stands in the place of Variety while a chant is set. |
| `voiceRobot` | A machine says the words. Singers is how wide it is, Section a voice an octave below, Effort how hard; Size and Stage act as on people. |

**The verse** (`ChantTurns`): every key, or every chord, sings the next word. Keys within 50 ms are one chord, a strummed one too.
After four seconds of rest, or nine beats of a song that runs, the verse begins again; so it does when a song starts or a preset
is loaded. With one syllable a key it goes through all the syllables, and after a second of rest nobody goes on in the middle
of a word. A Bowshots phrase always sings one syllable for every note or chord. A slide note bends the pitch and sings nothing.
Sixteen verses are ready in the window's menu: the Latin ones follow the parts of a Mass, the Elvish ones tell of a storm, a
hunt, a forge, a crown, a dawn, a snow and a road.

**No word is cut off.** A word that has begun is sung to its end, also when its own key is struck again. When a key comes no later
than 30 ms after the last one went up, the two words belong to one line: the last vowel lasts until the next word is there,
the mouth goes straight on to its first consonant, and voice and vibrato never stop.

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
choir. Light words lead to heavy ones, and a verse broadens before it rests.

**The mouth** (`ChantMouth.h`): a held vowel can be sung through resonators, a word cannot: resonators that slide from one sound to
the next sound like a filter that is being turned. So a chant is sung through a throat: a pipe from the folds to the lips in pieces,
wide here and narrow there, in which sound runs up and down. Lips, the tip and the back of the tongue come down on it like
fingers, and whatever that does to a voice happens by itself: the first resonance falls before the mouth shuts, and it is all
there again at once when it opens. The nose is a second pipe that leaves the first one at its fork. The hiss of an S begins where the
tongue leaves next to no room. Breath comes from the lungs, through the windpipe and through folds that are open or not, and then
through the same mouth. The shapes (`ChantShapes.h`, written by `tools/bench/chant_shapes.py`) are the ones whose resonances are
those of recorded singers, once for choristers and once for trained voices. Only every other piece is worked out for a sample,
as on one colour of a chessboard: the rest is a mirror of it.

**The singers** (`ChantSingers.h`): whoever sings alone is a trained man or woman, with throats fitted to nineteen recorded
professionals: the third, fourth and fifth resonance stand close together and ring, the vowels stay open, and the vibrato is there from
the first moment. By key nobody stands between a man and a woman. In a choir everybody has a throat, a pitch and a clock of
their own, a place on the stage by the note's place in the chord, and they begin a vowel some 28 ms apart. The notes of a chord go 60 % of
the way to where their intervals are pure. The E of a choir is as open as trained singers have it and its I a fifth more, as a
choir director asks for it: as shut as the recorded choristers sang them, a chord could be taken for an organ.

**Breath** lasts seven seconds. Whoever sings alone breathes where a phrase ends, the singers of a choir take turns, and where there
is no time between two words nobody breathes. Once a rhythm has been heard, a choir knows when the next key is due.

**The robot** (`ChantRobot.h`) is everything a choir is not: exact pitch from the first moment, the first vowel 40 ms after every key
and the second one a note value later (with Pace on Free the one nearest to a quarter second), a mouth of five formants that jumps from
sound to sound, a hiss of one bit, two saws at either side and two more an octave below. The same word is the same sound, sample for
sample.

**Loudness** (`ChantTrims.h`): every word, and every syllable alone, has a trim, so that all of them are equally loud to the
ear. The measure is the loudest fifth of a second, weighted as in ITU-R BS.1770. `tools/bench/chant_trims.py` writes the
file; run it after any change to a sound, twice, with the bench built anew in between.

## Set against recordings

Sixteen singers of the Choral Singing Dataset (Zenodo 1286570, CC BY 4.0) sing a Latin motet, one by one: the words of the choir are
set against theirs. The trained voices are set against nineteen professionals of VocalSet (1442513, CC BY 4.0), soft and loud keys
against all twenty of them. Only numbers were read off the recordings. For the consonants 27 places of the motet were measured, each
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
study](https://pmc.ncbi.nlm.nih.gov/articles/PMC3281965), that a ring belongs to solo singers and not to a choir from
[this one](https://pmc.ncbi.nlm.nih.gov/articles/PMC2763406), and the vibrato of trained singers from
[this one](https://pmc.ncbi.nlm.nih.gov/articles/PMC8995401). The pronunciation is that of
[church Latin](https://canticanova.com/latin_pron.htm), and that a choir puts its vowels on the beat and its consonants before it
is measured in [Hauck 2020](https://boris.unibe.ch/149910).

## Figures

At 48 kHz, groups of four unless it says something else:

- Something is heard 32 ms after the key at the latest, the voice after 96, behind two consonants after 109. A word is over 0.43 to
  0.94 s after the key, though it is held, and a second after that nothing is left.
- The second vowel stands within 7 ms of its beat, at any tempo and pace. Sung freely it comes 0.46 s after the key, whatever the
  tempo is, and as quickly as anybody can sing 0.17 s after it.
- The 96 are within 1.6 dB of their middle, from G2 to G5, the six characters within 1.0 of each other.
- Ten repeats: no two have more than 0.41 in common, and from the softest to the loudest it is 4.8 dB. A single singer's level wanders
  by 0.9 dB (standard deviation).
- Of sixteen words tapped a quarter of a second apart all sixteen are sung to the end. Between two words of a line the level falls by
  11 dB at most.
- The ring of a trained man stands 11 to 12 dB under his strongest tone, that of a heroic one 7, that of a pure one 20. A breath that is
  drawn is 38 to 49 dB under the singing.
- Eight held notes, in per cent of one core of the machine it was built on: one singer 5 to 8, a group of eight 8 to 13, the largest
  choir 15 to 24, the robot 3. A chant costs twice as much as the same choir on a vowel.

**Does it sound like people?** A listening program that has learnt 527 kinds of sound (Cnn14 of
[PANNs](https://zenodo.org/records/3987831)) hears the 48 presets with singers as singing, a choir or a chant 75 % of the time, and as a
machine or an instrument 6 %. It is a judge that must not be trusted alone: a room and long vowels please it, words made only of E, I, Y,
Ä and Ö do not, not even recorded ones, and whether it hears a man or a woman goes by the pitch.

**Can the words be understood?** A speech recogniser (pocketsphinx, a small one for English) had to pick each word out of the 48 of its
language, sung by one singer on four notes. Guessing gets 4 of 192. The singers get 87 in Latin and 81 in Elvish, the robot 157 and
148. It is a weak judge of singing: it got 10 % of the words of the sixteen recorded singers.

## Presets

Sixty at the end of the bank in a category of their own, twelve for each genre ([PRESETS.md](PRESETS.md)). What a chant needs from the
rest of a preset: a short attack and Sustain at the top, or the envelope of the synth cuts into the word; no air of the classic
choir (`choirAir` 0); no chorus and no echo; a room, because nobody has heard a choir without one.

## Tests

Render test section 31 (`JousimiesRenderTests <dir> 31`): the list and the plan of every word at every setting, when they
speak and that they end, loudness, Pace, Length, the verse and whose turn it is, words that are never cut off, Bowshots and
slides, repeats, the six characters, the robot, every control thrown under held notes, every sample rate and block size, the
cost, the sixty presets. A song made with 0.7.1 or before plays the same samples: `tools/bench/hash_presets.cpp` on the old bank
says so.
