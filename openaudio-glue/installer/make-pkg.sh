#!/bin/bash
# On the dev Mac: sync the main tree (for GlueTap.h, the style sources and the scripts) and openaudio-glue to the build PC, build the
# Glue package there, fetch it to openaudio-glue/dist/. Usage: installer/make-pkg.sh      (VERSION=... overrides openaudio-glue/VERSION)
set -euo pipefail
cd "$(dirname "$0")/.."
HOST=${BUILDPC:-fw1814-build}
(cd ../openaudio-mafw-bebob && BUILDPC=$HOST scripts/sync-to-buildpc.sh >/dev/null)
rsync -a --delete --exclude build --exclude dist --exclude art --exclude .DS_Store --exclude 'tools/*/glue-*' ./ "$HOST":Programming/OpenAudio/oa-glue/      # keeps the tool binaries built there
ssh "$HOST" "cd ~/Programming/OpenAudio/oa-glue && ${VERSION:+VERSION=$VERSION} installer/build-pkg.sh"
mkdir -p dist
V=${VERSION:-$(cat VERSION)}
scp -q "$HOST:Programming/OpenAudio/oa-glue/installer/build/OpenAudio-Glue-$V.pkg" dist/
ls -la "dist/OpenAudio-Glue-$V.pkg"
