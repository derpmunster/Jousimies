#!/usr/bin/env bash
# Puts the packages of a build that is finished already on a GitHub release. A release then has its files about a
# minute after it was published, and nothing is built twice. Called by .github/workflows/build.yml for every tag.
#
#   tools/release.sh <tag> <commit>           (in GitHub Actions, or wherever gh is signed in)
#   tools/release.sh <tag> <commit> --try     fetches the packages and shows what would go on the release
#
# It says built=true once the release is complete, and built=false if no finished build has the packages of that commit:
# then they have to be built first, and the jobs that build them add them to the release.
set -euo pipefail
tag="$1"; commit="$2"; try="${3:-}"

answer() { echo "built=$1"; if [ -n "${GITHUB_OUTPUT:-}" ]; then echo "built=$1" >> "$GITHUB_OUTPUT"; fi; exit 0; }

version=$(sed -n 's/^project (Jousimies VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
windows="Jousimies-$version-Windows"; mac="Jousimies-$version-Mac"
packages=("$windows" "$windows-Installer" "$mac" "$mac-Installer")

# The newest finished build that has all four packages, of this commit or of one that differs from it only in what does not
# go into them: the reel, the notes and the tools. So a commit that brings no more than a reel needs no build of its own.
samePlugin() { [ "$1" = "$commit" ] || { git fetch -q --depth=1 origin "$1" < /dev/null && git diff --quiet "$1" "$commit" -- . ':!Reel' ':!tools' ':!*.md'; }; }
hasAll() { local p; for p in "${packages[@]}"; do grep -qx "$p" <<< "$1" || return 1; done; }
run=""
while read -r id sha; do
  names=$(gh api "repos/{owner}/{repo}/actions/runs/$id/artifacts" --jq '.artifacts[] | select(.expired | not) | .name')
  if hasAll "$names" && samePlugin "$sha"; then run="$id"; break; fi
done < <(gh run list --workflow build.yml --status success --limit 20 --json databaseId,headSha --jq '.[] | "\(.databaseId) \(.headSha)"')
if [ -z "$run" ]; then echo "No finished build has the packages of $commit."; answer false; fi
echo "The packages of build $run (commit $sha)"

work=$(mktemp -d)
# (They are kept for 90 days. The one for Windows is a folder that is packed here, the others are files: the Mac's is a zip
# already, which keeps the signatures.)
gh run download "$run" --name "$windows" --dir "$work/$windows" || answer false
for p in "${packages[@]:1}"; do gh run download "$run" --name "$p" --dir "$work" || answer false; done
(cd "$work" && zip -qr "$windows.zip" "$windows")
files=("$work/$windows-Installer.exe" "$work/$mac-Installer.pkg" "$work/$windows.zip" "$work/$mac.zip")
# The demo reel, its timings and its video (Reel/, the approved ones) go on every release, for the website.
if [ -f Reel/Jousimies-demo-reel.mp3 ]; then files+=(Reel/Jousimies-demo-reel.mp3 Reel/Jousimies-demo-reel-timings.txt); fi
if [ -f Reel/Jousimies-demo-reel.mp4 ]; then files+=(Reel/Jousimies-demo-reel.mp4); fi
ls -l "${files[@]}"
unzip -l "$work/$windows.zip" | tail -n +4 | awk '{ $1 = $2 = $3 = ""; print }'
if [ "$try" = "--try" ]; then echo "(only a try: nothing was uploaded)"; answer true; fi

if gh release view "$tag" > /dev/null 2>&1; then
  # The release was made by hand on GitHub's Releases page: it gets the notes if it has none.
  if [ -z "$(gh release view "$tag" --json body --jq .body | tr -d '[:space:]')" ]; then gh release edit "$tag" --notes-file docs/RELEASE_NOTES.md; fi
else
  if [[ "$tag" == *-* ]]; then gh release create "$tag" --verify-tag --title "Jousimies ${version} (test build)" --notes-file docs/RELEASE_NOTES.md --prerelease
  else                         gh release create "$tag" --verify-tag --title "Jousimies $version" --notes-file docs/RELEASE_NOTES.md --latest; fi
fi
gh release upload "$tag" "${files[@]}" --clobber
answer true
