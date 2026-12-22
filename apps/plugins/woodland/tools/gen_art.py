#!/usr/bin/env python3
"""Generates art.c / art.h for the Woodland Pet plugin (original pixel art).
   python3 -I gen_art.py OUTDIR      (default: the directory above tools/)

Pets are 32x32, 4 bits per pixel (high nibble first), colour 0 = clear.
Pet palette slots: 1 outline, 2 main, 3 shade, 4 light, 5 spare,
6 accent (nose/blush/inner ear), 7 secondary (socks/spines/tail tip).
"""
import math, os, sys

OUT = (90, 58, 44)
def rgb(h): return (int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16))
def mul(c, f): return tuple(max(0, min(255, int(v * f))) for v in c)
def mix(a, b, t): return tuple(int(a[i] * (1 - t) + b[i] * t) for i in range(3))

class Cv:
    def __init__(s, w, h): s.w, s.h = w, h; s.p = [[0] * w for _ in range(h)]
    def get(s, x, y): return s.p[y][x] if 0 <= x < s.w and 0 <= y < s.h else 0
    def put(s, x, y, c):
        if 0 <= x < s.w and 0 <= y < s.h: s.p[y][x] = c
    def ell(s, cx, cy, rx, ry, c):
        for y in range(s.h):
            for x in range(s.w):
                if ((x + .5 - cx) / rx) ** 2 + ((y + .5 - cy) / ry) ** 2 <= 1: s.put(x, y, c)
    def rect(s, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1): s.put(x, y, c)
    def tri(s, a, b, c_, col):
        def sg(p, q, r): return (p[0] - r[0]) * (q[1] - r[1]) - (q[0] - r[0]) * (p[1] - r[1])
        for y in range(s.h):
            for x in range(s.w):
                p = (x + .5, y + .5)
                d1, d2, d3 = sg(p, a, b), sg(p, b, c_), sg(p, c_, a)
                if not ((d1 < 0 or d2 < 0 or d3 < 0) and (d1 > 0 or d2 > 0 or d3 > 0)): s.put(x, y, col)
    def shade(s, base, sh):
        """rim-shade 'base' pixels that have empty space down-right"""
        o = [r[:] for r in s.p]
        for y in range(s.h):
            for x in range(s.w):
                if o[y][x] == base and (s.get(x + 1, y + 1) == 0 or s.get(x + 2, y + 2) == 0 or s.get(x + 1, y) == 0):
                    s.p[y][x] = sh
    def outline(s, col=1):
        o = [r[:] for r in s.p]
        for y in range(-1, s.h + 1):
            for x in range(-1, s.w + 1):
                if s.get(x, y) == 0 and any(o[y + dy][x + dx] if 0 <= x + dx < s.w and 0 <= y + dy < s.h else 0
                                            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1))):
                    s.put(x, y, col)
    def pack(s):
        out = []
        for y in range(s.h):
            row = s.p[y] + [0] * (s.w & 1)
            for x in range(0, s.w, 2): out.append((row[x] << 4) | row[x + 1])
        return out

# ---------------------------------------------------------------- pets (chibi: head ~60% of the body)
# Pet palette (16): 1 soft outline, 2 main, 3 shade, 4 light, 5 iris dark, 6 accent (nose/blush/inner ear),
# 7 secondary (socks/spines/tail tip), 8 white highlight, 9 pupil, 10 iris light
def fox():
    c = Cv(32, 32)
    c.ell(25, 24, 4.2, 5.8, 2); c.ell(25.5, 20.5, 3.2, 3, 4)          # tail + pale tip
    c.ell(16, 26, 6.5, 4.6, 2); c.ell(16, 27, 4, 3.2, 4)              # small body, belly
    c.ell(11.5, 30, 2.6, 1.6, 7); c.ell(20.5, 30, 2.6, 1.6, 7)        # socks
    c.tri((4, 12), (5.5, 0), (14, 5.5), 2); c.tri((28, 12), (26.5, 0), (18, 5.5), 2)
    c.tri((7, 9), (7.4, 3.2), (11.5, 6.4), 6); c.tri((25, 9), (24.6, 3.2), (20.5, 6.4), 6)
    c.ell(16, 13.5, 12.2, 10, 2)                                      # big head
    c.tri((2.5, 17), (8, 17.5), (6, 22.5), 4); c.tri((29.5, 17), (24, 17.5), (26, 22.5), 4)   # cheek fluff
    c.ell(16, 20.6, 7.5, 3.4, 4)                                      # pale muzzle
    c.shade(2, 3); c.rect(15, 19, 16, 19, 6)
    c.outline(); return c, (4, 12, 24, 12), True

