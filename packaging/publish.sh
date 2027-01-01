#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(<VERSION)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && $GITHUB_REPOSITORY == Infiltrator-Projects/Image-Viewer ]]
[[ $(git rev-parse HEAD) == "$GITHUB_SHA" ]]
tag="v$version"
run="image-viewer-$version-native-installer.run"
deb="image-viewer_${version}_amd64.deb"
[[ -s dist/$run && -s dist/$deb && ! -L dist/$run && ! -L dist/$deb ]]
[[ $(dpkg-deb -f "dist/$deb" X-Infiltrator-Source-Revision) == "$GITHUB_SHA" ]]
grep -Fq "revision='$GITHUB_SHA'" "dist/$run"
[[ $(gh api "repos/$GITHUB_REPOSITORY/git/ref/heads/main" --jq .object.sha) == "$GITHUB_SHA" ]] || exit 0
if gh api "repos/$GITHUB_REPOSITORY/git/ref/tags/$tag" >/dev/null 2>&1; then
    [[ $(gh api "repos/$GITHUB_REPOSITORY/git/ref/tags/$tag" --jq .object.sha) == "$GITHUB_SHA" ]]
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
verify() {
    gh release download "$tag" --dir "$work/$1"
    diff -qr dist "$work/$1"
}
if gh release view "$tag" --json isDraft > /dev/null 2>&1; then
    if [[ $(gh release view "$tag" --json isDraft --jq .isDraft) == false ]]; then
        verify published
        exit 0
    fi
    [[ $(gh release view "$tag" --json targetCommitish --jq .targetCommitish) == "$GITHUB_SHA" ]]
    gh release upload "$tag" "dist/$run" "dist/$deb" --clobber
else
    gh release create "$tag" "dist/$run" "dist/$deb" --target "$GITHUB_SHA" --draft \
        --title "Image Viewer $version" \
        --notes 'Browse folders and selections, use the thumbnail gallery, view properties, run a slideshow, print, rotate, flip and save through installed Image v1 providers. JPEG, PNG and BMP 0.2.0 add saving. The standalone installer supplies FileRequester when needed. Choose desktop defaults in Edit → Preferences.'
fi
verify draft
gh release edit "$tag" --draft=false --latest
verify published
[[ $(gh api "repos/$GITHUB_REPOSITORY/git/ref/tags/$tag" --jq .object.sha) == "$GITHUB_SHA" ]]
echo 'Verified native installer and portable DEB against the tested pair.'
