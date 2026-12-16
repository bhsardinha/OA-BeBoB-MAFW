#!/bin/bash
# OpenAudio BeBoB MAFW -- first run with an M-Audio Ozonic (plan docs/BUILD_OZONIC_PLAN_v3.md, V-1). For a volunteer on macOS 15 (11 to 15
# accepted), Intel Mac. No Xcode needed: the tools are in ./bin. Steps:
#   ./ozonic-volunteer.sh check                      is this Mac ready? (macOS, Intel, SIP, FireWire, the Ozonic, other M-Audio drivers)
#   ./ozonic-volunteer.sh install <package.pkg>      installs the Modern package (asks for your password); then allow it and restart
#   ./ozonic-volunteer.sh collect [--loopback]       after the restart: what the driver, CoreAudio, CoreMIDI, the panel and Riddle see;
#                                                    a zip on the Desktop to send back. --loopback: a cable from Ozonic OUT 3/4 to LINE IN 3/4
#   ./ozonic-volunteer.sh uninstall                  removes everything the package installed (then restart)
# Nothing is ever written to the keyboard's memory (Riddle only reads it). The report holds no user or computer names: the home folder,
# user name and computer name are replaced in every file before zipping.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
# a downloaded zip marks every file "quarantined": macOS would refuse the unsigned tools in bin/
xattr -dr com.apple.quarantine "$HERE" 2>/dev/null
BIN="$HERE/bin"
PANEL="/Applications/OA BeBoB MAFW.app/Contents/MacOS/OA BeBoB MAFW"
UNINSTALL="/Library/Application Support/OpenAudio/uninstall.sh"
say()  { printf '%s\n' "$*"; }
ok()   { printf '  OK    %s\n' "$*"; }
warn() { printf '  WARN  %s\n' "$*"; }
bad()  { printf '  STOP  %s\n' "$*"; FAIL=1; }

riddle_app() {
    for d in "/Applications" "$HOME/Applications" "$HERE" "$HOME/Downloads" "$HOME/Desktop"; do
        [ -x "$d/OpenAudio Riddle.app/Contents/MacOS/OpenAudio Riddle" ] && { echo "$d/OpenAudio Riddle.app/Contents/MacOS/OpenAudio Riddle"; return; }
    done
}

# runs a command for at most N seconds (no coreutils timeout on macOS)
limit() { local n=$1; shift; "$@" & local p=$!; ( sleep "$n"; kill "$p" 2>/dev/null ) & local w=$!; wait "$p" 2>/dev/null; local r=$?; kill "$w" 2>/dev/null; return $r; }

check() {
    FAIL=0
    say "OpenAudio Ozonic volunteer run -- check"
    local v; v=$(sw_vers -productVersion); local major=${v%%.*}
    if [ "$major" = 15 ]; then ok "macOS $v"; elif [ "$major" -ge 11 ] 2>/dev/null && [ "$major" -le 15 ]; then warn "macOS $v (the run is planned for 15; 11 to 15 should work)"; else bad "macOS $v: the Modern edition needs macOS 11 to 15"; fi
    if [ "$(sysctl -n hw.optional.arm64 2>/dev/null)" = 1 ]; then bad "an Apple Silicon Mac: the driver is for Intel Macs only"; else ok "Intel Mac ($(sysctl -n hw.model))"; fi
    # unsigned kexts load when SIP is off, or when its kext part is off (custom configurations, e.g. OpenCore Legacy Patcher)
    local sip; sip=$(csrutil status 2>/dev/null)
    if printf '%s' "$sip" | grep -qi "status: disabled" || printf '%s' "$sip" | grep -qi "Kext Signing: disabled"; then
        ok "System Integrity Protection allows unsigned kernel extensions"
    else bad "System Integrity Protection blocks unsigned kernel extensions: see 'Turning SIP off' in README.md"; fi
    # the Ozonic is connected only after the install (manual: install first, then shut down and connect)
    local installed=0; [ -x "$PANEL" ] && installed=1
    local fw; fw=$(system_profiler SPFireWireDataType 2>/dev/null)
    if [ -z "$fw" ]; then
        if [ $installed = 1 ]; then bad "no FireWire found: shut the Mac down, connect the Ozonic (and the Thunderbolt adapter, if you use one), switch it on, then the Mac"
        else warn "no FireWire found yet: fine before the install if you use a Thunderbolt adapter that is not plugged in"; fi
    elif printf '%s' "$fw" | grep -qi "ozonic"; then ok "the Ozonic is on the FireWire bus"
    elif printf '%s' "$fw" | grep -qi "m-audio\|0x000d6c\|0xd6c"; then warn "an M-Audio device is on the bus, but not named Ozonic yet (normal before the driver starts its firmware)"
    elif [ $installed = 1 ]; then bad "no Ozonic on the FireWire bus: shut the Mac down, connect the Ozonic (never while anything is on), switch it on, then the Mac"
    else ok "FireWire is present (connect the Ozonic after the install, with everything off)"; fi
    if ls /System/Library/Extensions /Library/Extensions 2>/dev/null | grep -qi "maudio\|m-audio\|DICE"; then warn "an M-Audio / Avid driver is installed: remove it first (it must not run with ours)"; fi
    [ -n "$(riddle_app)" ] && ok "OpenAudio Riddle found" || warn "OpenAudio Riddle not found: drag it to Applications from its disk image (needed for the keyboard part)"
    [ -x "$PANEL" ] && ok "the OA BeBoB MAFW panel is installed" || say "  --    the driver is not installed yet (next: install)"
    [ $FAIL = 0 ] && say "Ready." || say "Fix the STOP lines first."
    return $FAIL
}

