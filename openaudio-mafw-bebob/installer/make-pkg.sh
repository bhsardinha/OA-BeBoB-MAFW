#!/bin/bash
# Dev-Mac driver for IN.5: sync the tree, ship the reference assets (MIDI plug-in, icons from _extracted/) to the build PC, build the .pkg there,
# fetch it to dist/. Usage: installer/make-pkg.sh      (VERSION=... labels a test build)
set -euo pipefail
HOST=${BUILDPC:-bernardosardinha@192.168.100.20}
cd "$(dirname "$0")/.."
REPO=$(cd .. && pwd)
scripts/sync-to-buildpc.sh
rsync -a --exclude .venv --exclude build installer "$HOST":Programming/OpenAudio/oa-build-mafw/
ssh "$HOST" 'mkdir -p ~/Programming/OpenAudio/oa-build-mafw/installer/assets'
# M-Audio's CoreMIDI plug-in is NOT part of the public repository: copy it from the official M-Audio FireWire 1.11.2 installer into installer/assets/
# (the device icons ship in installer/assets/DeviceIcons). The private tree keeps them under _extracted/.
PLUGIN=installer/assets/MAudioFireWireMIDI.plugin; [ -d "$PLUGIN" ] || PLUGIN="$REPO/_extracted/midi/MAudioFireWireMIDI.plugin"
ICONS=installer/assets/DeviceIcons;               [ -d "$ICONS" ]  || ICONS="$REPO/_extracted/icons"
[ -d "$PLUGIN" ] || { echo "missing MAudioFireWireMIDI.plugin: take it from the official M-Audio FireWire 1.11.2 installer and put it in openaudio-mafw-bebob/installer/assets/"; exit 1; }
[ -d "$ICONS" ]  || { echo "missing device icons (installer/assets/DeviceIcons)"; exit 1; }
rsync -a --delete "$PLUGIN" "$HOST":Programming/OpenAudio/oa-build-mafw/installer/assets/
rsync -a --delete "$ICONS"/ "$HOST":Programming/OpenAudio/oa-build-mafw/installer/assets/DeviceIcons/
ssh "$HOST" "cd ~/Programming/OpenAudio/oa-build-mafw && ${VERSION:+VERSION=$VERSION} installer/build-pkg.sh"      # VERSION=... labels a test build
mkdir -p dist
V=${VERSION:-$(cat VERSION)}
scp "$HOST":"Programming/OpenAudio/oa-build-mafw/installer/build/OA-BeBoB-MAFW-$V.pkg" dist/
ls -l "dist/OA-BeBoB-MAFW-$V.pkg"
