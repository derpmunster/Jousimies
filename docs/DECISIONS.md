# Decisions

What was decided, why, and what was rejected. Read the entry before you undo something that looks odd. Dates are of December 2026. **Owner** marks the owner's own word; the others were made while building, with the evidence named.

A new decision gets the next number at the end and a line in the index. A replaced one stays, with "Superseded by" in its status, here and in the index.

| | Decision | Status |
| --- | --- | --- |
| D1 | A native FL Studio plugin beside VST3 | Holds |
| D2 | A new engine stands beside the old one, never in its place | Holds |
| D3 | Realism by measurement against recordings, then the owner's ear | Holds |
| D4 | Bowshots: only Play starts a phrase | Superseded by D5 |
| D5 | Bowshots: on, a held key plays the phrase | Holds |
| D6 | US English for users; existing names keep their spelling | Holds |
| D7 | The machine stays reachable; load comes after sound | Holds |
| D8 | Older presets change only with the owner's yes | Holds |
| D9 | Performance Strings: one sound for one job | Holds |
| D10 | Look: one printed navy panel | Superseded by D11 |
| D11 | Three looks: Scene, Dark, Light | Holds |
| D12 | The Browser follows TapparSAW's | Holds |
| D13 | The reader softens a part that comes in | Superseded by D14 |
| D14 | An entry is drawn, not decided | Holds |
| D15 | Held notes are played ahead | Holds |
| D16 | Automation only in phrases that gain from it | Holds |
| D17 | When the song stops, the phrase stops | Holds |
| D18 | Cutoff on singers is measured from its home | Holds |
| D19 | Voices of hits: an engine of shouts beside the choir | Superseded by D20 |
| D20 | Cries: the approved singers at full force, nothing added | Holds |
| D21 | Keys struck within 60 ms are one blow | Holds |
| D22 | The site is the home of the plugin | Holds |
| D23 | A release takes the finished packages | Holds |
| D24 | The owner provides the reels | Superseded by D25 |
| D25 | Agents make the reel by script, the owner approves it | Holds |
| D26 | `main` follows releases; work goes on in the release line | Holds |
| D27 | Relatives share code by copies, fixes go by hand | Holds |
| D28 | The guide's source is a private document of the owner's | Holds |
| D29 | The engine is free of JUCE, with a filter of its own | Holds |
| D30 | Floating point stays strict | Holds |

### D1. A native FL Studio plugin beside VST3
20 December. FL Studio gives slide notes and per-note pan, volume, release and Mod X and Y only to native plugins ([STAGE1_NOTES](STAGE1_NOTES.md), "important finding"). Hence a wrapper of our own, and a `NoteKey` for each note instead of a global pitch bend.
Status: holds.

### D2. A new engine stands beside the old one, never in its place
0.5.0 on. **Owner,** for the first singers: keep the classic choir and add a separate engine. Every engine since is chosen by a parameter whose default is the old one (`choirEngine`, `voiceModel`, `stringEngine`), so that older songs sound as they did.
Status: holds.

### D3. Realism by measurement against recordings, then the owner's ear
0.6.0 on. Throats, wooden bodies and habits of players are fitted to many recorded people, and the recordings never enter the repository or the plugin. Rejected: setting a formant by ear or eye ([V07_CHOIR_NOTES](V07_CHOIR_NOTES.md)); trusting a classifier alone. The first cries passed every blind test and failed the owner's ears ([V15_CRIES_NOTES](V15_CRIES_NOTES.md)). So let the owner hear examples before a sound goes into the bank.
Status: holds.

### D4. Bowshots: only Play starts a phrase
20 December, `8df24d4` (after 0.3.0). A held key only chose the chord. A synth that was waiting for Play was taken for one that had gone silent.
Status: Superseded by D5. [STAGE2_NOTES](STAGE2_NOTES.md) still describes it.

### D5. Bowshots: on, a held key plays the phrase
20 December, `bda6bbe` (0.3.9), from the owner's test notes. Off, keys play the synth. Play, Pause and Stop are on the Bowshots page only. Supersedes D4.
Status: holds.

### D6. US English for users; existing names keep their spelling
26 December. **Owner,** for all plugins. **Owner,** 31 December: names of presets and parameters that exist stay as they are ("in Colour", "Acoustic Colour 1"), since songs and favorites find them by name. `american` in `tools/make_presets.py` turns descriptions into US spelling. `Favourites.txt` keeps its name, and so may code comments.
Status: holds.

### D7. The machine stays reachable; load comes after sound
26 December. **Owner:** realism is not there yet, keep going; keep the character of the machine available by a control even when the choir is near natural; the performance round follows the sound shaping.
Status: holds.

### D8. Older presets change only with the owner's yes
25 December: forty weak ones were made anew under their old names (`ANEW`), after the owner had heard old and new side by side. 27 December: fifteen Acoustic Strings were changed on the owner's notes from playing them. Render test 25 holds both groups to what they became, and 888 others of 0.6.0 to what they were. Another row in `ANEW` needs that yes again.
Status: holds.

### D9. Performance Strings: one sound for one job
25 December. Two to four strokes instead of all ten, at most three extra colors, every other color as the first, so that a pattern whose notes happen to be colored keeps its stroke. "Intelligent Strings" stays the one sound for everything.
Status: holds.

