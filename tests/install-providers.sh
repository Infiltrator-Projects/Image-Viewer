#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Exercise the published provider packages on the disposable CI runner.
set -euo pipefail
[[ ${RUNNER_ENVIRONMENT:-} == github-hosted ]]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
for format in JPEG PNG SVG; do
    deb="infiltrator-image-${format,,}_0.0.2_amd64.deb"
    curl --fail --silent --show-error -L --retry 3 --max-time 60 \
        "https://github.com/Infiltrator-Projects/Image-$format/releases/download/v0.0.2/$deb" -o "$deb"
done
sha256sum --check <<'CHECKSUMS'
779ea8f0349175497496ceaef8fe106f72f3db77471a6d7e96025c2d1996f2a7  infiltrator-image-jpeg_0.0.2_amd64.deb
274321a3e95c21e47363d0ce40073085d948226092673c6dad72abc437c96cf7  infiltrator-image-png_0.0.2_amd64.deb
ca1453516785cb6ad965ff163f970b04269482a70f800aaf102328984f5f253e  infiltrator-image-svg_0.0.2_amd64.deb
CHECKSUMS
sudo dpkg --install ./*.deb
