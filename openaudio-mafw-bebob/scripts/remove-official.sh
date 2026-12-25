#!/bin/bash
# Removes M-Audio's official FireWire drivers before an install (user, 2026-12-25): they panic on these systems and take the same interfaces.
#   remove-official.sh [--dry-run]     run by the package's preinstall, as root. Exit 1 if one of their kexts could not be removed.
# What goes:
#   - the FireWire (BeBoB) software, every file: the 1.11.2 installer's payload (receipt com.m-audio.firewire.macos.installer_0) plus the older names in
#     M-Audio's own uninstall script. The MIDI plug-in and the device icons sit at the paths this package installs: uninstall.sh handles those.
#   - the ProFire (DICE) kext up to 2.7: 2.5 and 2.6 are the official ones (package 2.4.4), 2.7 is the same code repackaged. From 2.8 on it is OpenAudio's
#     corrected driver, which runs beside this one: never touched. The ProFire panel, Agent and MIDI plug-in stay.
# Kexts are found by bundle identifier, not by name. Nothing is unloaded: a running driver goes at the restart the package asks for.
# ROOT=<folder> works on a copy of the tree (tests).
set -u
DRY=; [ "${1:-}" = "--dry-run" ] && DRY=1
ROOT=${ROOT:-}
PB=/usr/libexec/PlistBuddy
X() { if [ -n "$DRY" ]; then echo "would run: $*"; else "$@"; fi; }
official() {                                  # prints the official kexts present
  local k id v
  for k in "$ROOT"/Library/Extensions/*.kext "$ROOT"/System/Library/Extensions/M-Audio*.kext; do
    [ -f "$k/Contents/Info.plist" ] || continue
    id=$($PB -c 'Print :CFBundleIdentifier' "$k/Contents/Info.plist" 2>/dev/null)
    case $id in
      com.m-audio.driver.firewire) echo "$k";;
      com.m-audio.driver.firewire.dice)
        v=$($PB -c 'Print :CFBundleVersion' "$k/Contents/Info.plist" 2>/dev/null)
        printf '%s\n' "$v" | awk -F. '{ exit !($1 ~ /^[0-9]+$/ && ($1 < 2 || ($1 == 2 && $2 + 0 <= 7))) }' && echo "$k";;
    esac
  done
}
FILES=("/Library/LaunchDaemons/com.m-audio.firewire.helper.plist" "/Library/StartupItems/M-Audio FireWire Audio Helper"
       "/Applications/M-Audio FireWire.app" "/Applications/M-Audio FireWire 410.app" "/Applications/M-Audio FireWire Audiophile.app"
       "/Library/PreferencePanes/M-Audio FWPanel.prefPane" "/Library/PreferencePanes/M-Audio FW410.prefPane" "/Library/PreferencePanes/M-Audio FWAP.prefPane"
       "/Library/Receipts/M-Audio FW Audio Helper.pkg" "/Library/Receipts/M-Audio FW MIDI.pkg" "/Library/Receipts/M-Audio FireWire Artwork.pkg"
       "/Library/Receipts/M-Audio FireWire Kernel Extension.pkg" "/Library/Receipts/M-Audio FireWire Panel.pkg"
       "/Library/Receipts/M-Audio FireWire PrefsPane.pkg" "/Library/Receipts/M-Audio FireWire launchd.pkg")

if [ -z "$ROOT" ] && [ -e "${FILES[0]}" ]; then X /bin/launchctl unload "${FILES[0]}" 2>/dev/null; fi
if [ -z "$ROOT" ] && [ -e "${FILES[1]}" ]; then X /usr/bin/pkill -f "M-Audio FireWire Device Helper"; fi
for f in "${FILES[@]}"; do [ -e "$ROOT$f" ] && { echo "removing the official M-Audio software: $f"; X /bin/rm -rf "$ROOT$f"; }; done
LIST=$(official)
case $LIST in
  */System/Library/*) # macOS 10.15 mounts the system read-only
    [ -z "$ROOT" ] && [ "$(/usr/bin/sw_vers -productVersion | /usr/bin/cut -d. -f1,2)" = 10.15 ] && X /sbin/mount -uw / ;;
esac
while IFS= read -r k; do [ -n "$k" ] && { echo "removing the official M-Audio driver: $k"; X /bin/rm -rf "$k"; }; done <<< "$LIST"
[ -z "$ROOT" ] && /usr/sbin/pkgutil --pkgs 2>/dev/null | /usr/bin/grep -qx com.m-audio.firewire.macos.installer_0 && X /usr/sbin/pkgutil --forget com.m-audio.firewire.macos.installer_0 >/dev/null
[ -n "$DRY" ] && exit 0
LEFT=$(official)
[ -z "$LEFT" ] || { echo "$LEFT"; exit 1; }
exit 0
