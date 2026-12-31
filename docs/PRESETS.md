# Jousimies presets (1.4.0)

1,339 factory presets, all made with the synth alone (no samples): 900 for the string machine, its
choir and the singers, 180 for the Acoustic engine, 40 more choirs, 84 that chant, 30 choirs that hold
a vowel with the voices of the chants, one whose players read the notes ("Intelligent Strings",
category Acoustic Strings), 64 Cinematic Hits (one key, one blow, 41 of them with voices: [V14_HITS_NOTES.md](V14_HITS_NOTES.md)), and the forty of the category Performance Strings, each made for one
job in one kind of track (the table of them, and how dependable the one sound for everything is:
[V10_STRING_NOTES.md](V10_STRING_NOTES.md)).
They are one bank,
`Presets/Factory.jbank`, compiled into the plug-in and written by `tools/make_presets.py`.
Change a sound there, never in the bank.

## How they are filed

| | |
|---|---|
| Genre | Trance, House, Ambient, Cinematic, Pop, evenly but for the hits, which are all Cinematic; a few Performance Strings are Hip-hop or Indie |
| Category (in each of the first five genres) | Strings 40, Pads 36, Choirs 42, Brass 12, Leads 14, Keys & Plucks 18, Basses 10, Textures 12, Rhythmic 10, Acoustic Strings 36, Chants 16 or 17. Performance Strings 40 and Cinematic Hits 64 in all |
| Character | Classic, Morphing, Unique, Experimental. `python3 tools/make_presets.py Presets` prints how many there are of everything |

- **Classic**: the sound itself, with the mod wheel, velocity and pressure doing what you expect.
- **Morphing**: a classic sound that moves by itself: a slow LFO on the XY pad (strings to choir,
  ensemble to grains), on the filter or the vowel, or a mod envelope that keeps changing the
  sound for seconds while you hold it.
- **Unique**: one unusual thing: a choir inside a string sound, bent envelopes, grains a fifth
  away, bowing at the bridge, another chorus instead of the ensemble, a band-passed echo.
- **Experimental**: two rough things at once: random filter steps, pitch that will not hold
  still, sparse low grains, the wilder distortions, a gate of 5, 7 or 11 steps, a 20-second space.

Every description is one or two short phrases: what the sound is, then what sets it apart (or
how dark or bright and how fast it is).

## How the 900 are made

A preset comes from a recipe: one of 45 kinds of sound (a string machine, a bowed section, low
strings, a swell, a glass pad, a monk choir, a talking choir, a brass stab, a bowed solo lead, a
pizzicato, a growl bass, a grain cloud, a trance gate, a Bowshots phrase and so on). Presets of
one kind are spread evenly from dark to bright. The genre then bends the recipe: Trance is
brighter with long reverbs and dotted echoes, House is shorter and drier, Ambient is slow with
long spaces, Cinematic is darker and wider, Pop sits in between. Dance genres sync their LFOs to
the song. The same seed always gives the same preset, so the bank can be rebuilt exactly.

Strings, pads and choirs leave room for a bass and a kick: a low cut, and for most strings a
shelf down around 200 Hz. Low strings, basses and drones keep their weight.

## Forty of the 900 made anew (0.8.0)

`tools/bench/weakest.py` measures the 739 presets of the first 900 that are neither choirs nor Bowshots phrases, each against
the others of its recipe: how far apart its notes are in loudness along the keyboard (one long note on every C, as the ear
weights it), how thin a held chord is (the thirds of an octave that carry it, its width, its movement; a bass is not called
thin for standing in the middle) and how near its nearest neighbour stands. The forty weakest, taken in turn from the three
lists, have a row each in `ANEW` in the script: what was weak, and what is done about it.