### D10. Look: one printed navy panel
0.6.0, [V06_LOOK_NOTES](V06_LOOK_NOTES.md). Flat navy with white print, gold for what is on.
Status: Superseded by D11. It lives on as the look Dark.

### D11. Three looks: Scene, Dark, Light
28 December, 1.2.0. **Owner** picked the scene and approved all pages. The choice belongs to the computer (`Look.txt`), never to a parameter, preset or project. No team logo or artwork, no stock pictures, no picture generator. Supersedes D10. [V12_LOOK_NOTES](V12_LOOK_NOTES.md).
Status: holds.

### D12. The Browser follows TapparSAW's
28 December. **Owner:** "let's align the browser to TapparSAW". Same words and pictures in the products that have it. [BROWSER_NOTES](BROWSER_NOTES.md) lists what differs and why.
Status: holds.

### D13. The reader softens a part that comes in
1.0 while it was built (`kComesIn`, `kEnters`). A held note that joined others began up to 18 dB under them.
Status: Superseded by D14.

### D14. An entry is drawn, not decided
27 December, `0e97790`. How softly a part enters is the writer's to say, by velocity or volume; a sound that decides it takes that away from every song. Supersedes D13. Soft starts (`acSoftStarts`) is another matter and stays.
Status: holds.

### D15. Held notes are played ahead
28 December, `4ddce0c` (1.1.0). A third less work for what every player does between samples. 160 held presets became another take after key up, on purpose; the other 1,115 kept every sample. Rejected: resting a silent instance, since the effects cannot be skipped without changing later samples.
Status: holds.

### D16. Automation only in phrases that gain from it
1.1.0. **Owner:** sounds are to be great without it. Eight phrases have some.
Status: holds.

### D17. When the song stops, the phrase stops
28 December. **Owner,** for all synths. Nothing but a key or Play brings it back.
Status: holds.

### D18. Cutoff on singers is measured from its home
28 December, `9653973` (1.3.0). The singers had never heard Cutoff, and 302 presets were approved that way. So their filter rests where the preset has Cutoff (`cutoffHome`). Rejected: applying the stored Cutoff, which would have changed all of them. [V13_FILTER_NOTES](V13_FILTER_NOTES.md).
Status: holds.

### D19. Voices of hits: an engine of shouts beside the choir
29 December, `4c6e4fd` (`Shouts.h`). **Owner:** "sounds more like a crow"; it should be tones that can be played.
Status: Superseded by D20.

### D20. Cries: the approved singers at full force, nothing added
29 December, `00cba35`, `18d5b01`, `f17754b`. No noise beside the voice, no tone under it, no instrument with it. Only Grit tears a voice, Fierce never does. Eight are approved. Supersedes D19.
Status: holds. The owner has not yet said what they think of round 6: OPEN (Q1).

### D21. Keys struck within 60 ms are one blow
29 December, `6b18e07`. The first key has all its players, the others share: about 40 % less load, as loud within 1 dB. One key alone is sample for sample what was approved.
Status: holds. Nobody has judged several keys at once by ear yet.

### D22. The site is the home of the plugin
29 December. **Owner:** guide, release notes, INSTALL texts, About page, installers and reel send people to eetusalin.fi, not to GitHub; direct download links are fine.
**Owner,** 31 December: the README too; it links to GitHub only for building and source. The reel's MP4, and files too large for the site, stay on GitHub's releases and are linked directly.
Status: holds.

### D23. A release takes the finished packages
22 December, `e866f53`. `tools/release.sh` puts the packages of a finished build on the release: about a minute, and what was tested is what is released. Rejected: building twice.
Status: holds.

### D24. The owner provides the reels
22 December. **Owner.** Each release carries its reel.
Status: Superseded by D25. Releases still carry it.

### D25. Agents make the reel by script, the owner approves it
31 December. **Owner.** Nothing is released with a reel the owner has not approved. A new one only when a change makes it worthwhile, not with every build. Supersedes D24.
Status: holds.

### D26. `main` follows releases; work goes on in the release line
31 December. **Owner:** the documents describe the release line and the work after it, not the 0.3.0 that `main` still had, and a pull request of its own brings `main` up to the release. It must be merged with a merge commit: squash and rebase would give 259 released commits other hashes ([release](playbooks/release.md#bring-main-up-to-the-release)).
Status: holds.

### D27. Relatives share code by copies, fixes go by hand
Vaskikas began on 28 December as a copy of `8f5d480`, Pelimanni as a copy of Vaskikas. **Owner,** 31 December: fixes go on being carried over by hand, and each repository has a short Relatives section.
Status: holds.

### D28. The guide's source is a private document of the owner's
"Jousimies User's Guide". The PDF is exported from it. An agent who has to change the guide asks the owner for access; the address never goes into this public repository.
Status: holds.

### D29. The engine is free of JUCE, with a filter of its own
Stage 1. JUCE's ladder smooths its cutoff over a fixed 50 ms, which smears envelopes and per-note pressure. Without JUCE the same engine serves the FL wrapper, the headless tests and the bench.
Status: holds.

### D30. Floating point stays strict
Never written down before 31 December; the code depended on it all along. Rejected: `-ffast-math` and its like, for speed. With it the hashes of five presets of five changed (tried here), so that no later change could be proven silent; in Vaskikas and Pelimanni, whose safety net is the same, render test 6b failed. Load is brought down in the code instead (D15, D21, and [measure](playbooks/measure.md#measure-load)).
Status: holds.
