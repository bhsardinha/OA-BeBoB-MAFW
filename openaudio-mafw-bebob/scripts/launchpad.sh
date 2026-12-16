#!/bin/bash
# OpenAudio: puts an installed app in Launchpad, or takes it out, for the user logged in at the console (R160).
#   launchpad.sh add    "<app path>" ["<old app name>" ...]   postinstall: drop the Launchpad entries of this project's old app names (only when that
#                                                           app is gone), then register the app with LaunchServices, which makes Launchpad add it
#   launchpad.sh remove "<app name>" ...                    full uninstall: drop the entries of these names
# Why (user, 2026-12-15: "if I install it, it must appear on the Launchpad"): a package installed with `installer` did not register the panel with
# LaunchServices, and Launchpad still held an entry for "OpenAudio BeBoB MAFW" (the panel's name before 0.2.2) pointing at a deleted app, so the
# installed "OA BeBoB MAFW" never showed up (build iMac, 10.13.6, R159/R160). The entry of the current name is never touched: an update keeps the
# icon where the user put it.
# LaunchServices and the Launchpad database (sqlite, <DARWIN_USER_DIR>com.apple.dock.launchpad/db/db; tables apps / items) are per user, so every
# step runs as that user: a root write could leave root-owned journal files the Dock cannot open. Best effort: never fails the install.
MODE=${1:-}; shift
CU=$(/usr/bin/stat -f %Su /dev/console 2>/dev/null)
[ -n "$CU" ] && [ "$CU" != root ] && [ "$CU" != loginwindow ] || exit 0
U() { if [ "$(/usr/bin/id -u)" = 0 ]; then /usr/bin/sudo -u "$CU" "$@"; else "$@"; fi; }
LSREG=/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister
DB="$(U /usr/bin/getconf DARWIN_USER_DIR 2>/dev/null)com.apple.dock.launchpad/db/db"

drop() {   # drop() <app name>: deletes its Launchpad entries; prints 1 when something was deleted
  [ -f "$DB" ] || return 0
  local q=${1//\'/\'\'} ids id
  ids=$(U /usr/bin/sqlite3 "$DB" "select item_id from apps where title='$q';" 2>/dev/null)
  for id in $ids; do
    U /usr/bin/sqlite3 "$DB" "delete from apps where item_id=$id; delete from items where rowid=$id;" 2>/dev/null && echo 1
  done
}

case $MODE in
  add)
    APP=$1; shift
    [ -d "$APP" ] || exit 0
    gone=
    for old in "$@"; do [ -e "/Applications/$old.app" ] || gone+=$(drop "$old"); done
    if [ -n "$gone" ]; then /usr/bin/killall Dock 2>/dev/null; sleep 3; fi     # the Dock keeps the database open: restart it to read the change
    /usr/bin/touch "$APP"
    U "$LSREG" -f "$APP" 2>/dev/null
    ;;
  remove)
    gone=
    for n in "$@"; do gone+=$(drop "$n"); done
    [ -n "$gone" ] && /usr/bin/killall Dock 2>/dev/null
    ;;
esac
exit 0