def hedgehog():
    c = Cv(32, 32)
    c.ell(16, 16, 12.2, 11.5, 7)
    for i in range(17):
        a = math.radians(-205 + i * 14.5)
        bx, by = 16 + 11 * math.cos(a), 16 + 10.5 * math.sin(a)
        tx, ty = 16 + 14.3 * math.cos(a), 16 + 13.8 * math.sin(a)
        n = (-math.sin(a) * 1.8, math.cos(a) * 1.8)
        c.tri((bx - n[0], by - n[1]), (bx + n[0], by + n[1]), (tx, ty), 7)
    for y in range(32):
        for x in range(32):
            if c.get(x, y) == 7 and (x + 2 * y) % 5 == 0: c.put(x, y, 3)
    c.ell(16, 27, 6.8, 4, 2); c.ell(16, 27.5, 4, 3, 4)
    c.ell(11.5, 30.5, 2.6, 1.4, 6); c.ell(20.5, 30.5, 2.6, 1.4, 6)
    c.ell(7.5, 8.8, 2.8, 2.8, 2); c.ell(24.5, 8.8, 2.8, 2.8, 2); c.ell(7.5, 9.2, 1.5, 1.5, 6); c.ell(24.5, 9.2, 1.5, 1.5, 6)
    c.ell(16, 15.5, 11, 9.5, 4)                                        # pale face
    c.ell(16, 22, 4.5, 3, 2)
    c.ell(16, 22, 4.5, 3, 4); c.rect(15, 19, 16, 19, 1)
    c.shade(2, 3); c.outline(); return c, (4, 13, 24, 12), True

def owl():
    c = Cv(32, 32)
    c.ell(16, 16, 13, 12.4, 2)
    c.ell(16, 25, 9.5, 5.8, 2)
    c.tri((4, 10), (4.5, 0.5), (12, 4.5), 2); c.tri((28, 10), (27.5, 0.5), (20, 4.5), 2)
    c.tri((6.5, 7.5), (6.8, 3), (10, 5), 7); c.tri((25.5, 7.5), (25.2, 3), (22, 5), 7)
    c.ell(16, 26, 6, 4.2, 4)                                          # chest
    for k in (-1, 0, 1):
        c.put(16 + k * 3 - 1, 25, 3); c.put(16 + k * 3, 26, 3); c.put(16 + k * 3 + 1, 25, 3)
    c.ell(3.8, 23, 2.6, 5, 3); c.ell(28.2, 23, 2.6, 5, 3)             # wing tips
    c.ell(10, 16, 6.4, 7, 3); c.ell(22, 16, 6.4, 7, 3)                # eye discs
    c.ell(10, 16, 5.6, 6.2, 4); c.ell(22, 16, 5.6, 6.2, 4)
    c.tri((14.4, 19.2), (17.6, 19.2), (16, 22.8), 6)
    c.ell(12, 30.4, 2.6, 1.2, 6); c.ell(20, 30.4, 2.6, 1.2, 6)
    c.shade(2, 3); c.outline(); return c, (4, 12, 24, 12), False

def egg():
    c = Cv(32, 32)
    c.ell(16, 17, 10, 13, 2)
    for (x, y, r, col) in ((12, 11, 2.2, 6), (21, 15, 2.8, 6), (12, 22, 2.6, 3), (19, 24, 1.8, 4), (16, 6, 1.6, 3)):
        c.ell(x, y, r, r, col)
    c.ell(11, 9, 1.4, 2.4, 8)
    c.shade(2, 3); c.outline(); return c

def eye(c, x, y, half=False):
    rows = ["1111", "5885", "5995", "5995", "AAAA", "0AA0"]
    for r, s in enumerate(rows):
        if half and r < 2: continue
        for k, ch in enumerate(s):
            v = {"0": 0, "1": 1, "5": 5, "8": 8, "9": 9, "A": 10}[ch]
            if v: c.put(x + k, y + r, v)
    if not half: c.put(x + 2, y + 4, 8)

def arc(c, x, y):
    c.put(x, y + 1, 1); c.put(x + 1, y, 1); c.put(x + 2, y, 1); c.put(x + 3, y + 1, 1)

