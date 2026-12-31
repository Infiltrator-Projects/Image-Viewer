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
fetch SVG 6d0e50fbea8f64967a1d1dfd161d777a2e206ede coast.svg
sha256sum --check <<'CHECKS'
813cd8ab008bb41cb947ca51df4e6df859a99a0c02c37a9911824a0caa57dbed  coast.jpg
3889a676f3bf00d9348e40887fdbf2700a8e5cffcd7be5f6358848433a4c7e0d  coast.png
c904164f0357986bfa742edb63daa5228457d8b93bf264d5de343e613fca9ddb  coast.svg
CHECKS
