#!/bin/sh
# usage: run.sh SCRIPT OUTDIR SAVEROOT  -> builds the host binary and runs a key script (ISLE_* env vars steer the preview)
D=$(cd "$(dirname "$0")" && pwd); P=$D/..
gcc -DISLE_TEST -O1 -Wall -Wextra -I"$D" -I"$P" -o /tmp/fwf-sim-isle "$D/sim.c" "$P/fwf_isle.c" || exit 1
mkdir -p "$2" "$3"
/tmp/fwf-sim-isle "$1" "$2" "$3" "${WG_FONT:-$(git -C "$(dirname "$0")" rev-parse --show-toplevel)/fonts/08-Rockfont.bdf}"
