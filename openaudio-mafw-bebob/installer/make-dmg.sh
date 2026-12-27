#!/bin/bash
# IN.5 - the distributable disk image: Install OA BeBoB MAFW.pkg + Uninstall OA BeBoB MAFW.app on a styled background.
# Run on the dev Mac. Steps: (1) installer/make-pkg.sh builds the .pkg on the build PC (10.13 toolchain); (2) the uninstaller app is built on the build PC
# too and fetched; (3) installer/oakit, the kit every OpenAudio project shares, makes the icons and lays the image out from installer/dmg.json.
# Usage: installer/make-dmg.sh [--skip-pkg]       output: dist/OA-BeBoB-MAFW-<version>.dmg
set -euo pipefail
HOST=${BUILDPC:-bernardosardinha@192.168.100.20}
cd "$(dirname "$0")/.."
ROOT=$PWD
VERSION=$(cat VERSION)                            # the package version (user, 2026-10-21); components keep their own numbers
STAGE=$ROOT/installer/build/dmg

[ "${1:-}" = "--skip-pkg" ] || installer/make-pkg.sh
KIT=installer/oakit; ICON=control-panel/Resources/AppIcon.png
$KIT/python $KIT/icon.py badge $ICON installer/build/icons

echo "== uninstaller app (built on the build PC)"
rsync -a installer/uninstaller installer/build/icons/UninstallIcon.icns scripts/uninstall.sh scripts/launchpad.sh "$HOST":Programming/OpenAudio/oa-build-mafw/installer/
rsync -a scripts/bundle-swift-runtime.sh "$HOST":Programming/OpenAudio/oa-build-mafw/scripts/
ssh "$HOST" 'cd ~/Programming/OpenAudio/oa-build-mafw/installer && rm -rf uapp && mkdir -p "uapp/Uninstall OA BeBoB MAFW.app/Contents/MacOS" "uapp/Uninstall OA BeBoB MAFW.app/Contents/Resources" \
  && SDK=$(xcrun --sdk macosx --show-sdk-path) \
  && xcrun swiftc -sdk "$SDK" -target x86_64-apple-macosx10.13 -O -o "uapp/Uninstall OA BeBoB MAFW.app/Contents/MacOS/Uninstall OA BeBoB MAFW" uninstaller/Uninstaller.swift \
  && ../scripts/bundle-swift-runtime.sh "uapp/Uninstall OA BeBoB MAFW.app" "Uninstall OA BeBoB MAFW" \
  && cp uninstaller/Info.plist "uapp/Uninstall OA BeBoB MAFW.app/Contents/Info.plist" \
  && /usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString '"$VERSION"'" "uapp/Uninstall OA BeBoB MAFW.app/Contents/Info.plist" \
  && cp UninstallIcon.icns "uapp/Uninstall OA BeBoB MAFW.app/Contents/Resources/UninstallIcon.icns" \
  && cp uninstall.sh "uapp/Uninstall OA BeBoB MAFW.app/Contents/Resources/uninstall.sh" && chmod 755 "uapp/Uninstall OA BeBoB MAFW.app/Contents/Resources/uninstall.sh" \
  && install -m 755 launchpad.sh "uapp/Uninstall OA BeBoB MAFW.app/Contents/Resources/launchpad.sh" \
  && tar -C uapp -czf uapp.tgz "Uninstall OA BeBoB MAFW.app"'
rm -rf "$STAGE"; mkdir -p "$STAGE"
scp -q "$HOST":Programming/OpenAudio/oa-build-mafw/installer/uapp.tgz "$STAGE/"
tar -C "$STAGE" -xzf "$STAGE/uapp.tgz"
echo "== self-contained check of the uninstaller app"
rsync -a scripts/check-self-contained.sh "$HOST":Programming/OpenAudio/oa-build-mafw/scripts/
ssh "$HOST" 'cd ~/Programming/OpenAudio/oa-build-mafw/installer && ../scripts/check-self-contained.sh uapp'
# note: a missing Swift runtime shows up as a launch crash only on a Mac without Xcode; this check is the machine-independent proof

DMG=dist/OA-BeBoB-MAFW-$VERSION.dmg
$KIT/python $KIT/dmg.py installer/dmg.json --version "$VERSION" --icon $ICON --pkg "dist/OA-BeBoB-MAFW-$VERSION.pkg" --uninstaller "$STAGE/Uninstall OA BeBoB MAFW.app" --out "$DMG"
echo "built $DMG"; ls -l "$DMG"; shasum -a 256 "$DMG"
