#!/bin/bash
set -euo pipefail
# Salamander Grand Piano by Alexander Holm, FLAC edition by Roberto for FreePats.
# https://creativecommons.org/licenses/by/3.0/
base="$HOME/Music/Pure Keys"
target="$base/Samples"
if [[ -e "$target" || -L "$target" ]]; then
    echo "Samples already exists at $target. No changes made. Move it aside to install this library."
    exit 1
fi
mkdir -p "$base"
work=$(mktemp -d "$base/.install.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
package=SalamanderGrandPiano-SFZ+FLAC-V3+20200602
archive="$work/bank.tar.gz"
if [[ $# -gt 0 ]]; then
    cp "$1" "$archive"
else
    echo "Downloading Salamander Grand Piano from FreePats (708 MiB)."
    curl -fL --retry 3 --proto '=https' --proto-redir '=https' \
        "https://freepats.zenvoid.org/Piano/SalamanderGrandPiano/$package.tar.gz" -o "$archive"
fi
echo "b7760e168494cf095344e217b0af013fc449ad033abbbdf1c65211cf11dc038b  $archive" | shasum -a 256 -c -
tar -xzf "$archive" -C "$work"
cd "$work/$package"
cp readme.txt *.sfz samples/
mv samples "$target"
echo "Installed at $target. Reopen Pure Keys to load the piano."