install_pkg() {
    local pkg="${1:-}"
    [ -f "$pkg" ] || { say "usage: $0 install <OA-BeBoB-MAFW-...-modern.pkg>"; exit 1; }
    check || exit 1
    say ""; say "Installing $(basename "$pkg") (your password is asked by macOS)..."
    sudo installer -pkg "$pkg" -target / || { say "The installer failed."; exit 1; }
    say ""
    say "Done. Now:"
    say "  1. If macOS shows a message about blocked system software: System Settings > Privacy & Security > Allow."
    say "  2. Shut the Mac down (Apple menu > Shut Down). With the Mac off: connect the Ozonic's FireWire cable,"
    say "     switch the Ozonic on (its 12 V supply only on a four-pin FireWire port), then turn the Mac on last."
    say "  3. Wait a minute after login, then in Terminal: cd ~/Downloads/ozonic-volunteer-kit && ./ozonic-volunteer.sh collect"
}

collect() {
    local loop=0; [ "${1:-}" = "--loopback" ] && loop=1
    local out="$HOME/Desktop/ozonic-report-$(date +%Y%m%d-%H%M)"
    mkdir -p "$out"
    say "Collecting into $out (about 3 minutes). Quit every audio and MIDI application first: the sample rate is changed."
    {
        echo "== volunteer script"; echo "$(basename "$0") collect $*"; date -u
        echo "== system"; sw_vers; uname -m; sysctl -n hw.model; csrutil status
        echo "== driver loaded"; kmutil showloaded --list-only 2>/dev/null | grep -i openaudio || kextstat 2>/dev/null | grep -i openaudio || echo "not loaded"
        echo "== installed"; ls -la /Library/Extensions/OpenAudioBeBoBMAFW.kext/Contents 2>&1
        defaults read /Library/Extensions/OpenAudioBeBoBMAFW.kext/Contents/Info.plist CFBundleShortVersionString 2>&1
        echo "== helper"; launchctl print system/com.openaudio.bebobmafw.helper 2>&1 | head -20
    } > "$out/system.txt" 2>&1
    system_profiler SPFireWireDataType > "$out/firewire.txt" 2>&1
    # the driver's view: the Ozonic's registry entry (properties, MADebugTrace), the FireWire device and its nub (bootloader or runtime)
    ioreg -l -w0 -r -c com_openaudio_FWOzonicDevice > "$out/ioreg-ozonic.txt" 2>&1
    if [ ! -s "$out/ioreg-ozonic.txt" ]; then
        say "  The driver does not see the Ozonic yet. If it was just switched on, wait a minute; otherwise switch the Ozonic off, wait 5 s,"
        say "  switch it on (leave the cable connected), wait a minute and run collect again. Collecting anyway (the report shows why)."
    fi
    ioreg -l -w0 -r -c com_openaudio_FWMetaNub > "$out/ioreg-nub.txt" 2>&1
    ioreg -l -w0 -r -c IOFireWireDevice > "$out/ioreg-firewire.txt" 2>&1
    MA_CLASS=com_openaudio_FWOzonicDevice "$BIN/maprop" allxml > "$out/settings.xml" 2>&1
    # CoreAudio
    system_profiler SPAudioDataType > "$out/coreaudio.txt" 2>&1
    { echo "== halinfo"; limit 20 "$BIN/halinfo"
      echo "== ratecycle 44.1 / 48 / 88.2 / 96 / back to 48 kHz"; limit 90 "$BIN/ratecycle" 44100 48000 88200 96000 48000
      echo "== halinfo at 48 kHz"; limit 20 "$BIN/halinfo"
      echo "== aduplex: 10 s of duplex streaming (silence out)"; limit 30 "$BIN/aduplex" 10
    } > "$out/coreaudio-tests.txt" 2>&1
    if [ $loop = 1 ]; then { echo "== looplat 48 kHz / 256 frames, cable OUT 3/4 -> LINE IN 3/4"; limit 40 "$BIN/looplat" 48000 256 8; } > "$out/loopback.txt" 2>&1; fi
    # CoreMIDI
    { echo "== midiprobe list"; limit 20 "$BIN/midiprobe" list; } > "$out/coremidi.txt" 2>&1
    # the panel as it sees the unit (PNGs of every view, then it quits)
    if [ -x "$PANEL" ]; then mkdir -p "$out/panel"; limit 90 "$PANEL" --snapshot "$out/panel" > "$out/panel/panel.log" 2>&1; fi
    # Riddle: identity and Receive of the 20 presets (read only)
    local r; r=$(riddle_app)
    [ -n "$r" ] && xattr -dr com.apple.quarantine "${r%/Contents/MacOS/*}" 2>/dev/null     # Riddle comes from a downloaded disk image
    if [ -n "$r" ]; then mkdir -p "$out/riddle"; limit 200 "$r" --probe "$out/riddle" > "$out/riddle/riddle.log" 2>&1; else echo "Riddle not found" > "$out/riddle-missing.txt"; fi
    # the driver's and the helper's messages since boot, and any kernel panic report of the last 3 days
    log show --last boot --style compact --predicate 'senderImagePath CONTAINS[c] "OpenAudio" OR process CONTAINS[c] "openaudio" OR eventMessage CONTAINS[c] "Ozonic"' > "$out/log-since-boot.txt" 2>&1
    find /Library/Logs/DiagnosticReports -name '*panic*' -mtime -3 -exec cp {} "$out/" \; 2>/dev/null
    # privacy: no home folder, user name or computer name in the report
    local u cn hn; u=$(id -un); cn=$(scutil --get ComputerName 2>/dev/null); hn=$(scutil --get LocalHostName 2>/dev/null)
    find "$out" -type f \( -name '*.txt' -o -name '*.xml' -o -name '*.log' -o -name '*.panic' -o -name '*.ips' \) -print0 | while IFS= read -r -d '' f; do
        LC_ALL=C perl -pi -e "s#\Q$HOME\E#~#g; s#\b\Q$u\E\b#USER#g;" "$f"
        [ -n "$cn" ] && LC_ALL=C perl -pi -e "s#\Q$cn\E#COMPUTER#g" "$f"
        [ -n "$hn" ] && LC_ALL=C perl -pi -e "s#\Q$hn\E#COMPUTER#g" "$f"
    done
    ditto -c -k --keepParent "$out" "$out.zip"
    say ""
    say "Report: $out.zip -- please send it back (you can look inside first: plain text, PNGs and the keyboard's presets)."
    grep "RESULT" "$out/riddle/probe.txt" 2>/dev/null | sed 's/^ *[0-9.]* /Riddle: /'
}

uninstall() {
    [ -x "$UNINSTALL" ] || { say "Nothing to remove (the package is not installed)."; exit 0; }
    sudo "$UNINSTALL" && say "Removed. Restart the Mac. OpenAudio Riddle: drag it from Applications to the Trash."
}

case "${1:-}" in
    check) check ;;
    install) install_pkg "${2:-}" ;;
    collect) collect "${2:-}" ;;
    uninstall) uninstall ;;
    *) sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//' ;;
esac
