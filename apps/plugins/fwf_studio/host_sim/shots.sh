#!/bin/sh
# sh shots.sh tumble|studio SCRIPT OUTDIR  : runs the sim in a scratch root, converts PPM to 3x PNG
d=$(cd "$(dirname "$0")" && pwd); root=$(mktemp -d); mkdir -p "$3"
cp ${FWF_ROOT_SEED:+$FWF_ROOT_SEED/. } /dev/null 2>/dev/null
[ -n "$FWF_ROOT_SEED" ] && cp -r "$FWF_ROOT_SEED"/. "$root"/
cd "$(dirname "$(find "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)/fonts" -name 08-Rockfont.bdf | head -1)")" && /tmp/fwf-sim-$1 "$2" "$3" "$root"
python3 -I - "$3" <<'P'
import sys, glob
from PIL import Image
for p in glob.glob(sys.argv[1] + "/*.ppm"):
    Image.open(p).resize((384, 480), Image.NEAREST).save(p[:-4] + ".png"); __import__("os").remove(p)
P
echo "root: $root"
