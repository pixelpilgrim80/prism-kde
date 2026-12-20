#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
build=$(realpath -m -- "$1")
packages=$(realpath -m -- "$2")
mkdir -p -- "$build" "$packages"
if [[ -f "$root/SOURCE-FILES.nul" ]]; then
    files=(cat "$root/SOURCE-FILES.nul")
else
    files=(git -C "$root" ls-files -z --cached --others --exclude-standard -- work licenses LICENSE THIRD-PARTY-NOTICES.md)
fi
"${files[@]}" | LC_ALL=C sort -zu |
    tar --directory="$root" --null --files-from=- --create --gzip --file="$build/prism-monet-source.tar.gz"
hash=$(sha256sum "$build/prism-monet-source.tar.gz")
sed "s/SOURCE_SHA256/${hash%% *}/" "$root/packaging/prism-monet/PKGBUILD" > "$build/PKGBUILD"
cp -f "$root/packaging/prism-monet/prism-monet-live.install" "$build/prism-monet-live.install"
cd -- "$build"
makepkg --printsrcinfo > .SRCINFO
PKGDEST="$packages" makepkg --cleanbuild --noconfirm
