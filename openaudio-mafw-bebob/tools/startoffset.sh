#!/bin/bash
# Does the recording offset stay the same from one stream start to the next (R166)? Runs looplat several times; each run is a new stream start.
# Needs a loopback cable (one analog OUT n -> one analog IN n) and no other application using the interface.
#   startoffset.sh OUT [RUNS]     clicks on output OUT only; RUNS stream starts, default 10
# LOOPLAT=path of the looplat binary (default: beside this script). Prints one line per start, then the spread per input channel.
OUT=${1:?usage: startoffset.sh OUT [RUNS]}; RUNS=${2:-10}; T=${LOOPLAT:-$(dirname "$0")/looplat}
if ioreg -r -c com_openaudio_FWEngine2 -w0 | grep -q '"IOAudioEngineState" = 1'; then echo "the interface is in use: stop audio first"; exit 1; fi
for ((i = 1; i <= RUNS; i++)); do
  LOOPLAT_OUT=$OUT "$T" 0 0 4 | awk -v r="$i" '/round trip/{print r, $3, $6}'
  sleep 1
done | awk '{ k = $2; v = $3; printf "start %2d  in %d  %d frames\n", $1, k, v; if (!(k in n) || v < lo[k]) lo[k] = v; if (!(k in n) || v > hi[k]) hi[k] = v; n[k]++ }
  END { for (k in n) printf "in %d: %d clicks, %d to %d frames, spread %d\n", k, n[k], lo[k], hi[k], hi[k] - lo[k]; if (!length(n)) print "no click came back: check the cable, the output level and the input gain" }'