FACES = ["neutral", "happy", "sad", "sleep", "eat", "blink", "sulk"]
def face(kind):
    c = Cv(24, 12)
    EL, ER = 4, 16
    if kind in ("neutral",): eye(c, EL, 1); eye(c, ER, 1)
    elif kind in ("sad", "sulk"):
        eye(c, EL, 1, True); eye(c, ER, 1, True)
        if kind == "sad":
            c.put(EL + 1, 7, 8); c.put(EL + 1, 8, 8); c.put(ER + 2, 6, 1)
            c.put(EL, 1, 1); c.put(EL + 1, 1, 1); c.put(ER + 2, 1, 1); c.put(ER + 3, 1, 1)
        else: c.rect(EL - 1, 1, EL + 3, 1, 1); c.rect(ER, 1, ER + 4, 1, 1)
    elif kind in ("happy", "eat"): arc(c, EL, 2); arc(c, ER, 2)
    else: c.rect(EL, 3, EL + 3, 3, 1); c.rect(ER, 3, ER + 3, 3, 1)
    if kind in ("neutral", "happy", "eat", "blink"):
        c.rect(2, 7, 4, 7, 6); c.rect(19, 7, 21, 7, 6)
    mouth = Cv(24, 12)
    if kind in ("neutral", "blink"): m = [(10, 8), (11, 9), (12, 9), (13, 8)]
    elif kind == "happy": m = [(10, 8), (11, 8), (12, 8), (13, 8)]; mouth.rect(11, 9, 12, 9, 6)
    elif kind == "eat": m = [(10, 8), (11, 8), (12, 8), (13, 8), (10, 9), (13, 9), (11, 10), (12, 10)]; mouth.rect(11, 9, 12, 9, 6)
    elif kind == "sad": m = [(10, 9), (11, 8), (12, 8), (13, 9)]
    elif kind == "sleep": m = [(11, 9), (12, 9)]
    else: m = [(10, 9), (11, 9), (12, 9), (13, 9)]
    for (x, y) in m: mouth.put(x, y, 1)
    return c, mouth

# ---------------------------------------------------------------- palettes
SOFT = rgb("#5a3a2c")
def pal(main, light, accent, second, iris):
    m = rgb(main)
    return [(0, 0, 0), mix(mul(m, .5), rgb("#6a3e30"), .35), m, mul(m, .8), rgb(light), mul(rgb(iris), .8),
            rgb(accent), rgb(second), rgb("#ffffff"), mul(rgb(iris), .32), mix(rgb(iris), rgb("#ffffff"), .45),
            (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0)]
PETS = {
 "fox": [pal("#f0a060", "#fff1dc", "#f7a8a0", "#8a5236", "#3f9a86"),
         pal("#b9cbe0", "#f7fbff", "#f4b3c6", "#6a7a96", "#5a86d0"),
         pal("#c7765a", "#f8dfc8", "#f09a8c", "#5e3428", "#9a6a3a"),
         pal("#f0cc60", "#fff8d8", "#f6aa86", "#9a6a30", "#7a5ac8")],
 "hedgehog": [pal("#e2c29a", "#fbefdc", "#f4a9a0", "#8a6240", "#4a8a60"),
              pal("#d4cec6", "#f7f3ee", "#f2b0bc", "#6e6a76", "#5a7ac8"),
              pal("#e8a678", "#fbe3cc", "#f4a096", "#9a4e38", "#8a5a30"),
              pal("#d2b0c8", "#f9ecf4", "#f4a3b6", "#7a5472", "#c05a8a")],
 "owl": [pal("#b98a60", "#f6e6cc", "#f2a850", "#6a4630", "#3a8aa8"),
         pal("#a6aeb8", "#f4f6f8", "#eab25a", "#566070", "#6a6ad0"),
         pal("#efdfba", "#fffbf2", "#f0983e", "#a07c58", "#c0803a"),
         pal("#cf7a52", "#f9dfc0", "#f6c04c", "#703a28", "#4a9a5a")],
}
ITEMPAL = [(0, 0, 0), SOFT, rgb("#e0605a"), rgb("#a8403c"), rgb("#7cb85c"), rgb("#4e8a42"),
           rgb("#6a98d8"), rgb("#4468a8"), rgb("#f6b4c8"), rgb("#f6d870"), rgb("#a07040"),
           rgb("#d09c68"), rgb("#fff6e8"), rgb("#b4d8f0"), rgb("#e0b448"), rgb("#8a7a6a")]