| Weak in | | What is done about it |
|---|---|---|
| Uneven | 14 | Less of the choir that drifts in and out of nine of them (it is one filter for all notes, and a note that meets its first resonance came out 4 to 10 dB louder than its neighbours), for six of those vowels that resonate lower, and a lean of the loudness towards the low notes. From the lowest C to the highest they lay 8.9 to 14.5 dB apart and lie 3.8 to 7.7 dB apart. |
| Thin | 13 | The triple ensemble back under the grains that had pushed it aside, more of the ensemble or of a chorus, and for three basses a filter that opens and closes with every note. None got more bass. |
| Alike | 13 | More of what the name says, within what the description says. The nearest neighbour stood 1.2 to 1.5 away (2.5 in the middle of the bank) and stands 1.9 to 2.7 away. |

- Uneven: Shifting Unfold Pad, Signature Snap Bass, Lament Flutter Strings, Sweet Plucked Strings, Moving Warm Pad, Mist Night Pad,
  Rising Bedrock, Eclipse Inhale, Broken Reed Keys, Tundra Phase Pad, Starlet Square Pad, Simple Angel Pad, Downtown Ensemble
  Strings, Pastel Arp Pluck.
- Thin: Starlet String Machine, Hidden Poly Strings, Citadel String Machine, Pale Step Filter, Pulsar Adagio, Grand Pluck Bass,
  Anthem Synth Bass, Glacier Machine Strings, Zenith Anthem Lead, Satin Chord Stab, Soulful Faded Pad, Lounge Breathing Pad,
  Tension Double Bass.
- Alike: Shuffle Bowed Section, Postcard Round Bass, Analog Night Pad, Moonlight Short Strings, Floating Sub Bass, Dub Brass Stab,
  Dub High Strings, Sugar Snap Bass, Grand Riff Brass, Orbit String Section, Kingdom Air Strings, Smooth Soaring Lead, Golden
  Violins.

The owner heard old and new side by side and said yes, so since 0.8.0 the forty stand in the bank, in the places of the
presets they are made from and under the same names. A project keeps the values it was saved with, so a song made with one
of them sounds as before, and whoever chooses the preset again gets the new one; the bank of 0.7.1, in the history of the
repository, has them as they were. Render test 25 holds the forty to what they became, and
the 903 beside them to what they were in 0.6.0. Six descriptions changed with the values, in tone or in speed. A row added
to `ANEW` later changes a sound somebody may have built a song on, and needs the owner's yes again.

What the figures do not see. Seven of the uneven ones carry 2 to 6 dB more of a loud chord between 120 and 400 Hz than before,
because the choir that coloured them is turned down: they were leaner than their kind and stand within 1.4 dB of its middle
now, five of them with a shelf at 220 Hz. Two have a compressor of their own (Sweet Plucked Strings, Pastel Arp Pluck) and gain
little in a quick line. Hidden Poly Strings stays the thinnest of its kind, because its chorus is what sets it apart. And each
of the thirteen that had a twin was also compared plainly with its old self and with the twin, after an echo too faint to hear
had moved one of them far away on the scale (`tools/bench/README.md`, traps).

## Acoustic Strings (0.6.0)

180 presets of bowed and plucked players (the engine: [V06_ACOUSTIC_NOTES.md](V06_ACOUSTIC_NOTES.md)).
They follow the 900.

| Kind | | |
|---|---|---|
| Sections | 40 | violins, violas, cellos, basses, the orchestra, a quartet |
| Pads | 30 | slow bows, muted, at the fingerboard or the bridge, some into the grains |
| Hybrids | 22 | over the string machine, beside singers, through distortion or grains |
| Solo | 16 | one violin, viola, cello or bass at the front of the stage |
| Short bows | 26 | staccato, spiccato, marcato |
| Pizzicato | 22 | sections, one finger, a snap, a bass |
| Frills | 24 | tremolo, harmonics, col legno, trills, falls, slides, grace notes, swells |

