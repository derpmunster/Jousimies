# Status

As of 2026-12-31.

## Branches and releases

- **Latest release:** 1.3.0 (29 December 2026). Newer? `gh api repos/derpmunster/Jousimies/releases/latest --jq .tag_name`.
- **Work goes on in `claude/project-thread-18kv97`** (owner, 2026-12-31). Clones open on `main`: switch.
- **`main` follows releases,** by a pull request after each. Does it have the latest one?

  ```sh
  git fetch --tags && T=$(git describe --tags --abbrev=0 origin/claude/project-thread-18kv97)
  git merge-base --is-ancestor $T origin/main && echo "main has $T" || echo "main is behind $T"
  ```

  [How to bring it up](playbooks/release.md#bring-main-up-to-the-release).
- **Open pull requests:** `gh api repos/derpmunster/Jousimies/pulls --jq '.[]|"\(.number) \(.title) -> \(.base.ref)"'`. Changes for the next version go against the working branch, not `main`.
- The other `claude/*` branches are superseded. Three have old commits of their own: `project-thread-9ufkyp` (test version number), `project-thread-kwb7sb` (earlier reel), `release-files-check` (script trials). Deleting: the owner decides.

## Being prepared: 1.4.0

Cinematic Hits, the tab Hits, bows that stay when Cutoff closes, audible notes from To piano roll ([RELEASE_NOTES](RELEASE_NOTES.md)). Tests passed on Windows and Mac at `77efc60`; newer: `gh run list --branch claude/project-thread-18kv97 --status success --limit 1`. Before it goes out:

- the owner's yes (Q1);
- `docs/INSTALL.txt`, WHAT IS NEW IN 1.4.0, leaves out the 41 hits with voices. Mending it needs a new build;
- the notes promise that songs of 1.3.0 sound as they did. False where bows play beside machine or singers with Cutoff below home: up to 5 dB louder;
- a decision on version hints (Q3);
- `Source/DSP/Cries.h`: crowd places `(n * 7) % people` give 14 people (Room That Gasps) only two places. Read in the code, not heard. Owner decides.

## Waits for the owner

| | Question | Recommendation | Blocks |
| --- | --- | --- | --- |
| Q1 | Are the crying voices of round 6 (`384ccb2`) approved, and may 1.4.0 be released? Seven sent back were reworked: Metal Scream (also Woman), Black Shriek, Battle Line, Showstopper Ensemble, Leading Lady Belt, Lady with an Edge | Listen to them, then release | The release |
| Q2 | A renamed preset loses its star in Favorites, as Boundless Pizzicato Loop did in 1.0. Should old names be found? | Yes, later. Until then rename nothing | A small task |
| Q3 | Give the 14 parameters new in 1.4.0 a higher version hint before it is out? Afterward that would move them again | Yes: FL Studio and VST3 do not use it, and Logic keeps the order of 1.3.0 | 1.4.0 |

## Known limits

- **Load at the blow of a hit:** the aim is 15 % of a core for one key, 35 % for four. Five of the 64 hits miss the first, Last Chord and Low Cluster Blow the second.
- **Never tried by a person:** the Mac version in a music program; MIDI controllers in the app; in the real FL Studio, the window's keyboard, and pan and Mod X and Y written to the piano roll.
- **Growing a full choice list** shifts old automation ([choice-lists](playbooks/choice-lists.md)).
- **Audio Unit:** each release that added parameters changed their order in Logic and GarageBand ([TRAPS](TRAPS.md), T3).
- **Not there:** the native FL Studio plugin on macOS; VST3 Note Expression, which JUCE's wrapper drops.

## Known faults, not fixed

- `PresetManager::valuesOf` does not know Cinematic Hits, so the Browser lists that category after Rhythmic, with those of packs.
- **A reopened song shows the first preset's name,** not the one saved: `presetName` is never read. The relatives too.
- No test compares the two mappings from parameters to the engine (`ParameterReader::read` and `Tests/PresetLoader.h`).
