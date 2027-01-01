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
fetch SVG 0.2.0 efcc45260c1c01bcc9c774ca2a39326a30da738b7b02a9320ea9ccb02d9cbb30
fetch BMP 0.2.0 14693b1dbc310979640e2dc951b4d39bdfe05171e8a4f9c4e55c34098431e948
fetch AVIF 0.2.0 4f5de958e9ccfe5554f40b46e8e0b4fe552afbc460481897db010553ca291e9f
fetch GIF 0.2.0 3283d1d3b641d1ff0b213aef8d4f4c19576e6ea6e55e6a7906ff46b1352b1f80
fetch TIFF 0.2.0 38434650c1ba73efbd84a4be8a7010d9945acdb785d16d758955331582917c90
sudo dpkg --install ./*.deb
