#!/bin/bash
# Install the OzonicEmu MIDI driver on the SL rig and restart MIDI so Enigma 1.2.2 sees an "Ozonic" (run on the dev Mac).
#   install-sl.sh [memory.syx]   memory.syx = the keyboard's 20 memories (frames); default: the Factory bank made by Riddle's tests
#   install-sl.sh --remove       take it away again (driver, memory and log stay as they are; MIDI restarted)
# Builds on the build PC, copies to fw1814-sl:~/Library/Audio/MIDI Drivers, quits Enigma, restarts MIDIServer, opens Enigma again.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
SL=fw1814-sl; BUILD=fw1814-build; U=bernardosardinha
gui() { local lw; lw=$(ssh $SL "ps ax | awk '/loginwindow.app/ && !/awk/ {print \$1; exit}'"); ssh $SL "sudo launchctl bsexec $lw sudo -u $U $*"; }
restart() {
  gui "osascript -e 'tell application \"Enigma\" to quit'" 2>/dev/null || true
  sleep 2
  ssh $SL "killall MIDIServer 2>/dev/null; true"
  sleep 2
  gui "open -a Enigma"
}
if [ "${1:-}" = "--remove" ]; then
  ssh $SL "rm -rf ~/Library/Audio/MIDI\\ Drivers/OzonicEmu.plugin"; restart; echo "removed"; exit 0
fi
MEM="${1:-$HERE/../../app/build/ozonic-factory.syx}"
[ -f "$MEM" ] || { echo "no memory file $MEM (make -C openaudio-riddle/app test writes build/ozonic-factory.syx)"; exit 1; }
rsync -a --delete --exclude build "$HERE/" $BUILD:Programming/OpenAudio/oa-ozemu/
ssh $BUILD "cd ~/Programming/OpenAudio/oa-ozemu && make 2>&1 | grep -E 'error|warning' || true; lipo -info build/OzonicEmu.plugin/Contents/MacOS/OzonicEmu"
ssh $BUILD "cd ~/Programming/OpenAudio/oa-ozemu/build && tar -cf - OzonicEmu.plugin" | ssh $SL "mkdir -p ~/Library/Audio/MIDI\\ Drivers && cd ~/Library/Audio/MIDI\\ Drivers && rm -rf OzonicEmu.plugin && tar -xf -"
ssh $SL "mkdir -p ~/Library/Application\\ Support/OzonicEmu"
if ssh $SL "test -f ~/Library/Application\\ Support/OzonicEmu/memory.syx"; then echo "memory kept (already on the rig)"; else scp -q "$MEM" "$SL:Library/Application Support/OzonicEmu/memory.syx"; echo "memory installed"; fi
restart
sleep 4
ssh $SL "tail -5 ~/Library/Logs/OzonicEmu.log"
