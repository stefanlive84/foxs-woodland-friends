#!/bin/sh
# usage: run.sh burrow|breaker SCRIPT OUTDIR  -> builds host binary, runs script, converts PPM to PNG (x3)
G=$1; : ${WG_FONT:=/home/steven/woodland-pet/src/rockbox-g2/apps/plugins/fwf_burrow/host_sim/08-Rockfont.bdf}; D=$(cd "$(dirname "$0")" && pwd); P=$D/..; mkdir -p "$3" /tmp/fwf-save
gcc $SIMDEF -O1 -Wall -Wextra -I"$D" -I"$P" -I"$P/../fwf_$G" -o /tmp/fwf-sim-$G "$D/sim.c" "$D/../../fwf_$G/fwf_$G.c" || exit 1
rm -rf /tmp/fwf-save-$G; mkdir -p /tmp/fwf-save-$G
cd "$D" && /tmp/fwf-sim-$G "$2" "$3" /tmp/fwf-save-$G "${WG_FONT:-$D/08-Rockfont.bdf}"
