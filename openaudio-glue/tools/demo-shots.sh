#!/bin/bash
# Builds the app on the build PC and brings back demo pictures of its screens: tools/demo-shots.sh OUTDIR
# (wakes that Mac's display: with it asleep the window's picture never arrives)
set -e
cd "$(dirname "$0")/.."; OUT=$1; H=${BUILDPC:-fw1814-build}
rsync -a --delete --exclude build --exclude dist --exclude art --exclude .DS_Store --exclude 'tools/*/glue-*' ./ $H:Programming/OpenAudio/oa-glue/
ssh $H 'cd ~/Programming/OpenAudio/oa-glue; M=MAFW=$HOME/Programming/OpenAudio/oa-build-mafw
(make -C panel $M test 2>&1 | tail -1) &
make -C panel $M app >/tmp/glue-app.log 2>&1 || { grep -A4 "error" /tmp/glue-app.log; exit 1; }
caffeinate -u -t 40 & sleep 1.5
shot() { D=/tmp/glue-shots/$1; shift; rm -rf $D; mkdir -p $D; "panel/build/OpenAudio Glue.app/Contents/MacOS/OpenAudio Glue" --demo --snapshot $D --mix --template band16 "$@" >$D/log 2>&1 & P=$!; for i in $(seq 30); do kill -0 $P 2>/dev/null || return 0; sleep 0.5; done; kill $P; echo hung; }
shot hd --fullhd & A=$!; shot std -window.fullHD NO & B=$!; wait $A $B %1'
mkdir -p "$OUT"; rsync -a "$H:/tmp/glue-shots/" "$OUT/"
