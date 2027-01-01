# Release, and what goes with it

Read this to prepare a version, to bring `main` up to it, or to update the guide or the reel. **Nothing is released without the owner's yes,** given for that version. Pushing a tag that starts with `v` publishes at once: there is no draft.

## Steps

No work where it is so already: the version number (1.4.0 stands everywhere, in the guide too), the guide if nothing in it changed since its export, the approved reel, which goes on by itself.

1. **Settle what is in it:** `git log $(git describe --tags --abbrev=0)..HEAD` on the working branch, and "Being prepared" in [STATUS](../STATUS.md).
2. **The version number,** in all of these. `tools/check_docs.py` checks that they agree, but for the guide; no test does:
   - `CMakeLists.txt` (names the packages) and `kVersionString` in `Source/Plugin/PluginProcessor.h` (About page, saved state);
   - `README.md` (three places), `docs/INSTALL.txt`, `docs/INSTALL-MAC.txt`, `docs/RELEASE_NOTES.md`, the title of `docs/PRESETS.md`, the guide.

   `git grep -n -F "1.3.0" -- CMakeLists.txt Source README.md docs`, with the old number, finds what is left. Lines about the past stay.
3. **Texts users get:** release notes (a new section on top of the older ones), WHAT IS NEW in `docs/INSTALL.txt`, counts of presets and phrases, the guide. All send people to eetusalin.fi/projects/jousimies, never to GitHub; the link on the About page is `kWebsite` beside `kVersionString`.
4. **Push without `[skip ci]`** and wait until Windows and Mac are green: 15 to 40 minutes. No free Apple Silicon machine: start the workflow by hand with `mac` = `macos-26-intel`; the packages are for both kinds either way.
5. **Ask the owner,** with the build's packages and what changed in the sound. Every build they get has Windows, Mac and the app, and an installer for both systems.
6. **After the yes:** the owner publishes a release with the tag `v<version>` on GitHub's page, or you push that tag if they said so. **On the page, Target has to be set by hand** to the working branch, or to the approved commit under Recent Commits: GitHub offers `main`, which still holds the version before. Published from there, the tag stands on the old code and the release gets the old version's packages. Give the owner branch and commit by name.
   - Before: `git fetch && git log -1 origin/claude/project-thread-18kv97` is the commit whose build was approved, or one after it that changes only what `tools/release.sh` ignores.
   - After: `git fetch --tags && git rev-parse "v<version>^{commit}"` prints that commit. If not, tell the owner at once: release and tag have to be deleted and made again, which needs their yes.

   A tag with a hyphen (`v1.5.0-test`) becomes a pre-release. The packages are named by `CMakeLists.txt`, not by the tag: they must agree, and nothing checks it. A tag pushed again **replaces the files** of its release. The tagged commit must not have `[skip ci]` in its message, or no workflow starts (inferred from GitHub's rule).
7. **Check:** `gh api repos/derpmunster/Jousimies/releases/latest --jq '.assets[].name'` lists seven files: two installers, two zips, the reel as MP3 and MP4, its timings.
8. **`main`:** the next section.
9. The website is outside this repository: tell the owner what its page needs (names, sizes, pictures, reel).
10. [STATUS](../STATUS.md).

`tools/release.sh` looks through the last 20 successful builds for one with all four packages, of the tagged commit or of one that differs only in `Reel/`, `tools/` and `*.md`, and puts those on the release: about a minute. If there is none, everything is built again. A changed `.txt` or PDF counts as a change, since both are in the packages. GitHub keeps packages for 90 days. `tools/release.sh <tag> <commit> --try` shows what would go on it and uploads nothing.

## Bring `main` up to the release

`main` follows releases (owner, 2026-12-31). After each one, and only for a version that is published:

1. The pull request needs a branch that stands exactly at the tag. For v1.3.0 `claude/project-thread-ko9leq` does. For a later one push a new one: `git push origin v<version>^{commit}:refs/heads/release/<version>`.
2. `gh api repos/derpmunster/Jousimies/pulls -f base=main -f head=<that branch> -f title="..." -f body="..."`, with the release in the title. (`gh pr` and `gh release` are refused in some agent sessions, `gh api` is not.)
3. **The owner merges it, as a merge commit. Never squash or rebase:** the released commits would get other hashes, `main` would no longer contain the tag, and every later pull request would conflict with it or repeat it.
4. **Check:** `git fetch && git diff v<version> origin/main` prints nothing, and the test in [STATUS](../STATUS.md#branches-and-releases) says that `main` has it.

The merge starts a build on `main`. It releases nothing. Work goes on in the working branch, and pull requests for the next version go there: against `main` they would carry everything that is not released yet.

## The user's guide

`docs/Jousimies Users Guide.pdf` ships in every package. Its source is a private document that the owner has, "Jousimies User's Guide": ask for access when the guide has to change, and never write its address here ([D28](../DECISIONS.md)). It is exported as A4. Do not edit or rebuild the PDF by other means; it would lose its source. Without access, write what the guide needs into your report. A control that changes its name or place changes in the guide too, with its picture ([window](window.md#check) takes them).

## The reel

Agents make the reel with the scripts here, and the owner approves it before it is used anywhere ([D25](../DECISIONS.md)). `Reel/` holds the approved one, nothing else goes there, and every release gets it. A new one only when a change makes it worthwhile: ask first.

```sh
g++ -std=c++20 -O2 tools/render_reel.cpp -o /tmp/render_reel -lpthread
python3 tools/make_reel.py /tmp/render_reel OUTFOLDER          # sound, timings and the script of the reel; needs ffmpeg
```

The music is written in `tools/make_reel.py`, with approved presets only. The video: the header of `tools/make_reel_video.py`, but give it the new MP3 from OUTFOLDER; its example passes the old one in `Reel/`. `SHOTS` there says what the camera shows, in places of the 1840 x 880 design: look at it again when a control has moved. The site is the only address in a reel. The MP4 stays on GitHub's releases, linked directly, since it is too large for the site.

## Installers

`installer/Jousimies.iss` (Windows, Inno Setup) puts the plugin into every FL Studio it finds, with the VST3 and the app. It never closes FL Studio and leaves the user's own presets alone. `installer/mac/build.sh` packs VST3, Audio Unit, app and guide into one .pkg, without scripts in it and not signed. Neither can be tried here: `installer/test.ps1` and `installer/mac/test.sh` run on GitHub's machines with every push. Add new files to them.

## A complete answer or change also covers

- The owner's yes for this version, and for every new sound and the reel in it.
- "Songs and presets sound as they did": true? Say what does not. Cutoff that stands below its home in sounds with bows beside the machine or singers is louder in 1.4.0.
- Every promise in the notes, INSTALL texts and guide tried in the build, for Windows and Mac.
- A package tried by hand where a test cannot: FL Studio, the installers, a song of the version before.
- `main`, STATUS, website text, version hints ([parameters](parameters.md#add-a-parameter)).
- Fixes in it that relatives need too.
