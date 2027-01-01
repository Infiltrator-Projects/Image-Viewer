#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Exercise the published provider packages on the disposable CI runner.
set -euo pipefail
[[ ${RUNNER_ENVIRONMENT:-} == github-hosted ]]
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
fetch() {
    local format=$1 version=$2 sha=$3
    local deb="infiltrator-image-${format,,}_${version}_amd64.deb"
    curl --fail --silent --show-error -L --proto '=https' --retry 3 --max-time 60 \
        "https://github.com/Infiltrator-Projects/Image-$format/releases/download/v$version/$deb" -o "$deb"
    echo "$sha  $deb" | sha256sum --check -
}
fetch JPEG 0.2.0 7d132a6a5c9aa3d9ca7f12bb2fc4c41cca7e8a95687899e71af0d530996e7773
fetch PNG 0.2.0 d2e022d163fbac358a7f3a442a6458ce7e10489309e6e90639bbbe5df396fd31
fetch SVG 0.1.0 8c8a55b2227d184d261a954ab072466b14886454bc18cf78d6c74429d759abac
fetch BMP 0.2.0 14693b1dbc310979640e2dc951b4d39bdfe05171e8a4f9c4e55c34098431e948
fetch AVIF 0.1.0 e9939f68840b7f55cc44027a63a57003607b4869c8307ba281abcd00479ea74f
sudo dpkg --install ./*.deb
