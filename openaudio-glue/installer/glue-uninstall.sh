#!/bin/bash
# OpenAudio Glue: removes the aggregate devices Glue made and every file any Glue release installed (old paths are never taken off this list), and restarts Core Audio.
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
if [ "${1:-}" != "--update" ] && [ -x "$HERE/glue-aggregate" ]; then      # the aggregates Glue made (user, 2026-12-25); an update keeps them, for the DAW's sessions
  U=$(/usr/bin/stat -f %Su /dev/console)
  if [ -n "$U" ] && [ "$U" != root ]; then /bin/launchctl asuser "$(/usr/bin/id -u "$U")" /usr/bin/sudo -u "$U" "$HERE/glue-aggregate" remove; fi
  "$HERE/glue-aggregate" remove                                            # with nobody logged in, or if the first could not
  /bin/sleep 1                                                             # Core Audio writes its settings before it is restarted
fi
[ "${1:-}" != "--update" ] && [ -x "$HERE/launchpad.sh" ] && "$HERE/launchpad.sh" remove "OpenAudio Glue"   # an update keeps the icon's place
while IFS= read -r a; do [ -n "$a" ] && /bin/rm -rf "$a"; done < <(strays)
for f in "${FILES[@]}"; do /bin/rm -rf "$f"; done
/usr/sbin/pkgutil --forget com.openaudio.glue.pkg >/dev/null 2>&1
[ "${1:-}" = "--update" ] && exit 0
/bin/rm -rf "/Library/Application Support/OpenAudio Glue"
/usr/bin/killall coreaudiod 2>/dev/null
exit 0
