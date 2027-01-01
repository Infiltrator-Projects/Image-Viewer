#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# CI only. Borrow the original decoder test files in the disposable build directory.
set -euo pipefail
mkdir -p build/fixtures
cd build/fixtures
fetch() {
    if [[ ! -f $3 ]]; then
        curl --fail --silent --show-error -L --retry 3 --max-time 60 \
            "https://raw.githubusercontent.com/Infiltrator-Projects/Image-$1/$2/tests/$3" -o "$3"
    fi
}
fetch JPEG 34774ca8f2e2934af8ba39c888369579fcc424ef coast.jpg
fetch PNG 03d8ac5bbd48051af3e5d3a2c3dfe347add1b517 coast.png
fetch SVG b1053f21579a82a29c2a70a1a5fb28c0233d65ab coast.svg
fetch BMP 517ca85b0d5f1e8089252007075c074121295027 coast.bmp
fetch AVIF 1bcdca03d4cd622032ad289366e4af5a45cb7f7a coast.avif
fetch GIF 9fe833a0a762ac44ac50961698fa44e41b6aad85 coast.gif
fetch TIFF df7be8806afdf66325a9c8701b41c62cc81184e9 coast.tiff
sha256sum --check <<'CHECKS'
813cd8ab008bb41cb947ca51df4e6df859a99a0c02c37a9911824a0caa57dbed  coast.jpg
3889a676f3bf00d9348e40887fdbf2700a8e5cffcd7be5f6358848433a4c7e0d  coast.png
c904164f0357986bfa742edb63daa5228457d8b93bf264d5de343e613fca9ddb  coast.svg
9cf0b65fdd93424fb11f9a233b41529593be6d7738909e3ee66160e6510f1e57  coast.bmp
19a12bc267ff32342fbe3eeadbb3dc96c862e7ba923044f4397181553ac27517  coast.avif
849c9fab0dc166aba68a1f7e7c0ef7882060bf6bbd5641aa3a8a16a52f824de4  coast.gif
9e8a1c3fc453e0d2725a1c02317ef85a2631193b45d7177d6ac0df86192c9ccd  coast.tiff
CHECKS
