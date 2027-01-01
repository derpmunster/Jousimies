# Status

As of 2027-01-01.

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

- a green build of the last commit that is no more than documents, and the owner's yes (Q1).

The owner approved all 41 voices on 2027-01-01, as they are. That includes Room That Gasps, whose fourteen people stand in two places only (`(n * 7) % people` in `Source/DSP/Cries.h`): leave it.

## Waits for the owner

| | Question | Recommendation | Blocks |
| --- | --- | --- | --- |
| Q1 | May 1.4.0 be released? Every sound in it is approved | Yes, once its build is green | The release |
| Q2 | A renamed preset loses its star in Favorites, as Boundless Pizzicato Loop did in 1.0. Should old names be found? | Yes, later. Until then rename nothing | A small task |

## Known limits

- **Load at the blow of a hit:** the aim is 15 % of a core for one key, 35 % for four. Five of the 64 hits miss the first, Last Chord and Low Cluster Blow the second.
- **Never tried by a person:** the Mac version in a music program; MIDI controllers in the app; in the real FL Studio, the window's keyboard, and pan and Mod X and Y written to the piano roll.
- **Growing a full choice list** shifts old automation ([choice-lists](playbooks/choice-lists.md)).
- **Audio Unit:** each release up to 1.3.0 that added parameters changed their order in Logic and GarageBand; 1.4.0 puts its own behind them ([TRAPS](TRAPS.md), T3).
- **Not there:** the native FL Studio plugin on macOS; VST3 Note Expression, which JUCE's wrapper drops.

## Known faults, not fixed

- `PresetManager::valuesOf` does not know Cinematic Hits, so the Browser lists that category after Rhythmic, with those of packs.
- **A reopened song shows the first preset's name,** not the one saved: `presetName` is never read. The relatives too.
- No test compares the two mappings from parameters to the engine (`ParameterReader::read` and `Tests/PresetLoader.h`).
