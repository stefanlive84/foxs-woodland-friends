#!/bin/sh
# usage: run.sh firefly|dandelion|tunnel SCRIPT OUTDIR [extra gcc flags]  -> host build, run script, PPM -> PNG (x3)
G=$1; D=$(cd "$(dirname "$0")" && pwd); P=$D/..; S=$(realpath "$2"); O=$(realpath -m "$3"); shift 3; mkdir -p "$O"
gcc -O1 -Wall -Wextra -I"$D" -I"$P" "$@" -o /tmp/fwf-sim-$G "$D/sim.c" "$P/fwf_$G.c" || exit 1
rm -rf /tmp/fwf-save-$G; mkdir -p /tmp/fwf-save-$G
(cd "$D" && /tmp/fwf-sim-$G "$S" "$O" /tmp/fwf-save-$G "$D/08-Rockfont.bdf")
python3 "$D/topng.py" "$O"/*.ppm 2>/dev/null; rm -f "$O"/*.ppm