# ---------------------------------------------------------------- items
def scarf():
    c = Cv(20, 7); c.ell(10, 2.8, 9.4, 2.6, 2); c.rect(13, 4, 16, 6, 2); c.rect(13, 6, 16, 6, 3)
    for x in range(2, 18, 3): c.put(x, 2, 3)
    c.shade(2, 3); c.outline(); return c
def tunic():
    c = Cv(14, 9); c.ell(7, 4.5, 6.5, 4, 4); c.rect(1, 5, 12, 5, 10)
    c.rect(6, 5, 7, 5, 9); c.rect(6, 2, 7, 3, 9); c.ell(7, 1, 3, 1.2, 5); c.shade(4, 5); c.outline(); return c
def overalls():
    c = Cv(14, 10); c.ell(7, 6, 6.5, 4, 6); c.rect(2, 0, 3, 3, 6); c.rect(10, 0, 11, 3, 6)
    c.rect(5, 5, 8, 7, 13); c.put(2, 3, 9); c.put(11, 3, 9)
    c.shade(6, 7); c.outline(); return c
def flower():
    c = Cv(11, 9)
    for k in range(5):
        a = math.radians(-90 + k * 72); c.ell(5.5 + 2.6 * math.cos(a), 4.5 + 2.6 * math.sin(a), 1.9, 1.9, 8)
    c.ell(5.5, 4.5, 1.5, 1.5, 9); c.rect(4, 7, 5, 8, 4); c.outline(); return c
def glasses():
    c = Cv(24, 9)
    for cx in (6, 18):
        c.ell(cx, 4.5, 5.2, 4.4, 14); c.ell(cx, 4.5, 4.0, 3.2, 0)
    c.rect(11, 3, 12, 3, 14); c.put(0, 3, 14); c.put(23, 3, 14); c.put(1, 2, 14); c.put(22, 2, 14)
    return c
def hat():
    c = Cv(16, 8); c.ell(8, 6, 7.5, 3.4, 10); c.rect(0, 6, 15, 7, 0)
    c.rect(7, 0, 8, 2, 10); c.ell(8, 3.6, 5.5, 1.5, 11)
    for x in range(1, 15):
        for y in range(3, 7):
            if (x + y) % 3 == 0 and c.get(x, y) == 10: c.put(x, y, 11)
    c.rect(8, 0, 11, 1, 4); c.outline(); return c
OUTFITS = [scarf(), tunic(), overalls()]
ACCS = [flower(), glasses(), hat()]
# anchors (top-left of the item in 32x32 pet space): [animal][item]
OUTFIT_AT = [[(6, 23), (9, 21), (9, 21)], [(6, 23), (9, 22), (9, 22)], [(6, 24), (9, 23), (9, 23)]]
ACC_AT = [[(18, 2), (4, 11), (8, 0)], [(19, 4), (4, 12), (8, 1)], [(19, 1), (4, 11), (8, 0)]]

# ---------------------------------------------------------------- icons 16x16
def ic_apple():
    c = Cv(16, 16); c.ell(8, 9.5, 5.5, 5.5, 2); c.ell(5.5, 7, 1.5, 2, 12); c.rect(7, 2, 8, 3, 10)
    c.tri((8, 3), (13, 1), (10, 5), 4); c.shade(2, 3); c.outline(); return c
def ic_ball():
    c = Cv(16, 16); c.ell(8, 8, 6.2, 6.2, 9)
    for y in range(16):
        for x in range(16):
            if c.get(x, y) == 9:
                for cx in (0, 16):
                    d = math.hypot(x + .5 - cx, y + .5 - 8)
                    if 5.6 < d < 7.0: c.put(x, y, 12)
    c.outline(); return c
def ic_moon():
    c = Cv(16, 16); c.ell(8, 8, 6, 6, 9); c.ell(11, 6.5, 5, 5, 0); c.put(12, 12, 9); c.outline(); return c
def ic_drop():
    c = Cv(16, 16); c.tri((8, 1), (3.5, 8), (12.5, 8), 13); c.ell(8, 10, 4.6, 4.6, 13); c.ell(6.2, 10, 1.1, 1.8, 12); c.outline(); return c
def ic_bag():
    c = Cv(16, 16); c.ell(8, 10, 6, 5, 11); c.rect(5, 3, 10, 5, 10); c.rect(6, 4, 9, 4, 0); c.rect(5, 7, 10, 7, 2); c.outline(); return c
def ic_heart():
    c = Cv(16, 16); c.ell(5, 6, 3.4, 3.4, 2); c.ell(11, 6, 3.4, 3.4, 2); c.tri((1.8, 7), (14.2, 7), (8, 14), 2); c.put(4, 5, 12); c.outline(); return c
