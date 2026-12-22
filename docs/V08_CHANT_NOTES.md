# The chants of the choir (0.8.0)

A key can say a word: one of 48 short Latin chants, one or two syllables each, spoken by the whole choir of 0.7.0
([V07_CHOIR_NOTES.md](V07_CHOIR_NOTES.md)) and over by itself a moment later. It is synthesis like everything else in here.

"Starts with" puts one consonant in front of a held vowel, and a stab lasts as long as its key. A chant is another thing:
its consonants stand between two vowels or at the end as well, every sound in it has a time, and it stops the way a
breath does.

## The 48

| | |
|---|---|
| Creed | Resu, Domi, Incar, Lumi |
| Triumph | Glori, Victo, Magni, Regna, Omni, Fortu, Exul, Credo |
| Light | Sanctu, Hosa, Lauda, Stella, Caeli, Alle, Bene, Salve |
| Dark | Mise, Dies, Irae, Lacri, Morti, Tene, Noctu, Libe |
| Calm | Kyri, Agnu, Pace, Aeter, Requi, Dona, Ave, Amen |
| One syllable | Rex, Lux, Pax, Nox, Vox, Crux, Sol, Mors, Cor, Sanc, Glo, Dom |

They are spoken as in church: pure vowels, a rolled R, C before E and I as "ch", GN as "ny", X as "ks", QU as "kw", no H.
The list is `kChants` in `Source/DSP/Chants.h`. Presets and automation store the number, so a new one goes to the end.

## Four parameters

Appended after `voiceModel` (287 in all; the first 283 are where they were). A chant needs the lamp of Voices.

| | |
|---|---|
| `voiceChant` | None, or which chant. It takes the place of the two vowels, Morph, the vowel's envelope and LFO, and "Starts with". Everything else shapes the people who speak it. |
| `voiceChantPace` | When the second vowel comes: as it is spoken, or a 1/32 to a 1/8 after the key, by the tempo of the song |
| `voiceChantLength` | How long a syllable lasts: 60 to 150 ms over most of the knob, then up to 600. At its top the last vowel lasts as long as the key. |
| `voiceChantKeys` | Every key says the whole chant, or the keys take turns with the syllables. Keys within 35 ms are one chord and say the same one. After a second of rest the chant begins again. |

A Bowshots phrase always says the syllables in turn, one for every note or chord. A slide note bends the pitch and says nothing.

## How it is made

**The plan** (`ChantPlan`): when the note starts, the row of sounds becomes a row of gestures, at most eleven, each with a
time: what the folds, the lips, the nose and the tongue do from then on, how quickly, and what hisses or puffs. The first
vowel is there 50 ms after the key at the latest, because a key cannot be known ahead of time: whatever stands before it is
spoken as quickly as that takes. What stands before the second vowel comes early enough for the vowel to be on the beat.
Every note draws its own small differences in tempo and length.

**The singers** go through the plan one by one, each on a clock of their own: they agree within some 8 ms on a vowel and a
little less on the end. The tongue starts for the next consonant while the vowel still sounds, and the way to the nose
opens before an M or an N. An R is one tap of the tongue between two sounds and two at the start or the end of a word. The
puff of a K has the colour of the vowel after it.

**The end** is the breath letting go, not the envelope of the synth: a chant ends with the key still down, and a key that
was only tapped says it to the end.

**Loudness** (`ChantTrims.h`): every chant, and every syllable alone, has a trim, so that all of them are equally loud to the
ear. The measure is the loudest fifth of a second, weighted as in ITU-R BS.1770. `tools/bench/chant_trims.py` writes the
file; run it after any change to a sound, twice, with the bench built anew in between.

## Set against recordings

Sixteen singers of the Choral Singing Dataset (Zenodo 1286570, CC BY 4.0) sing a Latin motet, one by one. 27 places in it
were measured, each in all the voices that sing it. Only numbers were read off them. The middle half of the singers, levels
against the vowel beside the sound:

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
2.5 seconds, and four people on one part begin a vowel 33 ms apart. A chant is spoken on a beat. So levels, colours and
the way a sound opens are those of the recordings, and the lengths are shorter:

| | At the start, ms | Between vowels, ms | At the end, ms |
|---|---|---|---|
| S | 45 | 65 | 85 |
| F | 45 | 60 | |
| V | 40 | 50 | |
| T, K, P | 3 and a puff | 45 and a puff | 50 and a weak puff |
| B, D, G | 30 | 42 | 50 |
| R | two taps in 50 | one of 20 | two in 50 |
| L, N, M | 42 to 45 | 45 to 55 | 75 to 90 |

**From print, because the recordings do not have them:** V ([Jongman, Wayland and Wong 2000](https://core.ac.uk/download/213404718.pdf)),
the two taps of an R at the start of a word ([a study of Spanish trills](https://arxiv.org/pdf/2609.17424)), G, NY and NG (as K
and N with the tongue in another place). The pronunciation is that of [church Latin](https://canticanova.com/latin_pron.htm), and
that a choir puts its vowels on the beat and its consonants before it is measured in [Hauck 2020](https://boris.unibe.ch/149910).

## Figures

At 48 kHz, groups of four unless it says something else:

- The first vowel is there mostly 20 to 40 ms after the key, after an S or an F up to 68. A chant is over 0.25 to 0.48 s after
  the key, though it is held; 0.3 s later nothing is left.
- The second vowel stands 10 to 14 ms after its beat, at any tempo and pace. As spoken it comes 0.16 to 0.22 s after the key,
  whatever the tempo is.
- The 48 are within 1.6 dB of their middle, from G2 to G5, syllables alone within 1.0.
- 404 of 420 vowels are nearest to the vowel they should be, by their first two formants.
- Ten repeats: no two have more than 0.79 in common, and from the softest to the loudest it is 4.8 dB.
- They cost 5 to 8 % more than the same choir on a vowel (instructions counted).

**Can the words be understood?** A speech recogniser (pocketsphinx, a small one for English) had to pick each chant out of the 48.
Guessing gets 2 %. One singer: 65 %, four 54 %, eight on the stage 45 %, the largest choir 40 %. It is a weak judge of singing:
it got 10 % of the words of the sixteen recorded singers. Most often it took Lumi for Omni, Lacri for Pace, Noctu for Fortu,
Libe, Irae and Tene for Bene, and Lux, Nox, Vox and Crux for each other. How loosely the group sings (Human), how many it
is, Effort and Mouth made no difference that its own scatter does not hide.

## Presets

Forty at the end of the bank, eight for each genre ([PRESETS.md](PRESETS.md)). What a chant needs from the rest of a preset: a
short attack and Sustain at the top, or the envelope of the synth cuts into the word; no air of the classic choir (`choirAir`
0); the chorus off. The VOLUME slot of the matrix is a factor of 1 plus its amount, so a crescendo starts low (a negative
amount from the mod envelope) and does not end high. The compressor holds a crescendo back.

## Tests

Render test section 31 (`JousimiesRenderTests <dir> 31`): the list and the plan of every chant at every setting, when they
speak and that they end, loudness, Pace, Length, whose turn it is, Bowshots and slides, repeats, every control thrown under
held notes, every sample rate, the cost, the forty presets. A song made with 0.7.1 or before plays the same samples:
`tools/bench/hash_presets.cpp` on the old bank says so.