These are not drawn from seeds. Each is a row in the script (`SECTIONS`, `PADS`, `HYBRIDS`, `SOLOS`,
`STROKES`, `PLUCKS`, `FRILLS`): name, genre, character, where it starts, its description, the engine's
controls that were moved, and the rest of the patch. It starts from one of the eight sounds the
owner had heard and found usable (`STARTS`). The first eight presets carry their names: Solo Violin, Smooth
Solo Violin, Bright Solo Violin, Plain Solo Violin, Violin Section, Orchestra Pad, Low Cellos, Deep Basses.
`--list FILE` writes down where each of the 180 starts and what was moved from there.

- 38 sections have 4 to 16 more players behind the ones you shape (Section, mostly 8 or 10) and sit on a stage
  (Stage), so even four players sound like a string section in a hall. In Loft Quartet every player has a
  part and a chair of their own.
- The 16 solos stand on the stage too. Notes that follow one another are joined under one bow, and none
  of these presets slides, scoops or begins with a grace note.
- The 58 that play short strokes (short bows, pizzicato, tremolo and col legno) have a Length and a Knock
  of their own: how long the string rings, how much of the wooden box is heard.
- The mod wheel presses the bow, or moves it to the bridge where the bow is hard already.
- 18 of them play a Bowshots phrase from one held key.
- A preset of violins alone wants the upper half of the keyboard, one of basses alone the lowest
  octaves. The levelling plays them there.

## The choirs (0.7.0)

Every preset of the Choirs category is sung by the Voices engine (`choirEngine` 1), and all but eleven of them by its
choir (`voiceModel` 1, the engine: [V07_CHOIR_NOTES.md](V07_CHOIR_NOTES.md)). The classic choir of the string machine
stays in the presets of other categories that use it (vox pads, vox leads, vox keys).

**140 come from recipes**, as the rest of the 900 do. Their kinds: full choirs, soft "ooh" choirs, treble choirs, men's
voices, whispers, talking choirs, syllables (a consonant on every note), 16 sung stabs (`choir_stab`: Doh, Dah, Bah, Hey,
Ha, Yeah, Hoo, Wow, Tah, Nah, Boh, Gah, each at least once) and 16 ensembles (`choir_ensemble`: the string engine and a
choir behind it). `to_voices()` hands them to the singers and `to_choir()` makes a choir of these. Both draw from
random streams of their own, so every other preset comes out value for value as it was.

- Mostly four singers a note in front, and up to 16 more behind them, by kind and genre. Ambient and Cinematic choirs
  stand far back on the stage, those of House and Pop nearer. Three of the stabs are one voice.
- Nothing sounds below them: outside the ensembles there is no string machine and no sub, and nowhere are there grains
  an octave under the notes. What used to move the XY pad or the chorus makes them sing softer and louder now.
- A choir agrees on its vowel unless an LFO or an envelope moves it, and nobody swings into a note. A "Doh" still falls,
  and its mod envelope has a long release, so that pitch and vowel do not swing back while the note dies.
- Eleven stay as they were in 0.6.0, because they are not meant to sound like people: the five vocoder choirs, the two
  robot choirs, Chart, Drifting and Moving Talking (or Speaking) Choir, and Stratos Mouth Choir.

The eight presets of Acoustic Strings that have singers in them were voiced again for the choir as well.

**Forty are rows of code** at the end of the bank (`CHOIRS` in the script), eight for each genre: name, genre, character,
kind, description, what differs from a plain choir (`CHOIR`), and the rest of the patch.

| Kind | | |
|---|---|---|
| Large | 12 | Anthem Choir, Choir of Dawn, Chorale in Sixteenths, Gospel Choir, Church Lift, Far Cathedral Choir, Tide of Voices, Frozen Breath, Full Oratorio, Before the Storm, Stadium Choir, Chorus Lift |
| Small | 9 | Sunrise Chamber Choir, Backing Trio, Call and Answer, Six at Dusk, Glass Treble, Chamber Requiem, Basso Profondo, Aah Stack, Barbershop Four |
| Humming | 10 | Humming Horizon, Hum in the Break, Basement Hum, Hum and Open, Village Hum, Lullaby Hum, Sealed Lips, Hum to Thunder, Hum Along, Hummed Doorbell |
| Solo | 9 | Lone Soprano, Siren Pair, Soul Soloist, Sliced Soloist, Voice in the Fog, Tenor Alone, Last Soprano, Bedroom Singer, Tuned Duet |

