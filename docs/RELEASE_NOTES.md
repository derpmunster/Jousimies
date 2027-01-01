Jousimies is a freeware synthesizer for strings, pads and choirs: the sound of the string machines of the 1970s and 80s, crossed with a granular layer and a formant choir. Bowed and plucked players and a choir on a stage, which also chants in Latin and Elvish, can take the place of the machine and its choir. Everything is synthesis, there are no samples. No activation, no account, and it never goes online. Its home is [eetusalin.fi/projects/jousimies](https://eetusalin.fi/projects/jousimies/).

## Download and install

- **Windows, the quick way:** `Jousimies-1.4.0-Windows-Installer.exe`. It finds your FL Studio and puts in the FL Studio plugin, the VST3 plugin and the standalone app, whichever you want. Close FL Studio first. Jousimies is not signed by a company, so Windows may show a blue box the first time: click More info, then Run anyway.
- **Windows, by hand:** `Jousimies-1.4.0-Windows.zip`. Nothing has to be installed and the app runs from anywhere, also from a USB stick.
- **Mac, the quick way:** `Jousimies-1.4.0-Mac-Installer.pkg`, for Intel and Apple Silicon: the VST3 plugin, the Audio Unit and the standalone app, whichever you want, for everybody on the Mac or only for you. macOS stops it the first time, because Jousimies is not sold through Apple: click Done, open System Settings > Privacy & Security, scroll down and click Open Anyway. What it has put in opens without a question.
- **Mac, by hand:** `Jousimies-1.4.0-Mac.zip`, with the same three.

The user's guide, `Jousimies Users Guide.pdf`, comes with all four, and `INSTALL.txt` in the zips has the steps. On Windows by hand, in short:

- **FL Studio (recommended there):** copy the folder `FL Studio\Jousimies` into `...\Image-Line\FL Studio <version>\Plugins\Fruity\Generators\`, then scan for plugins. Only this native version gets FL Studio's slide notes and per-note pitch, pan, volume, Mod X and Mod Y.
- **VST3:** copy `VST3\Jousimies.vst3` to `C:\Program Files\Common Files\VST3\`.
- **Standalone:** run `Standalone\Jousimies.exe`. It can be played from the computer keyboard.

## New in 1.4.0

- **Cinematic Hits,** a new category with 23 string hits and 41 with voices. The strings: one key, one blow. Hammers in minor and major, open fifths, clusters, snapped and wooden strings, a tremolo that grows, hits with a choir behind them, and last chords. Hard keys are played differently from soft ones, and no two strikes are the same.
- **A tab Hits** beside the envelopes on the Synth page, for every sound: **One key strikes** puts octaves, a fifth, a minor or major chord or a cluster on each key, and all of its notes follow the bend of the key. **One shot** makes the sound end by itself, after Attack and Decay. **Tail** is a hall of its own behind the hit.
- **Voices that cry out:** men and women who belt, scream, growl, shriek or gasp on the note of the key, alone or in a crowd of 24. They stay in tune, so they can be played as melodies and chords, and every note is a performance: it is reached from below, swells, shakes and falls away. Forty presets for film, games, musicals and metal use them, voices alone. Add the strings yourself and a lone singer keeps the note of the key while they strike the chord. **Voices that cry out** in the tab Hits puts them into any sound of the Voices. **Grit** goes from a clean belt to a scream, **Fierce** makes the same voice angrier, sharper and harder from its first moment, without a scratch in it, **Steady** holds the pitch still: the vibrato goes over into the loudness, and a crowd sings closer together. **Diction** makes the word clear: a spoken Yah or Yeah, an H with breath behind it, however short the key.
- **To piano roll writes notes you can hear.** In FL Studio the notes could arrive with their volume at nothing. They now come with the loudness they are drawn with.
- **Players no longer vanish under the synth when Cutoff closes.** In sounds that mix them with the string machine or with singers, the bows fell much more than the rest did. With Cutoff where the preset has it, everything sounds as before.

Songs and presets made with 1.3.0 sound as they did, with one exception: where bows play beside the string machine or singers and Cutoff is turned down, the bows can be up to 5 dB louder.

## New in 1.3.0

- **Cutoff works on the voices.** Until now the knob did nothing in the 302 presets that sing with the Voices engine, such as Soul Choir Oh. Turn it left and the singers get darker, right and they get brighter. Once Cutoff is turned down, Resonance, Key follow and the filter Envelope are heard on them too, for every note by itself.
- **Five filter types,** in a menu beside the title Filter on the Synth page: **Low-pass 24 dB** (the filter you know), **Low-pass 12 dB**, which is gentler, **Band-pass**, **High-pass** and **Notch**. They work on the string machine, the choirs and the acoustic players. On acoustic players both low-passes set how bright the bow is, as before, and sound alike.

Songs and presets made with 1.2.0 sound as they did, until you turn Cutoff on a voice or choose another filter type.

## New in 1.2.0

- **A new look, in three versions.** Under **Look** in the header, right of Keyboard: **Scene**, a violin maker's workshop on a winter night with northern lights behind the pad, which follow the pad and the sound; **Dark**, the navy panel you know; and **Light**, the same on paper. Dark and Light are made to be read easily: strong contrast, no pictures, and nothing told by color alone. Every control is where it was. The choice is kept for your computer and is no part of a preset or a project.
- **Browser** (it was called Presets) is now the first page, and works as TapparSAW's does: everything from A to Z in two columns, with counts beside every category and style, a bar of letters to jump by, Recent, and arrow keys. Click a preset and you hear it (**Play on click** switches that off, and nothing sounds while a song plays). **Hear it** plays it again, and **More like this** puts the closest sounds first.
- **What plays by itself is marked.** Bars beside a name are a trance gate, climbing steps a filter that moves in time with the song, and joined notes a phrase of Bowshots. A menu shows only those, or only the sounds you play yourself. Your own presets are marked too.
- **Stop stops the phrase:** pressing Stop in FL Studio, or in any other host, now also stops the player of Bowshots, whether Play, a chord kept by Hold or a held key was playing it. It does not start again by itself: press a key or Play. Before, the phrase went on after the song had stopped.
- **Felt Quiet Quartet:** its four players now play on the bowed string. A held note is no longer an even drone: its overtones and its brightness move as a player's do, and the vibrato is wider and slower. It takes more CPU than before, about 15 % of a core for eight held keys instead of 9.
- **Small things:** the long names of presets and categories are written out in full, and the icon and the pictures of both installers go with the new look.
- **The demo reel is new,** and comes with a video: nineteen sounds in two minutes, one player at first and everything together at the end.

Songs and presets made with 1.1.0 open as they were.

## New in 1.1.0

**Bowshots for players and singers: 73 new phrases**
- Bowshots now has 1,273 phrases. The 73 new ones are written in parts: a lead, the voices under it, a bass. Every note has a color and a length, so the players choose their stroke and the choir its word, as they do from a piano roll.
- Nine are for **Intelligent Strings**, one for each of the forty **Performance Strings**, and one for each of the 24 chants whose words go by note color. Load one of those sounds and its phrase is already chosen. Bowshots stays off until you switch it on.
- Two new roles in the list, **Players** and **Singers**, and three new genres, **Pop**, **Folk** and **Ambient**.
- They are played, not read out: a few milliseconds off the grid, long notes that swell and give way, a vibrato that grows, notes of a line slurred under one bow.
- **To piano roll** and the MIDI file bring the colors and the lengths along, so your song plays the phrase the same way with Bowshots off.
- Flair varies the leading part only. The others keep to what is written.

**Automation in a phrase**
- A phrase can move the sound while it plays: the cutoff, the resonance, the pan, the volume, the bow, the vowel, the grains, the ensemble, Mod X or Mod Y. It works the same in FL Studio, the VST3, the Audio Unit and the standalone app.
- Eight phrases have some, where it adds something. The list says **Automation** beside them, a filter shows only those, and the page says in words what moves.
- **As written** plays what the phrase has, **Off** plays only the notes, and **Your own** gives you four lanes, each with what moves, how, how long one shape takes and how far it goes.

**Voices**
- **Alive**, beside Vowels: no two notes of a singer are the same. It is made after recorded singers: how a note begins and lets go, how its loudness and its color drift.
- Two more sliders for the vibrato: **Speed**, and **Build-up**, how long a held note takes to reach its full vibrato.
- **Detail**, beside Alive: a singer alone says the words more plainly, and every voice of a choir changes color by itself.
- 252 presets of the categories Choirs and Chants sing the new way. Machine voices stay as they were, and so do the chants with words by note color, but for the four named below. Large choirs use about a third more CPU.
- With Alive up, a singer alone closes the mouth at a D, a B or a G, and keeps a quick run on one vowel.
- Snow, Backing, Elven Quartet and Solo Vowels in Colour have steadier voices, and Indie Close Violin, Indie Solo Cello and All-Round Solo Violin a little more room around them. Apart from those three and the held strings below, all sounds outside Choirs and Chants are as they were in 1.0.0.

**Lighter strings**
- The bowed players of Acoustic take less CPU while they hold a note: the Performance Strings 13 % less in all, the Acoustic Strings about 10 %, the heaviest pad, Ambient Slow Swell, 22 % less.
- 160 held string sounds are another take of the same players by it, as from one playing to the next: the level and the tone are the same, the small chance movements are not. Short strokes, the bowed string and every other sound keep each sample.

**A keyboard in the window, and MIDI controllers**
- **Keyboard**, beside the name, shows 88 keys under the pages in every version. The lower on a key you click, the harder it plays. Gold keys are the ones that sound, the notes of a Bowshots phrase too.
- The standalone app finds MIDI controllers by itself, also when you plug one in later. Right-click a control, choose **Link to controller** and move a knob: from then on the knob moves it.

**The words in the window**
- The window, the texts and the guide are in US English now. The names of the presets stay as they were, so your songs and your favorites find them.

**Your songs**
- Songs made with 1.0.0 open as they were. Twenty-one new parameters stand at the end of the list, so your automation stays where it belongs.

## New in 1.0.0

**Intelligent strings: the players read the notes**
- **One sound for every stroke.** A string player does not change instruments to pluck a note. With **Intelligent** on, on the new picture **Notes** of the Acoustic panel, every note is read before it is played: no key switches, no second preset. The sound for it is **Intelligent Strings**.
- **The color of a note chooses its stroke.** In FL Studio's piano roll: color 1 reads by itself (Auto), 2 is bowed, 3 staccato, 4 spiccato, 5 pizzicato, 6 tremolo, 7 marcato, 8 harmonics, 9 snap pizzicato, 10 col legno, and 11 to 16 read by themselves again, as parts of their own. A click on a color gives it another stroke, and FL Studio shows the names in its color picker. In other programs the MIDI channel is the color.
- **Auto goes by the length of the note.** Under 150 ms it is plucked by a soft key and bounced by a hard one, under 400 ms it is a staccato as long as its note, longer it is bowed, and from 1.2 s on with the whole bow, a vibrato that grows and a soft key that swells in. One pitch more than six times a second becomes a tremolo.
- **Velocity is more than loudness, in every color.** Up to 35 the bow is slow and over the fingerboard, with hardly a vibrato; 36 to 75 is plain; 76 to 105 is accented, with more rosin, and a staccato is hammered; from 106 the bow bites at the bridge and a pluck snaps. FL Studio's usual velocity of 78 % is already accented, unless the sound says otherwise with **Plain at**: the factory sounds that read play it plainly.
- **One color, one line.** Notes of a color that overlap are slurred under one bow and the finger gets there as a finger does: 28 ms for a tone, 60 ms for a fifth, 90 ms for an octave, and **Legato glide** makes it fall at once or take twice as long. No two slides are alike, and now and then one is carried over. Notes that touch turn the bow. Detached notes go down-bow and up-bow in turn. Notes of different colors are different players: they never slide into each other and never stop each other.
- **Slide notes and bends** move a finger along the string: thrown far it lands a shade past the place and settles, and a small slow bend widens the vibrato instead. In FL Studio a slide note bends only the notes of its own color.
- **On a played keyboard** nobody knows how long a note will be. It begins with the bow, and a key let go at once leaves the string ringing like a pluck (a soft key) or a bounced bow (a hard one). A true pluck there needs the color, or the channel, that plucks.
- **Intonation**, from Perfect over Natural to Expressive: the leading note and the major third of the key 8 and then 16 cents high, a soloist 4 and 8 over the others, a fast run up to 7.5 and 15 either way, every note beginning a little off and settling, a vibrato whose middle lies under the note, and every color with a middle of its own.
- **Frills** (the Amount beside Frill): a long note after a rest slides in from below, a very soft long note high up becomes a harmonic, a very short note a step under or over a long one is its grace note, and long notes turn the bow.
- **Stroke sensitivity**, **Vibrato delay** and **Solo to section** (from one soloist to 22 players with one control) are on the same panel.
- **To piano roll** writes seventeen bars of test phrases into your pattern, every stroke in its color. In other programs you drag the same bars into the song as MIDI.
- Mod wheel and expression (controller 11) belong to the MIDI channel they come on while Intelligent is on.
- Not there yet, and not faked: martelé as a stroke of its own (a firm staccato stands in), the rub of a fingertip that slides, and intonation by the chord that sounds (the key is heard from what has been played).
- With Intelligent off nothing has changed: every sound of 0.8.0 plays as it did.

**Performance Strings: forty sounds, each made for one job**
- A new category on the Presets page, by use: pop and ballad, hip-hop, trap and R&B, house, disco and trance, film, game and trailer, indie and folk, ambient and modern classical, and four ensembles by size. Load one and play: the pad stays a pad, the pizzicato plucks from the first key, the ostinato bounces.
- Each uses two to four strokes, not all ten. Color 1 is the job. Where a second or third color does something, the description says what. All other colors play as color 1.
- FL Studio's usual velocity plays plainly in all of them. Harder keys accent, softer keys play softly.
- Four new controls on Notes settle this for your own sounds: **Short notes** (what a very short note is: plucked or bounced, a staccato, or bowed), **Short up to** (where short ends), **Plain at** (the velocity that plays plainly) and **Tremolo** (whether a repeated pitch shakes).
- **Intelligent Strings**, the one sound for everything, is now set for a whole arrangement: very short notes are staccato, nothing plucks or shakes by accident, and the colors still choose every stroke.
- New genres on the Presets page: Hip-hop and Indie.
- **No two notes alike.** A soloist or a quartet that reads its notes never plays a note twice the same way: the bow a hair heavier or lighter, nearer the bridge or further, the vibrato a moment sooner. It is small, and **Human** sets how much.
- **A change of stroke is prepared.** The first tremolo after bowed notes grows out of a lighter bow, and the first short stroke or pluck after the bow begins softer. A part that comes in among others is as loud as its notes are drawn: a soft entry is written with velocity or note volume.
- **A held note is not held still.** A down-bow leans from the heavy end of the bow to its tip, an up-bow the other way, the arm never keeps its weight and its place for long, and a line is played toward its high notes. All of it small, and with **Human**.

**A string under a bow**
- **Bowed string**, a new slider on the picture Instrument of the Acoustic panel, beside Body and Tremolo. Above zero the wave of every player on a held note is no longer drawn: it comes from a string under a bow that sticks and slips, with a bow of some weight at some place on the string. A turn of the bow, a slide and the start of a note are then things that happen to a string, the overtones of a held note drift each by itself, and a finger that changes position slides in one of the three ways players do.
- It was set against recorded players, each alone in a room without echo. A program that is asked to tell our note joins from theirs is right 60 % of the time; it tells two recorded violinists from each other 59 % of the time.
- Three of the Performance Strings are on it: **All-Round Chamber Strings** (now five soloists who play in tune with each other), **Soul Section Slides** and **Disco Stabs** (its long notes).
- It takes more of the computer: as these three sounds are played, about 10 to 13 % of one processor core instead of 6 to 8, and more under a chord of many keys. At zero, where every other sound has it, nothing has changed and nothing costs more.
- **Vibrato delay** goes down to 150 ms now (it ended at 250).

**Frills, and sounds set right after playing them**
- **Speed**, a new slider beside Frill and its Amount: how fast a frill goes, from half as fast to twice as fast, whatever its Amount. A frill runs in seconds, not in time with the song.
- **Hold**, a new slider beside it, for the frill Fall: how long a note keeps its pitch after the key is let go, before it slides off (up to 800 ms). At nothing it falls at once, as before. **Disco Falls** holds a quarter of a second now, which makes it playable on a keyboard.
- **Crushed String Pad** is crushed less far: soft notes and the ends of notes no longer break up.
- **Ghost Violin** has less bow noise, and what there is rises and falls over a long note.
- Six orchestra sounds no longer lean to the left on high keys: Fortepiano Orchestra, Marcato Orchestra, Orchestral Pizzicato, Orchestral Staccato, Orchestral Tremolo and Widescreen Strings.
- **Diving Pizzicato** droops a whole step instead of diving a fifth, and the flick before every stroke of **Flicked Riff Strings** is twice as fast, so that a stroke is on its note sooner.
- **Loose Pizzicato Loop** is now **Boundless Pizzicato Loop** and plays the phrase Boundless Shuffle. Plucked Trance Arp, Strolling Staccato and Wood-Block Strings play phrases that suit them better. A song keeps the sound it was saved with.

**Chants**
- A word that begins with an S, a T, a K or a P and goes on from a word that ended with an L, an N, an M or an R is no longer sung flat (by up to 80 cents). The pitch gave way at the consonant and did not come back for the vowel.

**Envelopes**
- A slider for the curve of the attack, the decay and the release of every envelope, beside its time. Right of the middle that part moves early, left of it late. The picture shows the curve as you move it.

1,275 presets.

## New in 0.8.0

**The choir chants, in Latin and in Elvish**
- One key, one word: 96 short chants of one or two syllables. 48 are Latin: Resu, Domi, Incar, Lumi, Glori, Sanctu, Dies, Kyri, Amen, Rex, Lux and 37 more. The other 48 are Elvish, a language of our own that nobody speaks, with the hard sounds of Finnish, Estonian and Sámi and a Finnish accent: Torrak, Vihkar, Skarro, Tsarrik, Drohkan, Sielva, Aurrin, Korr and 40 more.
- **Sixteen words in one sound, by note color.** In FL Studio's piano roll the color of a note chooses its word: basses on one word, sopranos on another, tenors on a long vowel, all in one pattern. A word fits the length of its note, and a slide note bends only the notes of its own color. In other programs the MIDI channel chooses the word, or sixteen silent keys below the singers.
- **To piano roll** writes four bars for four voices in their colors into your pattern, ready to be changed. In other programs you drag the same bars into the song as MIDI. **Sets** fill all sixteen places at once: a Mass, a requiem, a feast, the storm, the hunt, the dawn, or vowels with Amen.
- **Or a verse:** every key, or every chord, sings the next word, and after four seconds of rest the verse starts again. 16 verses are there to begin with, from the Kyrie to The crown.
- **No word is cut off.** However short the key is, its word is sung to the end. Hold each key until the next one comes, and the words go over into each other as one line: one singer, one breath, one phrase that grows and eases.
- **Five held vowels:** Ah, Eh, Ee, Oh and Oo sound for as long as you hold the key.
- **People, not a filter.** Lungs, vocal folds, a throat, tongue, lips and nose are worked out for every singer. They were set against recordings of twenty professional singers and sixteen members of a choir (which were only measured; nothing of them is in the synth).
- **One voice alone is not a machine.** No singer repeats a swing of the vocal folds exactly, because air goes through them, and that air is heard between the overtones. Whoever sings alone has as much of it as recorded soloists have, so a single voice does not drone. With Breath below 20 % there is less of it, and at nothing it is gone.
- **Every sound has a beginning, and every syllable a rest.** Air comes first, then the voice grows: L, M and N hum in, and no T or K ticks. Wherever a consonant stands between two vowels, the voice rests for an eyeblink.
- **A rolled R**, as trained singers roll it: two light taps between two vowels (Glori, Kyri), three beside a consonant and at the end of a word (Morti, Cor), four or five where it is written twice (Torrak, Korr).
- **Every word is a performance.** Each has a stress and a pace of its own, the whole choir shares one gesture, and no two times are the same. A soloist breathes where a phrase ends, a choir takes turns.
- **Voice type** chooses who sings: bass, baritone, tenor, countertenor, contralto, mezzo-soprano or soprano, alone or as a whole choir, or whoever is at home on the key. Each has a throat, a weight and a vibrato of its own, and no key is silent.
- **Register** chooses how they sing: chest voice, head voice, a mix of both, falsetto, whistle voice or vocal fry. By note does what a trained singer does: the chest voice goes over into the head voice, and you do not hear where.
- **Robot** lets a machine say the same words: hard, buzzing, always exact and always the same.
- **Pace** puts the second syllable where a choir would sing it, or on the beat: a 1/32 to a 1/8 after the key, in the tempo of the song. **Length** goes from clipped to long; with the knob at its top the last vowel lasts as long as the key. **Each key** sings the whole word or one syllable of it.
- All sixteen words are at the bottom of the Voices panel, with their numbers. The ones you hear are gold, a word you choose is sung at once, and a click on its number sings it again.
- 84 new presets in a category of their own, **Chants**, which makes 1,204: 21 for the voice types and registers, 9 choirs on one word or one vowel, 12 Latin verses, 11 in Elvish, 7 for the robot, and 24 for writing by note color, from Mass in Colour to Elven Children in Colour.
- 30 more **Choirs** that hold a vowel with these voices, which makes 1,234: whole choirs, sections of one voice type, small groups, soloists and registers, and five that sing the next of four vowels with every chord. They stand beside the choirs of 0.7.0, which are as they were.

**Everything else**
- **Fuller violas, cellos and basses.** Low strings, on the Instrument half of Acoustic, chooses their wooden bodies for held notes: Smooth is what they had, Full has more of the wood in it, and overtones that move with the vibrato as a violin's do. The presets keep Smooth, as they were made with it.
- **Legato for sections.** A switch beside it. On, a section joins the notes of a tune under one bow, as a soloist does: the next note is there at once, the one before does not ring on, and every vibrato goes on. In FL Studio every note color is a part of its own, so a tune keeps to itself over chords; in other hosts every MIDI channel is. It is off in every preset: there every key is a new stroke, as before.
- **Soft starts.** A knob on the same half. Turned up, a soft key swells in slowly, as a quiet note is bowed, and a loud key starts at once: recorded players differ in this more than in anything else between soft and loud. It is at nothing in every preset: there a soft key starts as quickly as a loud one, as before.
- **Forty of the older presets are made anew:** the ones whose notes were uneven along the keyboard, whose chords were thin, or that had a near twin in the bank. They keep their names and places. A project keeps the sound it was saved with; whoever chooses one of the forty again gets the new one.
- **A Mac installer.** It asks which parts you want and whether they are for everybody or only for you.
- Presets that only sing need less computing power: the string machine rests while nobody hears it. And every instance needs less while nothing changes: a silent one about a fifth less.
- A damaged project or sound file can no longer leave Jousimies silent until it is loaded again: a value that is no number gets what the control has when nothing is set. The same goes for anything of that kind a host sends.
- In FL Studio's hint bar a value names its unit once.
- Projects made with 0.7 and earlier load and sound as before: the twenty-six new parameters are added at the end.

## New in 0.7.1

- **A Windows installer.** It finds every FL Studio on the computer, asks which parts you want, waits while FL Studio has the plugin open, and can take all of it away again. Your own presets always stay.
- **A user's guide** of all four pages and every control, with pictures: installing, FL Studio's slide notes and automation, other music programs, playing from the computer keyboard, and what to do when something is wrong.
- **An icon:** the Sagittarius sign, white on navy, for the app and the installer.
- **The About page** (a click on the name Jousimies) says in short what you may do with Jousimies and links to [eetusalin.fi](https://eetusalin.fi).
- 21 of the Rhythmic presets had a description that broke off. They say now which kind of phrase a key plays.
- Lists that cut off their longest words are wide enough now: Frill, the scale of Bowshots, and the step length of the trance gate.
- No sound has changed, and projects open as before.

## New in 0.7.0

**A choir of people who stand next to each other**
- The singers of the Voices engine have become a choir. Basses, tenors, altos and sopranos have throats of their own, set against recordings of real singers (they were only measured; nothing of them is in the synth). Nobody holds a pitch quite still and no two singers agree, so a chord sounds like many people and not like one voice copied.
- **Section** puts up to 16 more singers behind the ones you shape. **Stage** takes all of them from close by to their places on a stage: wide between the speakers, low voices nearer the middle, with the walls around them.
- **Nose** lets part of the voice out through the nose. The vowel MM and words that start with M or N go there by themselves, so a hum is a hum now, and it opens into a vowel without a seam.
- Nothing hums under the voices any more. Many choirs had a tone an octave below their notes. It is gone, and low notes are sung by basses.
- One or two singers join the notes of a line on one breath. Play a melody and they sing it.
- Notes begin on their pitch, with the small unrest of real singers. A "Doh" is spoken by a group.
- 137 choir presets are voiced again under their old names, and 40 new ones make it 1,120: large choirs, chamber choirs, humming choirs and solo singers, eight for every genre. The vocoder, robot and talking choirs sound as they did.
- Four singers a note need about half the computing power they did. The largest choir on its stage needs about three times as much as the string machine.

**Projects made with 0.6 and earlier**
- They load and sound as before: the new parameters are added at the end, and a project keeps the singers it was made with until you turn up Section, Stage or Nose or load a preset.

## New in 0.6.0

**Acoustic: strings with players, bows and wooden bodies**
- A second engine for the strings. Every note has one to six players, each with their own bow, tuning, vibrato and timing, on basses, cellos, violas and violins whose bodies answer every note differently. It does not try to be a copy of an orchestra: it goes from sections and soloists to sounds no orchestra can play.
- Section puts up to 16 more players behind the ones you shape, each with a tuning, a timing and a place of their own, and Stage takes all of them from close by to their desks in a hall. That way even a small group sounds like a string section.
- A soloist (Solo) plays a line the way one bow does: notes that follow one another are joined, and nothing slides unless you ask for it.
- Nine ways of playing: held notes, staccato, spiccato, marcato, pizzicato, snap pizzicato, tremolo, harmonics and col legno. Nine ornaments: a scoop, a slide, a fall, two grace notes, two trills, a swell and a fortepiano, with an Amount.
- The short strokes are played on real strings: a finger, a bow or the wood of a bow sets each player's string going, and a wooden box knocks and rings with it. Length and Knock set how long they ring and how much of the box you hear.
- At the top left of the Synth page stand three instruments now: Strings, Acoustic and Voices, each with a lamp. Switch on the lamp of Acoustic and the players take the place of the string machine. Machine lets it play on under them, for the best of both.
- Shape the sound by what the hands do (Players, Bow, Position from fingerboard to bridge, Vibrato, Movement, Texture, Rosin, Human) and by what they play (instrument, strings of gut, synthetic or steel, three violins, Size, Mute, Solo).
- Every note keeps its own expression: velocity and Mod Y press the bow, Mod X moves it toward the bridge, and a slide note in FL Studio is a finger that slides without a new start. Bow Pressure and Bow Position are new destinations in the mod matrix.
- 180 new presets in a category of their own, Acoustic Strings, which makes 1,080: sections, pads, solo instruments, short bows, pizzicato, ornaments, and blends with the string machine and the voices. 18 of them play a phrase while you hold one key.
- Acoustic needs about twice the computing power of the string machine, and up to four times with the largest section on the stage. Quality on Eco makes it lighter.

**A new look**
- The whole window is drawn anew, like a printed front panel: flat navy, white print, whole words and one typeface. Gold means on, or sounding at this moment; red means careful; what is not heard at the moment is gray.
- The preset stands in the largest letters at the top, beside the pages and the level that leaves the synth, which says "Too loud" when the limiter has to hold it back.
- Every control answers alike: drag (with Shift eight times finer), mouse wheel, double-click for the default, a click on the number to type one. While you hold a control its value stands large over it, and a gold arc round a knob shows where modulation has it now.
- The FX page has the way of the sound along the top, the numbers of the EQ point you have chosen, and the compressor as one table with the level of each band. The Bowshots page shows what sounds at the playhead, and the Presets page finds a sound by four short lists and a search.
- No control has gone, and names, automation and sounds stay as they are.

**Projects made with 0.4 and 0.5**
- They load and sound as before: the new parameters are added at the end, and Acoustic is off by default.

## New in 0.5.0

**Voices: a choir engine that sings**
- A second choir engine built like a voice instead of a string machine: every note has one to six singers, and each singer has their own vocal folds, throat, tuning, vibrato and timing. It is synthesis like everything else in Jousimies, with no samples.
- Switch on the lamp of Voices and the singers take the place of the classic choir; the pad then blends strings at the bottom with voices at the top.
- Controls: Singers, Effort (whisper to shout), Breath, Human (how loose the group is), Variety (how different the singers' vibratos are), Size (giants to children), Mouth (closed to wide), Voices (men, women, mixed, or by key) and Quality (Eco, Normal, High) for lighter or fuller use of the computer.
- Consonants: "Starts with" puts D, B, G, T, K, P, H, S, Sh, M, N, L, W or Y in front of every note, with a Strength control. That makes sung stabs such as "Doh", "Hey" and "Wow", and syllables such as "La".
- All 140 presets in the Choirs category are now sung by the Voices engine: full, soft, treble and men's choirs, whispers, talking choirs, syllables, 16 sung stabs and 16 ensembles of strings with voices. The other 760 of the older presets are unchanged. The classic string-machine choir is still in the synth (lamp off) and in presets of other categories.
- Projects saved with 0.4 load and sound as before: the new parameters are added at the end and are off by default.

## New in 0.4.1

- **Choirs sound like voices.** The vowel filter used to behave almost like a plain lowpass, so a choir preset came out as a dark string pad. Its formants are now real peaks with gaps between them, and the dull body under them is mostly gone. With the XY pad all the way at the choir end you now hear the choir alone, with no strings under it. All 140 choir presets are revoiced on top of that: the voice leads, the string-machine ensemble is nearly off on them, and a Morphing choir no longer drifts all the way over to strings. Every preset that uses the choir layer changes a little; the 900 presets are leveled again.
- **macOS build** (Intel and Apple Silicon): VST3, Audio Unit and the standalone app, in `Jousimies-0.4.1-Mac.zip`. It is the first Mac build and has been tested automatically only. The native FL Studio version is Windows only so far; in FL Studio on a Mac use the VST3.
- The PRESETS page is easier to read: larger text everywhere, and each preset takes two lines, its name and tags on the first and a short description on the second. The descriptions are now one or two short phrases.
- The window opens a little larger (90 % of its design size instead of 80 %). It can still be dragged to any size from its corner.

## New in 0.4.0

**900 presets and a browser for them**
- 900 factory presets: 180 each for Trance, House, Ambient, Cinematic and Pop, in nine instrument categories (Strings, Pads, Choirs, Brass, Leads, Keys & Plucks, Basses, Textures, Rhythmic). A third are Classic, a third Morphing (classic sounds that move by themselves, many through LFOs on the XY pad), a sixth Unique and a sixth Experimental. All are at the same loudness.
- The new PRESETS page filters by category, genre, character and pack, searches names and descriptions, and keeps favorites.
- Save your own presets under any category, genre and character, also new ones of your own. Load a preset from a file and save one to a file anywhere.
- Expansion packs: add a pack file (`.jbank`), or write all your own presets into one pack to give to others.

**A bigger window**
- Drawn envelopes on the right: Amp, Filter, Vowel and Mod. Drag the points, bend the segments, double-click to reset; the value shows while you drag.
- The Strings panel shapes a string sound with six named controls: Section, Bow, Body, Brightness, Size and Vibrato.
- New fonts, and any value can be typed in.

**Bowshots**
- 1,200 phrases: 200 classical, 200 cinematic, 100 jazz, 100 soul, 100 gospel, 200 trance, 200 house and 100 hip-hop, with a browser by genre, mood and role, a search, and Previous / Next / Random.

**Sound** (since 0.3.1)
- Chords no longer distort when Cutoff is low, and Cutoff has a much wider sweet spot.
- The choir goes through the filter and its envelope, has ten vowels with a clearer morph, a vowel envelope, and is as loud as the strings.
- Strings leave room for the bass, and can sound bowed: a rosin attack, a wooden body, vibrato that comes in late.
- A slower ensemble, more drift at full, a cleaner and stronger saturation, 32 voices.

**Effects, FL Studio and standalone** (since 0.3.1)
- Distortion Level, chorus Noise and noise gate, an EQ with up to six bells, and the compressor names its style.
- Right-click on any control opens FL Studio's own menu for it.
- A safety net against the synth going silent until it is reloaded.
- The standalone app plays from the computer keyboard, laid out like FL Studio's typing keyboard.

**Projects made with 0.3**
- Saved projects open as before. Presets are stored by value, not by name, so a project keeps its sound although the 0.3 test presets are no longer in the list. The Bowshots phrases 1 to 4 kept their numbers.

Free for everyone. License: see `LICENSE.txt` in the zip.
