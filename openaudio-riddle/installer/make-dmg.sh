#!/bin/bash
# OpenAudio Riddle disk image: the app and an Applications shortcut, drag to install (no package; user, 2026-12-14). Run on the dev Mac.
# The app is built on the build PC (Xcode 9.4.1, 10.13 target, Swift runtime bundled), with M-Audio's Ozonic definition from the private
# _vendor/ copy inside the bundle (DEC-15). One build runs on macOS 10.13 to 15 (Intel).
# Usage: installer/make-dmg.sh        output: dist/OpenAudio-Riddle-<version>.dmg
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
HOST=${BUILDPC:-fw1814-build}
VENV=../openaudio-mafw-bebob/installer/.venv/bin
VERSION=$(cat VERSION)
DEFS=../_vendor/Enigma-1.2.2/Enigma.app/Contents/Resources/Definitions
[ -d "$DEFS/Ozonic.eld" ] || { echo "no Ozonic definition at $DEFS (private material)"; exit 1; }
LIBS=../_vendor/Enigma-1.2.2/Enigma.app/Contents/Resources/Library          # Enigma's parameter libraries (inside the app only, DEC-15)
[ -d "$LIBS" ] || { echo "no Enigma libraries at $LIBS (private material)"; exit 1; }

echo "== app (build PC)"
(cd .. && BUILDPC=$HOST openaudio-mafw-bebob/scripts/sync-to-buildpc.sh >/dev/null)
ssh "$HOST" 'mkdir -p ~/Programming/OpenAudio/oa-build-riddle/riddle ~/Programming/OpenAudio/oa-build-riddle/Definitions ~/Programming/OpenAudio/oa-build-riddle/Library'
rsync -a --delete --exclude build ./ "$HOST":Programming/OpenAudio/oa-build-riddle/riddle/
rsync -a --delete "$DEFS/Ozonic.eld" "$DEFS/Globals.xml" "$DEFS/Mac.xml" "$HOST":Programming/OpenAudio/oa-build-riddle/Definitions/
rsync -a --delete "$LIBS/" "$HOST":Programming/OpenAudio/oa-build-riddle/Library/
ssh "$HOST" 'cd ~/Programming/OpenAudio/oa-build-riddle/riddle/app && rm -rf build && make app MAFW=$HOME/Programming/OpenAudio/oa-build-mafw ENIGMA=$HOME/Programming/OpenAudio/oa-build-riddle/Definitions ENIGMALIB=$HOME/Programming/OpenAudio/oa-build-riddle/Library >/dev/null \
  && /usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString '"$VERSION"'" "build/OpenAudio Riddle.app/Contents/Info.plist" \
  && ~/Programming/OpenAudio/oa-build-mafw/scripts/check-self-contained.sh build \
  && tar -C build -czf build/app.tgz "OpenAudio Riddle.app"'
STAGE=$ROOT/installer/build; rm -rf "$STAGE"; mkdir -p "$STAGE" dist
scp -q "$HOST":Programming/OpenAudio/oa-build-riddle/riddle/app/build/app.tgz "$STAGE/"
tar -C "$STAGE" -xzf "$STAGE/app.tgz"

DMG=dist/OpenAudio-Riddle-$VERSION.dmg
rm -f "$DMG"
"$VENV/dmgbuild" -s installer/dmg-settings.py -D app="$STAGE/OpenAudio Riddle.app" "OpenAudio Riddle $VERSION" "$DMG"
echo "built $DMG"; ls -l "$DMG"; shasum -a 256 "$DMG"