The mod wheel opens the mouth. The solo singers join the notes of a line, so play them one note at a time.

## The chants (0.8.0)

84 presets sing words ([V08_CHANT_NOTES.md](V08_CHANT_NOTES.md)), in a category of their own, Chants, behind the forty
choirs. They are rows of code as well: sixty (`CHANTS` in the script), twelve for each genre, and 24 for writing with several voices
(`IN_COLOUR`).

| Kind | | |
|---|---|---|
| Voice types | 12 | Basso Mors, Baritone Mise, Tenor Fortu, Cantor Pace (tenor), Countertenor Lumi, Contralto Lacri, Mezzo Lauda, Soprano Stella, Chapel Ave and Prima Donna Glori (sopranos); by note Omni Solo (one man) and Dona Solo (one woman) |
| Registers | 9 | Hero Victo and Diva Alle (chest), Mixed Voice Bene, Head Voice Oo, Falsetto Oo, Whistle Voice and Glass Ee (whistle), Crypt Tene and Morning Salve (fry) |
| Choirs, one Latin word | 6 | Resu Anthem, Domi Monks, Incar Sisters, Magni Kids, Regna Crowd, Hosa Foursome |
| Choirs, a held vowel | 3 | Anthem Ah, Titan Oh, Backing Eh |
| Latin verses | 12 | Gloria Mainstage, Lux et Nox, Kyrie Club, Soul Creed, Agnus at Dusk, Requiem for Women, Compline, Day of Wrath, Basilica Sanctus, Lone Penitent, Sunday Gloria, Latin Duet |
| One Elvish word | 5 | Aurrin Sunrise, Raskor Strike, Sielva Spring, Louhkan Under the Hill, Tsarrik Playground |
| Elvish verses | 6 | Elven Dawn, Elven Forge, Elven Snow, Elven Wanderer, Gathering Storm, Elven Lullaby |
| The robot | 7 | Stella Machine, Vox Robot, Torrak Machine, Toy Robot; verses: Machine Storm, Short Circuit, Machine at Rest |

Three rules hold for all of them. A word stands alone: nothing says it again, no echo, no gate and no phrase, and nothing cuts
it off. The voice is that of the engine, in a room, with next to nothing done to it afterwards: the low cut lies below the lowest
note a preset is meant for, so that the voice keeps its ground tone. And every voice type, every register and every held vowel
has presets of its own.

A verse sings its next word with every key or chord, and holds the last vowel until the key goes up. Lone Penitent, Elven Wanderer and Latin Duet are made for melodies. In
Soprano Stella, Baritone Mise, Diva Alle, Cantor Pace, Chapel Ave, Countertenor Lumi, Basso Mors, Hero Victo, Prima Donna Glori,
Omni Solo, Mixed Voice Bene and Elven Lullaby the last vowel lasts as long as the key too, and a held vowel always does. The other
words end by themselves. The mod wheel makes everybody sing harder and brighter.

**In colour.** The last 24 of them have sixteen words each, and the colour of a note in FL Studio's piano roll says which one it sings (in other programs its
MIDI channel; the panel can be set to low keys as well). Their names all end in "in Colour".

| Kind | | |
|---|---|---|
| Latin | 12 | Mass, Quartet, Requiem, Monks, Convent, Feast, Club, Sisters, Soul, Backing, Stadium and Machine in Colour |
| Elvish | 8 | Storm, Hunt, Dawn, Snow, Forge, Elven Quartet, Elven Children and Elven Machine in Colour |
| Held vowels | 4 | Vowels, High Vowels, Deep Vowels and Solo Vowels in Colour |

