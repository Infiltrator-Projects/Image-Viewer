#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
umask 022
version=$(<VERSION)
revision=$(git rev-parse HEAD)
profile=${1:-portable}
out=${2:-dist}
arch=$(dpkg --print-architecture)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && $arch == amd64 ]]
case "$profile" in
  portable) flags="-O2" ;;
  native) flags="-O2 -march=native"; version+=+native1 ;;
  aggressive) flags="-O3 -march=native -flto"; version+=+native1 ;;
  *) exit 2 ;;
esac
git diff --quiet HEAD --
export SOURCE_DATE_EPOCH=$(git show -s --format=%ct HEAD)
make -B CXXFLAGS="$flags" build/image-viewer
mkdir -p "$out"
root=$(mktemp -d)
chmod 755 "$root"
trap 'rm -rf -- "$root"' EXIT
install -Dm755 build/image-viewer "$root/Programs/image-viewer"
install -Dm644 packaging/image-viewer.desktop "$root/usr/share/applications/image-viewer.desktop"
install -d -m755 "$root/DEBIAN"
cat > "$root/DEBIAN/control" <<CONTROL
Package: image-viewer
Version: $version
Architecture: $arch
Section: graphics
Priority: optional
Maintainer: Infiltrator Projects <noreply@infiltrator-projects.invalid>
Homepage: https://github.com/Infiltrator-Projects/Image-Viewer
Depends: infiltrator-file-requester (>= 0.1.0), libgtk-3-0t64 | libgtk-3-0, libstdc++6, libc6
Suggests: infiltrator-image-jpeg, infiltrator-image-png, infiltrator-image-svg
X-Infiltrator-Source-Revision: $revision
X-Infiltrator-Native-Profile: $profile
Description: InfiltratorOS image provider test viewer
 Opens local files and test records through installed Image v1 modules.
CONTROL
dpkg-deb --root-owner-group -Zxz --build "$root" "$out/image-viewer_${version}_${arch}.deb"
