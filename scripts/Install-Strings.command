#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
DEST="$HOME/Music/Pure Keys/Pure Strings"
SRC="$HERE/Pure Strings"
if [ ! -d "$SRC" ]; then
  echo "Extract the entire Pure Strings library ZIP before running this installer."
  exit 1
fi
COUNT="$(find "$SRC" -maxdepth 1 -type f -name 'S*.flac' | wc -l | tr -d ' ')"
if [ "$COUNT" != 100 ] || [ ! -f "$SRC/LICENSE.txt" ] || [ ! -f "$SRC/Credits.txt" ]; then
  echo "Incomplete library; installation cancelled."
  exit 1
fi
mkdir -p "$(dirname "$DEST")"
if [ -e "$DEST" ]; then
  echo "Existing strings library preserved at $DEST"
  exit 1
fi
TMP="$(mktemp -d "$(dirname "$DEST")/.strings.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
cp -R "$SRC/." "$TMP/"
mv "$TMP" "$DEST"
echo "Installed at $DEST. Quit and reopen Logic Pro or Pure Keys."
