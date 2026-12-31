#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Exercise the published provider packages on the disposable CI runner.
set -euo pipefail
[[ ${RUNNER_ENVIRONMENT:-} == github-hosted ]]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
for format in JPEG PNG SVG; do
    deb="infiltrator-image-${format,,}_0.1.0_amd64.deb"
    curl --fail --silent --show-error -L --retry 3 --max-time 60 \
        "https://github.com/Infiltrator-Projects/Image-$format/releases/download/v0.1.0/$deb" -o "$deb"
done
curl -fsSL --proto '=https' --retry 3 --max-time 60 'https://github.com/Infiltrator-Projects/FileRequester/releases/download/v0.1.0/infiltrator-file-requester_0.1.0_amd64.deb' -o infiltrator-file-requester_0.1.0_amd64.deb
sha256sum --check <<'CHECKSUMS'
f238aa019101c6b1b7a057eaca5f9b8ba22aa14e0ba6cb9baaad1692ced14acc  infiltrator-file-requester_0.1.0_amd64.deb
b2bdba15b79b5dcfa3c26cfa01fdfa966074943b7072680c34a605d5758376b1  infiltrator-image-jpeg_0.1.0_amd64.deb
3c5c7091140543d18070e86199f1bede4fa358ce533050dde4036a1e6ce06ae4  infiltrator-image-png_0.1.0_amd64.deb
8c8a55b2227d184d261a954ab072466b14886454bc18cf78d6c74429d759abac  infiltrator-image-svg_0.1.0_amd64.deb
CHECKSUMS
sudo dpkg --install ./*.deb
