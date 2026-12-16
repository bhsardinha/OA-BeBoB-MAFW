#!/bin/bash
# Builds the volunteer kit on the dev Mac (Command Line Tools, macOS 11+ Intel target): ozonic-volunteer.sh, README.md and bin/ with the bench
# tools the script runs (sources in ../../tools). Output: dist/ozonic-volunteer-kit.zip. The package and Riddle's dmg are downloaded separately.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"; TOOLS="$HERE/../../tools"; ROOT="$HERE/../.."
KIT="$ROOT/build/ozonic-volunteer-kit"; rm -rf "$KIT"; mkdir -p "$KIT/bin"
CC="xcrun clang -arch x86_64 -mmacosx-version-min=11.0 -O2 -Wno-deprecated-declarations"
for t in halinfo ratecycle aduplex looplat; do $CC -o "$KIT/bin/$t" "$TOOLS/$t.c" -framework CoreAudio -framework CoreFoundation; done
$CC -o "$KIT/bin/midiprobe" "$TOOLS/midiprobe.c" -framework CoreMIDI -framework CoreFoundation -framework CoreAudio
$CC -o "$KIT/bin/maprop" "$TOOLS/maprop.c" -framework IOKit -framework CoreFoundation
cp "$HERE/ozonic-volunteer.sh" "$HERE/README.md" "$KIT/"
mkdir -p "$ROOT/dist"; rm -f "$ROOT/dist/ozonic-volunteer-kit.zip"
(cd "$ROOT/build" && ditto -c -k --keepParent ozonic-volunteer-kit "$ROOT/dist/ozonic-volunteer-kit.zip")
echo "kit: $ROOT/dist/ozonic-volunteer-kit.zip"; ls -la "$KIT/bin"
