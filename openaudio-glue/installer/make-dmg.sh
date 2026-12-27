#!/bin/bash
# The Glue disk image: Install OpenAudio Glue.pkg + Uninstall OpenAudio Glue.app on a styled background. Run on the dev Mac. The package and the uninstaller
# are built on the build PC (10.13 toolchain); the icons and the layout come from the kit in the main project (installer/oakit).
# Usage: installer/make-dmg.sh [--skip-pkg]       output: dist/OpenAudio-Glue-<version>.dmg
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD
HOST=${BUILDPC:-fw1814-build}
KIT=../openaudio-mafw-bebob/installer/oakit; ICON=panel/Resources/AppIcon.png
VERSION=$(cat VERSION)
STAGE=$ROOT/installer/build/dmg
[ "${1:-}" = "--skip-pkg" ] || installer/make-pkg.sh
$KIT/python $KIT/icon.py badge $ICON installer/build/icons

echo "== uninstaller app (built on the build PC)"
A="Uninstall OpenAudio Glue.app"
rsync -a installer/uninstaller installer/aggregate installer/build/icons/UninstallIcon.icns installer/glue-uninstall.sh ../openaudio-mafw-bebob/scripts/launchpad.sh "$HOST":Programming/OpenAudio/oa-glue/installer/
ssh "$HOST" 'cd ~/Programming/OpenAudio/oa-glue/installer && rm -rf uapp && mkdir -p "uapp/'"$A"'/Contents/MacOS" "uapp/'"$A"'/Contents/Resources" \
  && SDK=$(xcrun --sdk macosx --show-sdk-path) \
  && xcrun swiftc -sdk "$SDK" -target x86_64-apple-macosx10.13 -O -o "uapp/'"$A"'/Contents/MacOS/Uninstall OpenAudio Glue" uninstaller/Uninstaller.swift \
  && ~/Programming/OpenAudio/oa-build-mafw/scripts/bundle-swift-runtime.sh "uapp/'"$A"'" "Uninstall OpenAudio Glue" \
  && cp uninstaller/Info.plist "uapp/'"$A"'/Contents/Info.plist" \
  && /usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString '"$VERSION"'" "uapp/'"$A"'/Contents/Info.plist" \
  && cp UninstallIcon.icns "uapp/'"$A"'/Contents/Resources/UninstallIcon.icns" \
  && cp glue-uninstall.sh "uapp/'"$A"'/Contents/Resources/glue-uninstall.sh" && chmod 755 "uapp/'"$A"'/Contents/Resources/glue-uninstall.sh" \
  && xcrun clang -O2 -Wall -Werror -mmacosx-version-min=10.13 -framework CoreAudio -framework CoreFoundation -o "uapp/'"$A"'/Contents/Resources/glue-aggregate" aggregate/glue-aggregate.c \
  && install -m 755 launchpad.sh "uapp/'"$A"'/Contents/Resources/launchpad.sh" \
  && ~/Programming/OpenAudio/oa-build-mafw/scripts/check-self-contained.sh uapp \
  && tar -C uapp -czf uapp.tgz "'"$A"'"'
rm -rf "$STAGE"; mkdir -p "$STAGE"
scp -q "$HOST":Programming/OpenAudio/oa-glue/installer/uapp.tgz "$STAGE/"
tar -C "$STAGE" -xzf "$STAGE/uapp.tgz"

DMG=dist/OpenAudio-Glue-$VERSION.dmg
$KIT/python $KIT/dmg.py installer/dmg.json --version "$VERSION" --icon $ICON --pkg "dist/OpenAudio-Glue-$VERSION.pkg" --uninstaller "$STAGE/$A" --out "$DMG"
echo "built $DMG"; ls -l "$DMG"; shasum -a 256 "$DMG"
