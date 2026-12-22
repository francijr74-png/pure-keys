#!/bin/bash
set -euo pipefail
# CC0 upright piano by Gonzalo and Roberto / FreePats, pinned upstream commit.
base="$HOME/Music/Pure Keys"
target="$base/Pure Upright"
if [[ -e "$target" || -L "$target" ]]; then
    echo "Upright library already exists at $target. No changes made."
    exit 1
fi
mkdir -p "$base"
work=$(mktemp -d "$base/.upright.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
revision=570f6c60ed2eff67accad3b85d5b452e57a3ad28
archive="$work/upright.zip"
echo "Downloading the FreePats upright piano (about 32 MiB)."
curl -fL --retry 3 --proto '=https' --proto-redir '=https' "https://github.com/freepats/upright-piano-KW/archive/$revision.zip" -o "$archive"
/usr/bin/unzip -q "$archive" -d "$work"
source="$work/upright-piano-KW-$revision"
count=$(find "$source/samples" -type f -name '*.flac' | wc -l | tr -d '[:space:]')
[[ "$count" == 66 ]] || { echo "Upright sample archive incomplete."; exit 1; }
cp "$source/LICENSE" "$source/README.md" "$source/UprightPianoKW-20220221.sfz" "$source/samples/"
mv "$source/samples" "$target"
echo "Installed at $target. Quit and reopen Pure Keys; choose Red Upright."
