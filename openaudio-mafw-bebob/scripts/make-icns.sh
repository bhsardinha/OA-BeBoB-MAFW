#!/bin/bash
# App icon (.icns) from a 1024x1024 PNG already drawn on the macOS icon grid (the user's own icons, 2026-12-14: bebobfw / riddle / glue).
# Every iconset size by sips, then iconutil. Used by the panel, OpenAudio Glue and OpenAudio Riddle.
#   scripts/make-icns.sh <icon-1024.png> <out.icns>
set -euo pipefail
SRC="$1"; OUT="$2"
[ "$(sips -g pixelWidth "$SRC" | awk '/pixelWidth/{print $2}')" = 1024 ] || { echo "make-icns: $SRC is not 1024 px" >&2; exit 1; }
TMP="$(mktemp -d)"; SET="$TMP/icon.iconset"; mkdir "$SET"
for s in 16 32 128 256 512; do
  sips -z $s $s "$SRC" --out "$SET/icon_${s}x${s}.png" >/dev/null
  sips -z $((s*2)) $((s*2)) "$SRC" --out "$SET/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$SET" -o "$OUT"
rm -rf "$TMP"