def ic_bolt():
    c = Cv(16, 16); c.tri((9, 1), (4, 9), (8, 9), 9); c.tri((7, 15), (12, 7), (8, 7), 9); c.outline(); return c
def ic_coin():
    c = Cv(16, 16); c.ell(8, 8, 5.5, 5.5, 14); c.ell(8, 8, 3.5, 3.5, 9); c.rect(7, 6, 8, 10, 14); c.outline(); return c
def ic_acorn():
    c = Cv(16, 16); c.ell(8, 10, 4.6, 5.4, 11); c.ell(8, 6, 6, 3.4, 10); c.rect(7, 1, 8, 3, 10)
    for x in range(3, 14):
        if x % 2: c.put(x, 5, 11)
    c.ell(6.2, 11, 1, 2, 12); c.outline(); return c
def ic_mush():
    c = Cv(16, 16); c.rect(6, 9, 9, 14, 12); c.ell(8, 8, 6.8, 5, 2); c.rect(1, 8, 14, 9, 0)
    c.rect(6, 9, 9, 14, 12); c.ell(8, 8.5, 6.8, 3, 2); c.ell(5, 6, 1.3, 1.3, 12); c.ell(10, 5.5, 1.6, 1.6, 12); c.put(8, 8, 12)
    c.outline(); return c
def ic_jar():
    c = Cv(16, 16); c.rect(4, 5, 11, 14, 9); c.rect(3, 2, 12, 4, 10); c.rect(5, 8, 10, 11, 12); c.put(5, 6, 12); c.outline(); return c
def ic_star():
    c = Cv(16, 16)
    pts = [(8 + (7 if k % 2 == 0 else 3) * math.cos(math.radians(-90 + k * 36)),
            8 + (7 if k % 2 == 0 else 3) * math.sin(math.radians(-90 + k * 36))) for k in range(10)]
    for k in range(10): c.tri((8, 8), pts[k], pts[(k + 1) % 10], 9)
    c.outline(); return c
ICONS = [("apple", ic_apple), ("ball", ic_ball), ("moon", ic_moon), ("drop", ic_drop), ("bag", ic_bag),
         ("heart", ic_heart), ("bolt", ic_bolt), ("coin", ic_coin), ("acorn", ic_acorn), ("mush", ic_mush),
         ("jar", ic_jar), ("star", ic_star)]

# ---------------------------------------------------------------- output
def arr(name, data, typ="uint8_t", per=16, const="const "):
    s = "static %s%s %s[%d] = {\n" % (const, typ, name, len(data))
    for i in range(0, len(data), per): s += "    " + ", ".join("0x%02x" % v for v in data[i:i + per]) + ",\n"
    return s + "};\n"
def c24(c): return "0x%02x%02x%02x" % c