What was written for one of them can be sung by the next: the eighth word closes a phrase, and the last four are Ah, Eh, Oh and Oo for whoever holds
the chords (in the four of vowels these come first). A word lasts as long as its note. In the two quartets and in Solo Vowels every note is one singer:
the bass, tenor, alto or soprano who is at home on it. Elven Quartet sings one syllable a key, for melodies. The two machines are the robot's.

## Held choirs of the same voices (0.8.0)

Thirty presets at the very end of the bank hold a vowel with the voices of the chants: Ah, Eh, Ee, Oh or Oo, for as long as the keys
are down. They are in the category Choirs, six for each genre, beside the choirs of 0.7.0, which sing with the voices they had
(`HELD_CHOIRS` in the script).

| Kind | | |
|---|---|---|
| Large | 5 | Cathedral of Voices (Ee), Soul Choir Oh, Mist of Voices (Oh), Colossus Choir (Oh), Last Chorus Crowd (Ah) |
| One voice type | 8 | Sopranos of the Sunrise, Tenor Banner, Halo of Countertenors, Baritone Bed, Crypt Basses, Altos at Dusk, Dark Water Basses, Tenors in the Mix |
| Small | 4 | Mezzo Trio, Boys at Vespers, Studio Ahs, Studio Oohs |
| Solo | 5 | Soprano over the Break, Straight Tone Mezzo, Boy Soprano, Tenor Lament, Alto Lead |
| Registers | 3 | Falsetto Stack, Belted Ah (chest), Northern Women (chest) |
| Vowels in turn | 5 | Vowel Tide, Club Vowels, Slow Vowel Drift, Requiem Vowels, Doo-Wop Vowels |

The rules of the chants hold here too: a room and a low cut, no echo, no gate, no phrase. Those of the last row have four vowels, and
every chord sings the next one. Human stands at 60 % or a little above, higher than in the chants: a held note has no word
that would tell a voice from an organ pipe, only how it wanders and how far the singers stand from each other
([V08_CHANT_NOTES.md](V08_CHANT_NOTES.md), Presets). The mod wheel makes everybody sing harder and brighter.

## Levels

`tools/preset_stats.cpp` plays a C minor chord through every preset and measures it;
`python3 tools/make_presets.py Presets --level /tmp/preset_stats` trims each preset's Output so
that the loudest 0.2 s sits at -20 dB, and keeps the trims in `tools/preset_trims.json`. Add
`--only "Acoustic Strings"` to level one category and leave the rest alone, or `--last 30` for the last thirty of the bank.

Output ends at +6 dB, which is not enough for a pluck that is over in a moment. Short bows, plucks and
col legno therefore go through one gentle compressor, and its Output takes the trim (`struck()`).

## Tests

Render test 16 checks on every build that every preset has a name of its own, that the first 900 are
180 per genre with a third Classic, a third Morphing, a sixth Unique and a sixth Experimental, that
each plays a chord clean and in level, and plays every 30th through a four-chord phrase (the WAVs
are in the `test-renders` artifact). Test 25 checks that the 943 presets of 0.6.0 that do not sing with
the new choir are the old ones, value for value (but for the forty that 0.8.0 made anew, which are held to what
they became), and that the 180 of Acoustic Strings are spread evenly,
sound, keep clear of clipping and sit at -20 dB within 1 dB. Test 30 does the same for every preset with
the choir, test 31 looks at the sixty that chant and at the thirty held choirs behind them, and test 32 plays every word of
the 24 in colour.

## Your own presets and packs

- A preset is a small XML file (`.preset`) with real values: seconds, Hz, dB. Anything missing
  uses its default, so old presets keep working as Jousimies grows.
- Your presets: `Documents/Jousimies/Presets`. Each has a name, category, genre, character and
  description of your choosing.
- A pack (`.jbank`) is a `<JousimiesBank name="...">` with presets inside. Packs in
  `Documents/Jousimies/Packs` show up in the Browser under the pack's name. The page can add
  a pack and write all your presets as one.
