#!/bin/bash
# OpenAudio Glue: removes every file any Glue release installed (old paths are never taken off this list) and restarts Core Audio.
# Lives in /Library/Application Support/OpenAudio Glue (the main package's uninstaller removes /Library/Application Support/OpenAudio).
# --update: leave Core Audio alone (the new package restarts it). Never touches the OpenAudio driver package's files.
# --check: list what is still installed (also copies of the app under another name, by bundle ID) and exit 1 if anything is (preinstall, main R160).
FILES=("/Library/Audio/Plug-Ins/HAL/OpenAudioGlue.driver" "/Applications/OpenAudio Glue.app")
HERE=$(cd "$(dirname "$0")" && pwd)
strays() {   # the app under any name in the Applications folders (a Finder duplicate would show twice in Launchpad)
  local d a
  for d in /Applications /Applications/Utilities /Users/*/Applications; do for a in "$d"/*.app; do
    [ -d "$a" ] && [ "$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$a/Contents/Info.plist" 2>/dev/null)" = com.openaudio.glue.app ] && echo "$a"
  done; done
  return 0
}
if [ "${1:-}" = "--check" ]; then
  left=0
  for f in "${FILES[@]}"; do [ -e "$f" ] && { echo "still installed: $f"; left=1; }; done
  while IFS= read -r a; do [ -n "$a" ] && { echo "still installed (copy of the app): $a"; left=1; }; done < <(strays)
  exit $left
fi
[ "${1:-}" != "--update" ] && [ -x "$HERE/launchpad.sh" ] && "$HERE/launchpad.sh" remove "OpenAudio Glue"   # an update keeps the icon's place
while IFS= read -r a; do [ -n "$a" ] && /bin/rm -rf "$a"; done < <(strays)
for f in "${FILES[@]}"; do /bin/rm -rf "$f"; done
/usr/sbin/pkgutil --forget com.openaudio.glue.pkg >/dev/null 2>&1
[ "${1:-}" = "--update" ] && exit 0
/bin/rm -rf "/Library/Application Support/OpenAudio Glue"
/usr/bin/killall coreaudiod 2>/dev/null
exit 0