def main(outdir):
    names = list(PETS)
    cs, anchors = [], []
    for fn in (fox, hedgehog, owl):
        cv, fa, mouth = fn(); cs.append(cv); anchors.append((fa[:2], mouth))
    h = ["/* generated by tools/gen_art.py: do not edit */", "#ifndef WG_ART_H", "#define WG_ART_H", '#include <stdint.h>', "",
         "struct wg_img { uint8_t w, h; const uint8_t *d; };", "",
         "enum { SP_FOX, SP_HEDGEHOG, SP_OWL, NSPECIES };",
         "enum { FACE_NEUTRAL, FACE_HAPPY, FACE_SAD, FACE_SLEEP, FACE_EAT, FACE_BLINK, FACE_SULK, NFACES };",
         "enum { IC_APPLE, IC_BALL, IC_MOON, IC_DROP, IC_BAG, IC_HEART, IC_BOLT, IC_COIN, IC_ACORN, IC_MUSH, IC_JAR, IC_STAR, NICONS };", "",
         "extern const struct wg_img wg_body[NSPECIES], wg_egg, wg_face[NFACES], wg_mouth[NFACES], wg_outfit[3], wg_acc[3], wg_icon[NICONS];",
         "extern const uint32_t wg_pet_pal[NSPECIES][4][16], wg_item_pal[16];",
         "extern const int8_t wg_face_at[NSPECIES][2], wg_outfit_at[NSPECIES][3][2], wg_acc_at[NSPECIES][3][2];",
         "extern const uint8_t wg_face_mouth[NSPECIES];", "#endif", ""]
    c = ["/* generated by tools/gen_art.py: do not edit */", '#include "art.h"', ""]
    for i, cv in enumerate(cs): c.append(arr("body%d" % i, cv.pack()))
    c.append(arr("egg0", egg().pack()))
    fl = list(FACES)
    for i, k in enumerate(fl):
        fc, fm = face(k)
        c.append(arr("face%d" % i, fc.pack())); c.append(arr("mouth%d" % i, fm.pack()))
    for i, cv in enumerate(OUTFITS): c.append(arr("outfit%d" % i, cv.pack()))
    for i, cv in enumerate(ACCS): c.append(arr("acc%d" % i, cv.pack()))
    for i, (n, fn) in enumerate(ICONS): c.append(arr("icon%d" % i, fn().pack()))
    def imgs(name, lst):  # lst of (w,h,sym)
        return "const struct wg_img %s = {%d, %d, %s};\n" % (name, lst[0], lst[1], lst[2])
    c.append("const struct wg_img wg_body[NSPECIES] = {" + ", ".join("{32, 32, body%d}" % i for i in range(3)) + "};")
    c.append(imgs("wg_egg", (32, 32, "egg0")))
    c.append("const struct wg_img wg_face[NFACES] = {" + ", ".join("{24, 12, face%d}" % i for i in range(len(fl))) + "};")
    c.append("const struct wg_img wg_mouth[NFACES] = {" + ", ".join("{24, 12, mouth%d}" % i for i in range(len(fl))) + "};")
    c.append("const struct wg_img wg_outfit[3] = {" + ", ".join("{%d, %d, outfit%d}" % (o.w, o.h, i) for i, o in enumerate(OUTFITS)) + "};")
    c.append("const struct wg_img wg_acc[3] = {" + ", ".join("{%d, %d, acc%d}" % (o.w, o.h, i) for i, o in enumerate(ACCS)) + "};")
    c.append("const struct wg_img wg_icon[NICONS] = {" + ", ".join("{16, 16, icon%d}" % i for i in range(len(ICONS))) + "};")
    c.append("const uint32_t wg_pet_pal[NSPECIES][4][16] = {")
    for n in names:
        c.append("  {" + ", ".join("{" + ", ".join(c24(x) for x in p) + "}" for p in PETS[n]) + "},")
    c.append("};")
    c.append("const uint32_t wg_item_pal[16] = {" + ", ".join(c24(x) for x in ITEMPAL) + "};")
    c.append("const int8_t wg_face_at[NSPECIES][2] = {" + ", ".join("{%d, %d}" % a[0] for a in anchors) + "};")
    c.append("const uint8_t wg_face_mouth[NSPECIES] = {" + ", ".join("1" if a[1] else "0" for a in anchors) + "};")
    c.append("const int8_t wg_outfit_at[NSPECIES][3][2] = {" + ", ".join("{" + ", ".join("{%d, %d}" % p for p in row) + "}" for row in OUTFIT_AT) + "};")
    c.append("const int8_t wg_acc_at[NSPECIES][3][2] = {" + ", ".join("{" + ", ".join("{%d, %d}" % p for p in row) + "}" for row in ACC_AT) + "};")
    # title logo (tools/assets/logo-128.png, RGBA): 15 colours + clear, 4bpp
    from PIL import Image
    im = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", "logo-128.png")).convert("RGBA")
    lw, lh = im.size
    solid = Image.new("RGB", im.size); solid.paste(im.convert("RGB"), mask=im.split()[3].point(lambda a: 255 if a >= 128 else 0))
    q = solid.quantize(15, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    qp = q.getpalette()[:45]
    ld = Cv(lw, lh)
    for y in range(lh):
        for x in range(lw):
            ld.p[y][x] = q.getpixel((x, y)) + 1 if im.getpixel((x, y))[3] >= 128 else 0
    lpal = [(0, 0, 0)] + [tuple(qp[i * 3:i * 3 + 3]) for i in range(15)]
    c.append(arr("logo0", ld.pack()))
    c.append("const struct wg_img wg_logo = {%d, %d, logo0};" % (lw, lh))
    c.append("const uint32_t wg_logo_pal[16] = {" + ", ".join(c24(x) for x in lpal) + "};")
    h.insert(h.index("#endif"), "extern const struct wg_img wg_logo;\nextern const uint32_t wg_logo_pal[16];")
    open(os.path.join(outdir, "art.h"), "w").write("\n".join(h))
    open(os.path.join(outdir, "art.c"), "w").write("\n".join(c) + "\n")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
