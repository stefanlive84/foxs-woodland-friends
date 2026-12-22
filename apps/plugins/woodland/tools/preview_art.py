#!/usr/bin/env python3
"""Contact sheet of every species x style (and the wearables): python3 -I preview_art.py out.png"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_art as g
from PIL import Image

def palette(sp, var, eye):
    m, l, a, s = g.PALS[sp][var]
    e = g.rgb(g.EYES[eye])
    return [(0, 0, 0), g.mix(g.mul(m, .5), (0x6a, 0x3e, 0x30), .35), m, g.mul(m, .8), l, g.mul(e, .8), a, s,
            (255, 255, 255), g.mul(e, .32), g.mix(e, (255, 255, 255), .45), g.mix(m, s, .55), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0)]

def put(im, cv, pal, ox, oy, scale=1):
    for y in range(cv.h):
        for x in range(cv.w):
            v = cv.p[y][x]
            if v:
                for dy in range(scale):
                    for dx in range(scale):
                        if 0 <= ox + x * scale + dx < im.width and 0 <= oy + y * scale + dy < im.height:
                            im.putpixel((ox + x * scale + dx, oy + y * scale + dy), pal[v])

def main(out):
    n = len(g.SPECIES)
    im = Image.new("RGB", (n * 70, 4 * 70 + 80), (190, 220, 160))
    fc, fm = g.face("neutral")
    for si, (nm, fn, *_r) in enumerate(g.SPECIES):
        for st in (0, 1):
            cv, fa, mouth, geo = fn(st)
            for r, var in enumerate((0, 3)):
                pal = palette(nm, var, 1 + st)
                ox, oy = si * 70 + 3, (st * 2 + r) * 70 + 3
                put(im, cv, pal, ox, oy, 2)
                put(im, fc, pal, ox + fa[0] * 2, oy + fa[1] * 2, 2)
                if mouth: put(im, fm, pal, ox + fa[0] * 2, oy + fa[1] * 2, 2)
    # wearables on a fox / frog
    for k, (nm, slot, fn) in enumerate(g.ITEMS):
        pass
    im.save(out)

main(sys.argv[1])
