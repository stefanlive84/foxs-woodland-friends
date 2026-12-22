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


# ---------------------------------------------------------------- species (chibi: head ~60% of the body)
# Pet palette (16): 1 soft outline, 2 main, 3 shade, 4 light, 5 iris dark, 6 accent (nose/blush/inner ear),
# 7 secondary (socks/spines/tail tip), 8 white highlight, 9 pupil, 10 iris light, 11 marking colour.
# Every builder returns (canvas, face_anchor_xy, has_mouth, geometry) for style 0 or 1.
def G(head_top, chin, eye_cy, body_top): return dict(head_top=head_top, chin=chin, eye_cy=eye_cy, body_top=body_top)

def fox(st):
    c = Cv(32, 32)
    if st == 0: c.ell(25, 24, 4.2, 5.8, 2); c.ell(25.5, 20.5, 3.2, 3, 4)     # long tail, pale tip
    else: c.ell(24.5, 27, 3.6, 3.6, 4)                                        # short fluffy tail
    c.ell(16, 26, 6.5, 4.6, 2); c.ell(16, 27, 4, 3.2, 4)
    c.ell(11.5, 30, 2.6, 1.6, 7); c.ell(20.5, 30, 2.6, 1.6, 7)
    c.tri((4, 12), (5.5, 0), (14, 5.5), 2); c.tri((28, 12), (26.5, 0), (18, 5.5), 2)
    c.tri((7, 9), (7.4, 3.2), (11.5, 6.4), 6); c.tri((25, 9), (24.6, 3.2), (20.5, 6.4), 6)
    c.ell(16, 13.5, 12.2, 10, 2)
    c.tri((2.5, 17), (8, 17.5), (6, 22.5), 4); c.tri((29.5, 17), (24, 17.5), (26, 22.5), 4)
    c.ell(16, 20.6, 7.5, 3.4, 4)
    c.shade(2, 3); c.rect(15, 19, 16, 19, 6)
    c.outline(); return c, (4, 12), True, G(3, 23, 15, 23)

def hedgehog(st):
    c = Cv(32, 32)
    c.ell(16, 16, 12.2, 11.5, 7)
    for i in range(17):
        a = math.radians(-205 + i * 14.5)
        bx, by = 16 + 11 * math.cos(a), 16 + 10.5 * math.sin(a)
        tx, ty = 16 + 14.3 * math.cos(a), 16 + 13.8 * math.sin(a)
        if st == 0:
            n = (-math.sin(a) * 1.8, math.cos(a) * 1.8)
            c.tri((bx - n[0], by - n[1]), (bx + n[0], by + n[1]), (tx, ty), 7)
        else:
            c.ell((bx + tx) / 2, (by + ty) / 2, 2.4, 2.4, 7)
    for y in range(32):
        for x in range(32):
            if c.get(x, y) == 7 and (x + 2 * y) % 5 == 0: c.put(x, y, 3)
    c.ell(16, 27, 6.8, 4, 2); c.ell(16, 27.5, 4, 3, 4)
    c.ell(11.5, 30.5, 2.6, 1.4, 6); c.ell(20.5, 30.5, 2.6, 1.4, 6)
    c.ell(7.5, 8.8, 2.8, 2.8, 2); c.ell(24.5, 8.8, 2.8, 2.8, 2); c.ell(7.5, 9.2, 1.5, 1.5, 6); c.ell(24.5, 9.2, 1.5, 1.5, 6)
    c.ell(16, 15.5, 11, 9.5, 4)
    c.ell(16, 22, 4.5, 3, 4); c.rect(15, 19, 16, 19, 1)
    c.shade(2, 3); c.outline(); return c, (4, 13), True, G(6, 24, 16, 24)

def owl(st):
    c = Cv(32, 32)
    c.ell(16, 16, 13, 12.4, 2)
    c.ell(16, 25, 9.5, 5.8, 2)
    if st == 0:
        c.tri((4, 10), (4.5, 0.5), (12, 4.5), 2); c.tri((28, 10), (27.5, 0.5), (20, 4.5), 2)
        c.tri((6.5, 7.5), (6.8, 3), (10, 5), 7); c.tri((25.5, 7.5), (25.2, 3), (22, 5), 7)
    c.ell(16, 26, 6, 4.2, 4)
    for k in (-1, 0, 1):
        c.put(16 + k * 3 - 1, 25, 3); c.put(16 + k * 3, 26, 3); c.put(16 + k * 3 + 1, 25, 3)
    c.ell(3.8, 23, 2.6, 5, 3); c.ell(28.2, 23, 2.6, 5, 3)
    c.ell(10, 16, 6.4, 7, 3); c.ell(22, 16, 6.4, 7, 3)
    c.ell(10, 16, 5.6, 6.2, 4); c.ell(22, 16, 5.6, 6.2, 4)
    c.tri((14.4, 19.2), (17.6, 19.2), (16, 22.8), 6)
    c.ell(12, 30.4, 2.6, 1.2, 6); c.ell(20, 30.4, 2.6, 1.2, 6)
    c.shade(2, 3); c.outline(); return c, (4, 12), False, G(4, 22, 15, 22)

def rabbit(st):
    c = Cv(32, 32)
    c.ell(16, 27, 6.2, 4.2, 2); c.ell(16, 27.5, 3.8, 3, 4); c.ell(24.5, 28, 2.6, 2.6, 4)   # body, belly, puff tail
    c.ell(11.5, 30.4, 2.8, 1.5, 4); c.ell(20.5, 30.4, 2.8, 1.5, 4)
    if st == 0:                                                                            # ears up
        c.ell(9.5, 6, 3.3, 7, 2); c.ell(22.5, 6, 3.3, 7, 2); c.ell(9.5, 6.5, 1.5, 5, 6); c.ell(22.5, 6.5, 1.5, 5, 6)
    else:                                                                                  # lop ears
        c.ell(4.5, 15, 3.2, 7, 2); c.ell(27.5, 15, 3.2, 7, 2); c.ell(4.5, 15.5, 1.4, 5, 6); c.ell(27.5, 15.5, 1.4, 5, 6)
    c.ell(16, 15, 11.8, 9.6, 2)
    c.ell(16, 21.5, 6, 3.2, 4)
    c.shade(2, 3); c.rect(15, 20, 16, 20, 6)
    c.outline(); return c, (4, 13), True, G(6, 24, 16.5, 24)

def deer(st):
    c = Cv(32, 32)
    c.ell(16, 27, 6.2, 4.2, 2); c.ell(16, 27.6, 3.8, 3, 4); c.ell(24, 26, 2, 2.4, 4)
    c.ell(11.5, 30.4, 2.6, 1.5, 7); c.ell(20.5, 30.4, 2.6, 1.5, 7)
    c.ell(4.5, 9.5, 4.8, 2.4, 2); c.ell(27.5, 9.5, 4.8, 2.4, 2); c.ell(5, 9.6, 3, 1.2, 6); c.ell(27, 9.6, 3, 1.2, 6)
    if st == 0:
        for sx in (-1, 1):
            x0 = 16 + sx * 7
            c.rect(int(x0 - 1 + (0 if sx > 0 else 0)), 2, int(x0), 8, 7)
            c.rect(int(x0 + sx * 3 - (1 if sx < 0 else 0)), 1, int(x0 + sx * 3 + (0 if sx < 0 else 1)), 4, 7)
            c.put(int(x0 + sx * 2), 4, 7); c.put(int(x0 + sx * 2), 5, 7)
    c.ell(16, 14.5, 11.6, 9.8, 2)
    c.ell(16, 21.5, 6.5, 3.3, 4)
    for (x, y) in ((8, 7), (11, 5), (21, 5), (24, 7), (16, 4)):     # fawn dots
        c.put(x, y, 4)
    c.shade(2, 3); c.rect(15, 20, 16, 20, 1)
    c.outline(); return c, (4, 13), True, G(5, 24, 16.5, 24)

def squirrel(st):
    c = Cv(32, 32)
    if st == 0:
        c.ell(25.5, 18, 5.2, 11, 2); c.ell(25.5, 12, 4.2, 5, 4)          # big tail up
    else:
        c.ell(24, 26, 6.6, 4.4, 2); c.ell(28, 21, 3.4, 4, 2); c.ell(28.4, 19.5, 2.4, 2.6, 4)   # curled tail
    c.ell(16, 26.6, 6.2, 4.4, 2); c.ell(16, 27.2, 3.8, 3.2, 4)
    c.ell(11.5, 30.4, 2.8, 1.5, 7); c.ell(20.5, 30.4, 2.8, 1.5, 7)
    c.tri((6, 8), (6.5, 1), (12, 5.5), 2); c.tri((26, 8), (25.5, 1), (20, 5.5), 2)
    c.tri((7.5, 6.5), (7.5, 3), (10.5, 5), 7); c.tri((24.5, 6.5), (24.5, 3), (21.5, 5), 7)
    c.ell(16, 14, 11.6, 9.6, 2)
    c.ell(16, 20.8, 6.8, 3.4, 4)
    c.shade(2, 3); c.rect(15, 19, 16, 19, 1); c.rect(15, 21, 16, 21, 4)
    c.outline(); return c, (4, 12), True, G(4, 23, 15.5, 23)

def badger(st):
    c = Cv(32, 32)
    c.ell(16, 27, 6.8, 4.4, 2); c.ell(16, 27.4, 4, 3, 4)
    c.ell(11.5, 30.4, 2.8, 1.5, 7); c.ell(20.5, 30.4, 2.8, 1.5, 7)
    if st == 0: c.ell(5.5, 7, 3.4, 3.4, 2); c.ell(26.5, 7, 3.4, 3.4, 2); c.ell(5.5, 7.4, 1.8, 1.8, 6); c.ell(26.5, 7.4, 1.8, 1.8, 6)
    else: c.tri((4, 10), (5, 1.5), (11, 6), 2); c.tri((28, 10), (27, 1.5), (21, 6), 2)
    c.ell(16, 14, 12.2, 9.6, 2)
    c.ell(16, 15, 3.8, 9.4, 4)                                      # white blaze
    c.ell(7.4, 14, 3, 7.6, 7); c.ell(24.6, 14, 3, 7.6, 7)           # dark eye stripes
    c.ell(16, 21, 7, 3.3, 4)
    c.shade(2, 3); c.rect(15, 19, 16, 19, 1)
    c.outline(); return c, (4, 12), True, G(4, 23, 15.5, 23)

def frog(st):
    c = Cv(32, 32)
    c.ell(16, 27, 7, 4.4, 2); c.ell(16, 27.6, 4.6, 3.2, 4)
    c.ell(8.5, 29.8, 4.2, 1.8, 2); c.ell(23.5, 29.8, 4.2, 1.8, 2)
    if st == 0:
        c.ell(7.5, 7, 4.6, 4.2, 2); c.ell(24.5, 7, 4.6, 4.2, 2); c.ell(7.5, 7.6, 2.6, 2.4, 4); c.ell(24.5, 7.6, 2.6, 2.4, 4)
    c.ell(16, 15, 13.4, 8.6, 2)
    c.ell(16, 20.4, 9, 3.4, 4)
    c.rect(11, 20, 20, 20, 6)
    c.shade(2, 3); c.outline(); return c, (4, 12), True, G(7 if st == 0 else 6, 23, 15.5, 23)

def bear(st):
    c = Cv(32, 32)
    c.ell(16, 27, 7, 4.6, 2); c.ell(16, 27.4, 4.2, 3.2, 4)
    c.ell(11, 30.4, 3, 1.5, 7); c.ell(21, 30.4, 3, 1.5, 7)
    r = 4 if st == 0 else 2.8
    c.ell(6.5, 6.5, r, r, 2); c.ell(25.5, 6.5, r, r, 2); c.ell(6.5, 6.7, r - 1.4, r - 1.4, 6); c.ell(25.5, 6.7, r - 1.4, r - 1.4, 6)
    c.ell(16, 14, 12.2, 10, 2)
    c.ell(16, 20.6, 6.4, 3.8, 4)
    c.shade(2, 3); c.rect(15, 18, 16, 18, 1)
    c.outline(); return c, (4, 12), True, G(4, 24, 15.5, 24)

def mouse(st):
    c = Cv(32, 32)
    pts = [(21, 29), (26, 29.5), (29.5, 26), (29.5, 21), (27.5, 18)]       # thin curly tail
    for a, b in zip(pts, pts[1:]):
        for t in range(0, 11):
            x, y = a[0] + (b[0] - a[0]) * t / 10, a[1] + (b[1] - a[1]) * t / 10
            c.ell(x, y, 1.1, 1.1, 6)
    c.ell(16, 27, 6, 4.2, 2); c.ell(16, 27.6, 3.6, 3, 4)
    c.ell(11.5, 30.4, 2.6, 1.4, 6); c.ell(20.5, 30.4, 2.6, 1.4, 6)
    r = 5.6 if st == 0 else 4
    c.ell(6.2, 7.5, r, r, 2); c.ell(25.8, 7.5, r, r, 2); c.ell(6.2, 7.8, r - 1.8, r - 1.8, 6); c.ell(25.8, 7.8, r - 1.8, r - 1.8, 6)
    c.ell(16, 15, 11.4, 9.4, 2)
    c.ell(16, 21.4, 5.4, 3, 4)
    c.shade(2, 3); c.rect(15, 20, 16, 20, 6)
    c.outline(); return c, (4, 13), True, G(6, 24, 16.5, 24)

SPECIES = [("fox", fox, "Fox", "Bold and curious", "Tail", ("Long", "Fluffy")),
           ("hedgehog", hedgehog, "Hedgehog", "Shy and sweet", "Spines", ("Spiky", "Fluffy")),
           ("owl", owl, "Owl", "Wise night owl", "Ears", ("Tufts", "Round")),
           ("rabbit", rabbit, "Rabbit", "Quick and cuddly", "Ears", ("Up", "Lop")),
           ("deer", deer, "Deer", "Gentle and graceful", "Head", ("Antlers", "Fawn")),
           ("squirrel", squirrel, "Squirrel", "Busy acorn hoarder", "Tail", ("Big", "Curl")),
           ("badger", badger, "Badger", "Calm and clever", "Ears", ("Round", "Pointy")),
           ("frog", frog, "Frog", "Splashy and cheerful", "Head", ("Bumps", "Smooth")),
           ("bear", bear, "Bear cub", "Sleepy and sweet", "Ears", ("Round", "Small")),
           ("mouse", mouse, "Mouse", "Tiny and brave", "Ears", ("Big", "Small"))]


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


# ---------------------------------------------------------------- palettes: main, light, accent, second
CREAM = rgb("#fff4e4")
def P(main, light=None, accent="#f4a3a0", second=None):
    m = rgb(main)
    return (m, rgb(light) if light else mix(m, CREAM, .8), rgb(accent), rgb(second) if second else mul(m, .55))
PALS = {
 "fox": [P("#f0a060", "#fff1dc", "#f7a8a0", "#8a5236"), P("#b9cbe0", "#f7fbff", "#f4b3c6", "#6a7a96"),
         P("#c7765a", "#f8dfc8", "#f09a8c", "#5e3428"), P("#f0cc60", "#fff8d8", "#f6aa86", "#9a6a30"),
         P("#e8794a"), P("#d9d4cc"), P("#8a8f9a", None, "#f4a9b8"), P("#f4a8b8", None, "#f48aa0")],
 "hedgehog": [P("#e2c29a", "#fbefdc", "#f4a9a0", "#8a6240"), P("#d4cec6", "#f7f3ee", "#f2b0bc", "#6e6a76"),
              P("#e8a678", "#fbe3cc", "#f4a096", "#9a4e38"), P("#d2b0c8", "#f9ecf4", "#f4a3b6", "#7a5472"),
              P("#c9b08a"), P("#a8c0a0"), P("#b8d0e0"), P("#e8cc7a")],
 "owl": [P("#b98a60", "#f6e6cc", "#f2a850", "#6a4630"), P("#a6aeb8", "#f4f6f8", "#eab25a", "#566070"),
         P("#efdfba", "#fffbf2", "#f0983e", "#a07c58"), P("#cf7a52", "#f9dfc0", "#f6c04c", "#703a28"),
         P("#8a7aa8", None, "#f0b060"), P("#6a9a8a", None, "#f0b060"), P("#e8c0c8", None, "#f09a50"), P("#4a5068", None, "#f0b848")],
 "rabbit": [P("#f4efe8", "#ffffff", "#f6aab8", "#b8aaa0"), P("#c9b8a0"), P("#e8c8a8"), P("#8a8a94", None, "#f4a9b8"),
            P("#f6c8d4"), P("#b89070"), P("#d0d8e8"), P("#7a6a5a")],
 "deer": [P("#c98a5a", "#fbeed8", "#f4a090", "#7a4a2a"), P("#a8744a"), P("#e0b080"), P("#8a6a50"),
          P("#d8c0a0"), P("#b87a68"), P("#9aa08a"), P("#e8d4b8")],
 "squirrel": [P("#d9803c", "#fdeccd", "#f4a090", "#8a4a20"), P("#a8744a"), P("#8a8f9a"), P("#e0a060"),
              P("#c85a38"), P("#b8a088"), P("#e8c890"), P("#6a5040")],
 "badger": [P("#8a8f9a", "#fafafa", "#f4a9b8", "#3a3a44"), P("#a8946e", "#faf3e4", "#f4a9a0", "#4a3a2a"),
            P("#6a7890", "#f4f6fa", "#f4a9b8", "#2e3648"), P("#b8a89a", "#fffaf2", "#f4a9a0", "#5a4a42"),
            P("#8a7a6a"), P("#9a8aa8"), P("#7a9a88"), P("#c8c0b8")],
 "frog": [P("#7cc56a", "#f4f8d8", "#f49ab0", "#3c7a4a"), P("#5ab8a0"), P("#a8d86a"), P("#4a9a6a"),
          P("#98c8e0"), P("#d8c860"), P("#c88aa8"), P("#7a9a58")],
 "bear": [P("#a8744a", "#f1d9b8", "#f4a090", "#5a3a22"), P("#e8e0d4", "#fffaf2", "#f4a9b8", "#9a8a7a"),
          P("#6a5a52", "#e8d8c8", "#f4a090", "#3a2e2a"), P("#d9a860"), P("#c89a8a"), P("#8a8aa0"), P("#e0c8a8"), P("#b8704a")],
 "mouse": [P("#c8c4c0", "#fbf7f2", "#f4a9b8", "#7a7680"), P("#e8d4c0"), P("#b8946e"), P("#f4e8e4", None, "#f49ab0"),
           P("#a8a0b8"), P("#d8b8a8"), P("#8a8a8a"), P("#e8b8c0")],
}
EYES = ["#8a5a30", "#5a86d0", "#3f9a86", "#8a5ac8", "#d8982c"]
ITEMPAL = [(0, 0, 0), (90, 58, 44), rgb("#e0605a"), rgb("#a8403c"), rgb("#7cb85c"), rgb("#4e8a42"),
           rgb("#6a98d8"), rgb("#4468a8"), rgb("#f6b4c8"), rgb("#f6d870"), rgb("#a07040"),
           rgb("#d09c68"), rgb("#fff6e8"), rgb("#b4d8f0"), rgb("#e0b448"), rgb("#8a7a6a")]
OUT = (90, 58, 44)


# ---------------------------------------------------------------- wearables (item palette; anchored per species)
def tunic():
    c = Cv(14, 9); c.ell(7, 4.5, 6.5, 4, 4); c.rect(1, 5, 12, 5, 10)
    c.rect(6, 5, 7, 5, 9); c.rect(6, 2, 7, 3, 9); c.ell(7, 1, 3, 1.2, 5); c.shade(4, 5); c.outline(); return c
def overalls():
    c = Cv(14, 10); c.ell(7, 6, 6.5, 4, 6); c.rect(2, 0, 3, 3, 6); c.rect(10, 0, 11, 3, 6)
    c.rect(5, 5, 8, 7, 13); c.put(2, 3, 9); c.put(11, 3, 9)
    c.shade(6, 7); c.outline(); return c
def scarf():
    c = Cv(20, 7); c.ell(10, 2.8, 9.4, 2.6, 2); c.rect(13, 4, 16, 6, 2); c.rect(13, 6, 16, 6, 3)
    for x in range(2, 18, 3): c.put(x, 2, 3)
    c.shade(2, 3); c.outline(); return c
def bandana():
    c = Cv(15, 10); c.tri((0, 0), (14, 0), (7, 8.5), 6); c.rect(0, 0, 14, 1, 7)
    for (x, y) in ((4, 3), (9, 3), (6, 5), (7, 3)): c.put(x, y, 12)
    c.outline(); return c
def bell():
    c = Cv(12, 11); c.ell(6, 1.8, 5.6, 1.6, 2); c.ell(6, 6.6, 3.2, 3.2, 14); c.put(5, 5, 12); c.rect(5, 8, 6, 8, 1)
    c.outline(); return c
def bowtie():
    c = Cv(14, 7); c.tri((0, 0), (6, 3.5), (0, 7), 8); c.tri((14, 0), (8, 3.5), (14, 7), 8)
    c.rect(5, 2, 8, 5, 2); c.put(6, 3, 12); c.outline(); return c
def flowers():
    c = Cv(24, 9)
    for k in range(6):
        cx = 2.6 + k * 3.8; cy = 5.2 - 3.2 * math.sin(math.pi * k / 5)
        col = (8, 12, 9)[k % 3]
        for a in range(5):
            t = math.radians(-90 + a * 72); c.ell(cx + 1.3 * math.cos(t), cy + 1.3 * math.sin(t), 1.15, 1.15, col)
        c.put(int(cx), int(cy), 14 if col != 9 else 2)
    for k in range(5):
        c.put(int(4.5 + k * 3.8), int(6.5 - 3.2 * math.sin(math.pi * (k + .5) / 5)) + 1, 4)
    c.outline(); return c
def acornhat():
    c = Cv(16, 8); c.ell(8, 6, 7.5, 3.4, 10); c.rect(0, 6, 15, 7, 0)
    c.rect(7, 0, 8, 2, 10); c.ell(8, 3.6, 5.5, 1.5, 11)
    for x in range(1, 15):
        for y in range(3, 7):
            if (x + y) % 3 == 0 and c.get(x, y) == 10: c.put(x, y, 11)
    c.rect(8, 0, 11, 1, 4); c.outline(); return c
def bow():
    c = Cv(13, 9); c.ell(3.6, 4.5, 3.6, 3.2, 8); c.ell(9.4, 4.5, 3.6, 3.2, 8); c.ell(6.5, 4.5, 1.7, 1.7, 2)
    c.put(2, 3, 12); c.put(10, 3, 12); c.outline(); return c
def beret():
    c = Cv(20, 9); c.ell(10, 5.5, 9.2, 3.4, 7); c.rect(0, 7, 19, 8, 0); c.ell(10, 4.6, 7, 1.6, 6)
    c.rect(9, 0, 10, 2, 7); c.put(6, 4, 12); c.outline(); return c
def phones():
    c = Cv(28, 16)
    for deg in range(180, 361, 3):
        t = math.radians(deg); x, y = 14 + 12.2 * math.cos(t), 12 + 11 * math.sin(t)
        c.ell(x, y, 1.1, 1.1, 7)
    c.ell(2.6, 11, 2.7, 4, 2); c.ell(25.4, 11, 2.7, 4, 2); c.ell(2.2, 11, 1.2, 2.4, 3); c.ell(25.8, 11, 1.2, 2.4, 3)
    c.outline(); return c
def glasses():
    c = Cv(24, 9)
    for cx in (6, 18):
        c.ell(cx, 4.5, 5.2, 4.4, 14); c.ell(cx, 4.5, 4.0, 3.2, 0)
    c.rect(11, 3, 12, 3, 14); c.put(0, 3, 14); c.put(23, 3, 14); c.put(1, 2, 14); c.put(22, 2, 14)
    return c
def heartshades():
    c = Cv(24, 10)
    for cx in (6, 18):
        c.ell(cx - 2.3, 3, 2.7, 2.7, 8); c.ell(cx + 2.3, 3, 2.7, 2.7, 8); c.tri((cx - 5, 3.8), (cx + 5, 3.8), (cx, 9), 8)
        c.put(int(cx - 3), 2, 12)
    c.rect(11, 2, 12, 2, 1); c.outline(); return c
def bag():
    c = Cv(12, 12)
    for t in range(0, 9): c.rect(t, t * 5 // 8, t + 1, t * 5 // 8 + 1, 10)
    c.ell(8, 8.5, 3.6, 3.2, 11); c.rect(5, 6, 10, 7, 10); c.put(8, 8, 9); c.outline(); return c
def umbrella():
    c = Cv(22, 30)
    c.ell(11, 5, 10.5, 4.2, 4); c.rect(0, 6, 21, 9, 0); c.rect(11, 1, 11, 8, 5)
    c.rect(16, 8, 17, 28, 10); c.put(15, 28, 10); c.put(14, 28, 10)
    c.shade(4, 5); c.outline(); return c
def wand():
    c = Cv(10, 18); c.rect(4, 7, 5, 16, 10); c.rect(4, 14, 5, 16, 11)
    pts = [(5 + (4 if k % 2 == 0 else 1.8) * math.cos(math.radians(-90 + k * 36)),
            4.5 + (4 if k % 2 == 0 else 1.8) * math.sin(math.radians(-90 + k * 36))) for k in range(10)]
    for k in range(10): c.tri((5, 4.5), pts[k], pts[(k + 1) % 10], 9)
    c.outline(); return c

def star(c, cx, cy, ro, ri, col):
    pts = [(cx + (ro if k % 2 == 0 else ri) * math.cos(math.radians(-90 + k * 36)),
            cy + (ro if k % 2 == 0 else ri) * math.sin(math.radians(-90 + k * 36))) for k in range(10)]
    for k in range(10): c.tri((cx, cy), pts[k], pts[(k + 1) % 10], col)

def jumper():
    c = Cv(14, 9); c.ell(7, 4.5, 6.5, 4, 13); c.rect(0, 2, 13, 2, 6); c.rect(0, 5, 13, 5, 6)
    c.rect(3, 0, 10, 0, 12); c.shade(13, 7); c.outline(); return c
def dress():
    c = Cv(16, 11); c.ell(8, 3, 5, 3, 8); c.tri((3, 4), (13, 4), (15, 10), 8); c.tri((3, 4), (15, 10), (1, 10), 8)
    c.rect(4, 4, 11, 4, 2); c.put(8, 4, 12)
    for (x, y) in ((4, 8), (8, 7), (11, 9), (6, 9)): c.put(x, y, 12)
    c.outline(); return c
def raincoat():
    c = Cv(14, 10); c.ell(7, 5, 6.5, 4.5, 9); c.rect(2, 0, 11, 1, 14)
    for y in (3, 5, 7): c.put(7, y, 10)
    c.shade(9, 14); c.outline(); return c
def leafcollar():
    c = Cv(18, 7)
    for k in range(6):
        cx = 2.5 + k * 2.6; cy = 2.5 + 1.2 * math.sin(math.pi * k / 5)
        c.ell(cx, cy, 2.0, 1.5, 4 if k % 2 == 0 else 5)
    c.outline(); return c
def crown():
    c = Cv(14, 9); c.rect(1, 4, 12, 8, 14); c.tri((1, 4), (3, 0), (5, 4), 14); c.tri((5, 4), (7, 0), (9, 4), 14)
    c.tri((9, 4), (11, 0), (13, 4), 14); c.put(3, 6, 6); c.put(6, 6, 2); c.put(9, 6, 8); c.rect(1, 7, 12, 7, 9)
    c.outline(); return c
def bobble():
    c = Cv(18, 11); c.ell(9, 7, 8.5, 4, 2); c.rect(0, 8, 17, 10, 12)
    for x in range(1, 17, 2): c.put(x, 9, 13)
    c.ell(9, 2.2, 2.6, 2.6, 12); c.outline(); return c
def mushhat():
    c = Cv(20, 10); c.ell(10, 6, 9.5, 4.2, 2); c.rect(0, 7, 19, 9, 0)
    for (x, y) in ((5, 4), (10, 2), (15, 4), (8, 6)): c.put(x, y, 12); c.put(x + 1, y, 12)
    c.shade(2, 3); c.outline(); return c
def roundshades():
    c = Cv(24, 9)
    for cx in (6, 18):
        c.ell(cx, 4.5, 5.2, 4.2, 1); c.ell(cx, 4.5, 4.2, 3.2, 7); c.put(int(cx) - 2, 3, 13)
    c.rect(11, 3, 12, 3, 1); c.put(0, 3, 1); c.put(23, 3, 1)
    return c
def starshades():
    c = Cv(24, 11)
    for cx in (6, 18): star(c, cx, 5.4, 5.6, 2.6, 9)
    c.rect(11, 4, 12, 4, 14); c.outline(); return c
def balloon():
    c = Cv(10, 26); c.ell(5, 5, 4.4, 5, 2); c.put(3, 3, 12); c.tri((4, 9.5), (6, 9.5), (5, 11.5), 3)
    for y in range(12, 26): c.put(5 + (1 if (y // 3) % 2 else 0), y, 1)
    c.outline(); return c
def pennant():
    c = Cv(12, 20); c.rect(1, 0, 1, 19, 10); c.tri((2, 1), (11, 4.5), (2, 8), 9); c.put(4, 4, 2); c.outline(); return c

def bunting():
    c = Cv(124, 14)
    cols = (2, 9, 6, 8, 4)
    for x in range(124):
        y = int(1 + 2.5 * math.sin(math.pi * x / 123))
        c.put(x, y, 1)
    for k in range(10):
        cx = 7 + k * 11.4; ys = int(2 + 2.5 * math.sin(math.pi * cx / 123))
        c.tri((cx - 4, ys), (cx + 4, ys), (cx, ys + 8), cols[k % 5])
    return c
def fairy():
    c = Cv(124, 12)
    for x in range(124): c.put(x, int(1 + 3 * math.sin(math.pi * x / 123)), 1)
    cols = (9, 8, 13, 2)
    for k in range(11):
        cx = 6 + k * 11; cy = 2 + 3 * math.sin(math.pi * cx / 123)
        c.ell(cx, cy + 3, 2.2, 2.6, cols[k % 4]); c.put(int(cx) - 1, int(cy) + 2, 12)
    return c
def starmobile():
    c = Cv(34, 38); c.rect(2, 0, 31, 0, 10)
    for (x, ln, r, col) in ((4, 10, 4.2, 9), (17, 22, 5.4, 12), (29, 15, 3.6, 8)):
        for y in range(1, ln): c.put(x, y, 1)
        star(c, x, ln + r, r, r * .45, col)
    c.outline(); return c
def lantern():
    c = Cv(18, 28); c.rect(8, 0, 9, 5, 1); c.ell(9, 15, 8, 8.4, 2); c.rect(5, 6, 12, 7, 10); c.rect(5, 22, 12, 23, 10)
    for x in (5, 9, 13): c.rect(x, 8, x, 21, 3)
    c.ell(7, 11, 1.4, 2.4, 9); c.rect(8, 24, 9, 27, 9); c.outline(); return c
def moonsign():
    c = Cv(26, 26); c.rect(5, 0, 6, 4, 1); c.rect(19, 0, 20, 4, 1); c.ell(13, 15, 12, 9.6, 10)
    c.ell(13, 15, 10.4, 8, 11); c.ell(12, 15, 5.4, 5.4, 9); c.ell(15, 13.6, 4.6, 4.6, 11)
    star(c, 19, 11, 2.6, 1.2, 12); c.outline(); return c
def rug():
    c = Cv(56, 12); c.ell(28, 6, 27.4, 5.4, 2); c.ell(28, 6, 23, 4.4, 12); c.ell(28, 6, 19.5, 3.6, 8)
    for x in range(6, 51, 5): c.put(x, 6, 2)
    c.outline(); return c
def stool():
    c = Cv(22, 22); c.ell(11, 15, 4.6, 6.6, 12); c.ell(11, 8, 10.4, 6.4, 2); c.rect(0, 9, 21, 11, 0)
    c.ell(11, 11.4, 7, 1.4, 12); c.rect(6, 12, 16, 14, 12)
    for (x, y) in ((5, 5), (11, 3), (16, 6)): c.ell(x, y, 1.4, 1.4, 12)
    c.shade(2, 3); c.outline(); return c
def plant():
    c = Cv(18, 30)
    c.ell(9, 10, 3, 8, 4); c.ell(4, 14, 2.4, 6, 5); c.ell(14, 14, 2.4, 6, 4); c.ell(9, 3, 2, 2, 8)
    c.rect(3, 20, 14, 28, 10); c.rect(2, 18, 15, 20, 11); c.rect(3, 26, 14, 28, 3)
    c.shade(4, 5); c.outline(); return c
def bench():
    c = Cv(36, 18); c.rect(2, 3, 33, 11, 11); c.ell(2, 7, 2.2, 4.6, 10); c.ell(33, 7, 2.2, 4.6, 10)
    c.rect(4, 12, 7, 16, 10); c.rect(28, 12, 31, 16, 10); c.rect(2, 3, 33, 4, 10)
    for x in (10, 18, 25): c.put(x, 7, 10); c.put(x + 1, 7, 10)
    c.outline(); return c
def teatable():
    c = Cv(26, 22); c.ell(13, 8, 12, 3.4, 11); c.rect(11, 9, 14, 18, 10); c.ell(13, 19, 7, 2.4, 10)
    c.ell(9, 4.4, 3.4, 2.8, 13); c.rect(6, 1, 8, 1, 13); c.put(12, 3, 13); c.put(13, 2, 13)
    c.ell(18, 5.6, 2, 1.6, 12); c.outline(); return c



# ---- island-only wearables (ids/slots/names come from ../island_items.h)
def tiara():
    c = Cv(14, 7); c.rect(1, 4, 12, 6, 14); c.tri((1, 4), (3, 0), (5, 4), 14); c.tri((5, 4), (7, 0), (9, 4), 14); c.tri((9, 4), (11, 0), (13, 4), 14)
    c.put(3, 5, 13); c.put(7, 5, 13); c.put(10, 5, 13); c.put(7, 2, 13); c.outline(); return c
def mossycape():
    c = Cv(18, 10); c.ell(9, 5, 8.6, 4.6, 5); c.rect(0, 0, 17, 1, 4)
    for (x, y) in ((3, 4), (7, 6), (12, 4), (14, 7), (5, 8)): c.put(x, y, 4)
    c.rect(8, 1, 9, 2, 14); c.shade(5, 4); c.outline(); return c
def acornpend():
    c = Cv(10, 10)
    for x, y in ((0, 0), (1, 1), (2, 2), (7, 2), (8, 1), (9, 0)): c.put(x, y, 14)
    c.ell(5, 7, 2.6, 2.8, 14); c.ell(5, 5, 3.4, 1.8, 10); c.put(4, 7, 12); c.outline(); return c
def rainbowscarf():
    c = Cv(16, 8); c.ell(8, 3.5, 7.6, 3.4, 2)
    c.rect(0, 2, 15, 2, 9); c.rect(0, 3, 15, 3, 4); c.rect(0, 4, 15, 4, 6)
    c.rect(11, 5, 13, 7, 2); c.rect(11, 6, 13, 6, 9); c.rect(11, 7, 13, 7, 6); c.outline(); return c
def starbow():
    c = Cv(14, 9); c.tri((0, 1), (6, 4.5), (0, 8), 6); c.tri((14, 1), (8, 4.5), (14, 8), 6)
    c.shade(6, 7); star(c, 7, 4.5, 3, 1.4, 9); c.outline(); return c
def mushcap():
    c = Cv(20, 10); c.ell(10, 6, 9.6, 4.4, 11); c.rect(0, 7, 19, 9, 0)
    for (x, y) in ((5, 4), (10, 2), (15, 4), (8, 6)): c.put(x, y, 12); c.put(x + 1, y, 12)
    c.shade(11, 10); c.outline(); return c
def shellneck():
    c = Cv(16, 7)
    for k in range(7):
        x = 1 + k * 2; y = int(1 + 3 * math.sin(math.pi * k / 6))
        c.put(x, y, 12); c.put(x + 1, y, 8) if k % 2 else c.put(x, y + 1, 8)
    c.outline(); return c
def lantern2():
    c = Cv(12, 18); c.rect(5, 7, 6, 17, 10); c.ell(6, 4, 4.4, 4.4, 9); c.ell(6, 4, 2.4, 2.4, 12)
    c.put(3, 10, 9); c.put(9, 12, 9); c.rect(3, 0, 8, 0, 1) if False else None
    c.outline(); return c
def stonecrown():
    c = Cv(14, 8); c.rect(1, 4, 12, 7, 15); c.tri((1, 4), (3, 0), (5, 4), 15); c.tri((5, 4), (7, 1), (9, 4), 15)
    c.tri((9, 4), (11, 0), (13, 4), 15); c.put(4, 6, 12); c.put(8, 5, 12); c.put(11, 6, 12); c.rect(1, 7, 12, 7, 10); c.outline(); return c
def leafcloak():
    c = Cv(18, 11)
    for k, col in enumerate((2, 9, 3, 14, 2, 9)):
        c.ell(2.5 + k * 2.6, 3 + (k % 2) * 3, 2.4, 3.6, col)
    c.rect(2, 0, 15, 1, 10); c.outline(); return c
def moonglasses():
    c = Cv(24, 10)
    for cx in (6, 18):
        c.ell(cx, 5, 5.2, 4.4, 14); c.ell(cx, 5, 4.0, 3.2, 7); c.ell(cx + 1.2, 4.4, 2.4, 2.4, 0)
        c.ell(cx - 1, 5, 2.4, 2.6, 9) if False else None
    c.rect(11, 4, 12, 4, 14); c.outline(); return c
def seagoggles():
    c = Cv(24, 10)
    for cx in (6, 18):
        c.ell(cx, 5, 5.2, 4.4, 10); c.ell(cx, 5, 4.0, 3.2, 13); c.put(int(cx) - 2, 3, 12)
    c.rect(11, 4, 12, 4, 10); c.put(0, 4, 10); c.put(23, 4, 10); c.outline(); return c
def crystalstaff():
    c = Cv(10, 22); c.rect(4, 8, 5, 21, 10); c.tri((5, 0), (9, 5), (5, 10), 13); c.tri((5, 0), (1, 5), (5, 10), 12)
    c.put(6, 4, 12); c.outline(); return c
def wreath():
    c = Cv(18, 7); c.ell(9, 3.5, 8.6, 3, 4); c.ell(9, 4.5, 6.4, 1.6, 0)
    for (x, y, col) in ((2, 3, 8), (6, 1, 9), (11, 1, 12), (15, 3, 8), (9, 0, 2)): c.put(x, y, col); c.put(x + 1, y, col)
    c.outline(); return c
def wings():
    c = Cv(28, 14)
    c.ell(5, 5, 4.6, 3.2, 13); c.ell(6, 10, 3.6, 2.4, 13); c.ell(23, 5, 4.6, 3.2, 13); c.ell(22, 10, 3.6, 2.4, 13)
    for (x, y) in ((4, 4), (22, 4), (5, 9), (21, 9)): c.put(x, y, 12)
    c.rect(4, 6, 6, 6, 6); c.rect(21, 6, 23, 6, 6); c.outline(); return c
def auroracape():
    c = Cv(18, 12); c.ell(9, 6, 8.6, 5.4, 6); c.rect(0, 0, 17, 1, 6)
    c.ell(9, 8, 6.4, 3.4, 8); c.rect(0, 9, 17, 11, 0)
    c.rect(3, 4, 14, 5, 7); c.shade(6, 7)
    for (x, y) in ((4, 3), (10, 2), (14, 5), (7, 7)): c.put(x, y, 12)
    c.outline(); return c

# ---- pride flags (held, free): own 16-colour palette each; 12x8 cloth + 2 px stick, 2-frame wave
RB = ["#e40303", "#ff8c00", "#ffed00", "#008026", "#004dff", "#750787"]
FLAGS = [  # (art name, shown name, [(colour, weight)], special)
    ("rainbow", "Rainbow Pride", [(c, 1) for c in RB], None),
    ("progress", "Progress Pride", [(c, 1) for c in RB], "chevron"),
    ("trans", "Transgender", [("#5bcefa", 1), ("#f5a9b8", 1), ("#ffffff", 1), ("#f5a9b8", 1), ("#5bcefa", 1)], None),
    ("bi", "Bisexual", [("#d60270", 2), ("#9b4f96", 1), ("#0038a8", 2)], None),
    ("lesbian", "Lesbian", [("#d52d00", 1), ("#ff9a56", 1), ("#ffffff", 1), ("#d362a4", 1), ("#a30262", 1)], None),
    ("pan", "Pansexual", [("#ff218c", 1), ("#ffd800", 1), ("#21b1ff", 1)], None),
    ("nonbinary", "Non-binary", [("#fcf434", 1), ("#ffffff", 1), ("#9c59d1", 1), ("#2c2c2c", 1)], None),
    ("ace", "Asexual", [("#000000", 1), ("#a3a3a3", 1), ("#ffffff", 1), ("#800080", 1)], None),
    ("aro", "Aromantic", [("#3da542", 1), ("#a7d379", 1), ("#ffffff", 1), ("#a9a9a9", 1), ("#000000", 1)], None),
    ("genderfluid", "Genderfluid", [("#ff75a2", 1), ("#ffffff", 1), ("#be18d6", 1), ("#000000", 1), ("#333ebd", 1)], None),
    ("agender", "Agender", [("#000000", 1), ("#bcc4c7", 1), ("#ffffff", 1), ("#b7f684", 1), ("#ffffff", 1), ("#bcc4c7", 1), ("#000000", 1)], None),
    ("intersex", "Intersex", [("#ffd800", 1)], "ring"),
]
CHEV = ["#000000", "#784f17", "#5bcefa", "#f5a9b8", "#ffffff"]   # outermost to innermost
FW, FH = 12, 8
FLAG_PAL = []

def flag_cloth(i):
    """the 12x8 cloth as a grid of (colour string); returns list of rows"""
    nm, _, stripes, special = FLAGS[i]
    tot = sum(w for _, w in stripes)
    rows = []
    for r in range(FH):
        t = (r + 0.5) * tot / FH; acc = 0; col = stripes[-1][0]
        for c, w in stripes:
            acc += w
            if t < acc: col = c; break
        rows.append([col] * FW)
    if special == "chevron":
        for r in range(FH):
            for x in range(FW):
                u = 6.2 - (x + abs(r - 3.5) * 0.8)    # depth into the arrow, 1.2 px per colour
                if u > 0 and int(u / 1.2) <= 4: rows[r][x] = CHEV[int(u / 1.2)]
    if special == "ring":
        for r in range(FH):
            for x in range(FW):
                d = math.hypot(x + .5 - 6, r + .5 - 4)
                if 2.0 < d <= 3.5: rows[r][x] = "#7a00ac"
    return rows

def flag_cv(i, frame):
    rows = flag_cloth(i)
    cols = []
    for r in rows:
        for c in r:
            if c not in cols: cols.append(c)
    assert len(cols) <= 13, (FLAGS[i][0], len(cols))
    pal = [(0, 0, 0), OUT] + [rgb(c) for c in cols]
    pal += [(0, 0, 0)] * (15 - len(pal)) + [rgb("#c08850")]
    ix = {c: n + 2 for n, c in enumerate(cols)}
    cl = Cv(16, 12)
    for x in range(FW):
        ph = x if frame == 0 else x + 4
        off = 1 if (ph % 8) in (3, 4, 5, 6) else 0          # gentle travelling wave
        for r in range(FH): cl.put(1 + x, 1 + r + off, ix[rows[r][x]])
    cl.outline(1)
    c = Cv(16, 22)
    for y in range(12):
        for x in range(16): c.put(x, y, cl.get(x, y))
    c.rect(14, 0, 15, 21, 15)
    return c, pal

def _mk_flag(i, frame):
    def f():
        cv, pal = flag_cv(i, frame)
        if frame == 0: FLAG_PAL.append(pal)
        return cv
    return f

# (art name, slot, factory) in global order: the first 16 keep their numbers (old saves)
# slots: 0 outfit, 1 neck, 2 head, 3 face, 4 held, 5 room hanging, 6 room floor
ITEMS = [("tunic", 0, tunic), ("overalls", 0, overalls),
         ("scarf", 1, scarf), ("bandana", 1, bandana), ("bell", 1, bell), ("bowtie", 1, bowtie),
         ("flowers", 2, flowers), ("acornhat", 2, acornhat), ("bow", 2, bow), ("beret", 2, beret), ("phones", 2, phones),
         ("glasses", 3, glasses), ("heartshades", 3, heartshades),
         ("bag", 4, bag), ("umbrella", 4, umbrella), ("wand", 4, wand),
         ("jumper", 0, jumper), ("dress", 0, dress), ("raincoat", 0, raincoat), ("leafcollar", 1, leafcollar),
         ("crown", 2, crown), ("bobble", 2, bobble), ("mushhat", 2, mushhat),
         ("roundshades", 3, roundshades), ("starshades", 3, starshades), ("balloon", 4, balloon), ("pennant", 4, pennant),
         ("bunting", 5, bunting), ("fairy", 5, fairy), ("starmobile", 5, starmobile), ("lantern", 5, lantern), ("moonsign", 5, moonsign),
         ("rug", 6, rug), ("stool", 6, stool), ("plant", 6, plant), ("bench", 6, bench), ("teatable", 6, teatable)]
ITEMS += [("flag_" + f[0], 4, _mk_flag(k, 0)) for k, f in enumerate(FLAGS)]
import re as _re
_ISLE = _re.findall(r'X\((\d+),\s*(\d),\s*"([^"]+)"', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "island_items.h")).read().split("#define ISLE_LIST")[1])
_ISLEFN = [tiara, mossycape, acornpend, rainbowscarf, starbow, mushcap, shellneck, lantern2, stonecrown, leafcloak,
           moonglasses, seagoggles, crystalstaff, wreath, wings, auroracape]
assert len(_ISLE) == 16 and len(ITEMS) == 49
ITEMS += [("isle_%d" % int(i), int(sl), _ISLEFN[int(i)]) for i, sl, _n in _ISLE]
ROOM_AT = {"bunting": (2, 22), "fairy": (2, 22), "starmobile": (90, 22), "lantern": (104, 22), "moonsign": (98, 22),
           "rug": (36, 93), "stool": (6, 80), "plant": (104, 72), "bench": (4, 86), "teatable": (98, 80)}

def item_anchor(name, w, h, g):
    cx = 16 - w // 2
    ht, ch, ey, bt = g["head_top"], g["chin"], g["eye_cy"], g["body_top"]
    t = {"tunic": (cx, bt), "overalls": (cx, bt), "jumper": (cx, bt), "dress": (cx, bt - 1), "raincoat": (cx, bt - 1),
         "scarf": (cx, ch - 1), "bandana": (cx, ch - 2), "bell": (cx, ch - 1), "bowtie": (cx, ch), "leafcollar": (cx, ch - 1),
         "flowers": (cx, ht - 3), "acornhat": (cx, ht - 5), "bow": (18, ht - 4), "beret": (7, ht - 4), "phones": (cx, ht - 1),
         "crown": (cx, ht - 5), "bobble": (cx, ht - 7), "mushhat": (cx, ht - 6),
         "glasses": (4, int(round(ey - 4.5))), "heartshades": (4, int(round(ey - 4.5))),
         "roundshades": (4, int(round(ey - 4.5))), "starshades": (4, int(round(ey - 5))),
         "bag": (10, bt), "isle_0": (cx, ht - 4), "isle_1": (cx, bt - 1), "isle_2": (cx, ch - 1), "isle_3": (cx, ch - 1), "isle_4": (18, ht - 4), "isle_5": (cx, ht - 6), "isle_6": (cx, ch - 1), "isle_7": (21, 14), "isle_8": (cx, ht - 5), "isle_9": (cx, bt - 1), "isle_10": (4, int(round(ey - 5))), "isle_11": (4, int(round(ey - 5))), "isle_12": (21, 10), "isle_13": (cx, ht - 3), "isle_14": (2, bt - 4), "isle_15": (cx, bt - 1), **{"flag_" + f[0]: (16, 17) for f in FLAGS}, "umbrella": (10, 0), "wand": (23, 13), "balloon": (22, 0), "pennant": (23, 10)}.get(name, (0, 0))
    x, y = t
    if name.startswith("flag_"): return x, y        # the stick may run off the bottom of the 32x32
    return max(-8, min(32 - 1, x)), max(0, min(32 - h, y))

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
def ic_note():
    c = Cv(16, 16); c.ell(5.5, 11.5, 3.4, 2.8, 14); c.rect(8, 2, 9, 11, 14); c.tri((9, 2), (14, 4), (9, 7), 14); c.put(4, 10, 12); c.outline(); return c
def ic_back():
    c = Cv(16, 16); c.tri((11, 2), (11, 14), (3, 8), 9); c.outline(); return c
def ic_lock():
    c = Cv(16, 16); c.ell(8, 5.4, 3.6, 3.8, 15); c.ell(8, 6, 2.0, 2.4, 0); c.rect(3, 7, 12, 14, 14); c.rect(3, 7, 12, 8, 9)
    c.put(8, 10, 10); c.put(8, 11, 10); c.outline(); return c
def ic_cup():
    c = Cv(16, 16); c.rect(4, 2, 11, 7, 9); c.ell(8, 7, 4, 3.6, 9); c.rect(7, 9, 8, 11, 9); c.rect(4, 12, 11, 14, 14)
    c.rect(1, 3, 2, 5, 9); c.rect(13, 3, 14, 5, 9); c.put(6, 4, 12); c.outline(); return c
def ic_tool():
    c = Cv(16, 16)
    for t in range(0, 9): c.rect(3 + t, 12 - t, 4 + t, 13 - t, 15)
    c.ell(11, 5, 3.6, 3.6, 13); c.ell(12, 4, 1.6, 1.6, 0); c.outline(); return c
def ic_map():
    c = Cv(16, 16); c.ell(8, 8, 7, 7, 12); c.ell(8, 8, 5.6, 5.6, 6)
    c.tri((8, 2.5), (6.4, 8), (9.6, 8), 2); c.tri((8, 13.5), (6.4, 8), (9.6, 8), 12); c.put(8, 8, 9); c.outline(); return c
ICONS = [("apple", ic_apple), ("ball", ic_ball), ("moon", ic_moon), ("drop", ic_drop), ("bag", ic_bag),
         ("heart", ic_heart), ("bolt", ic_bolt), ("coin", ic_coin), ("acorn", ic_acorn), ("mush", ic_mush),
         ("jar", ic_jar), ("star", ic_star), ("note", ic_note), ("back", ic_back), ("lock", ic_lock), ("cup", ic_cup), ("tool", ic_tool), ("map", ic_map)]


# ---------------------------------------------------------------- output
def arr(name, data, typ="uint8_t", per=16, const="const "):
    s = "static %s%s %s[%d] = {\n" % (const, typ, name, len(data))
    for i in range(0, len(data), per): s += "    " + ", ".join("0x%02x" % v for v in data[i:i + per]) + ",\n"
    return s + "};\n"
def c24(c): return "0x%02x%02x%02x" % c
def q(s): return '"%s"' % s

def main(outdir):
    ns = len(SPECIES)
    h = ["/* generated by tools/gen_art.py: do not edit */", "#ifndef WG_ART_H", "#define WG_ART_H", '#include <stdint.h>', "",
         "struct wg_img { uint8_t w, h; const uint8_t *d; };", "",
         "enum { " + ", ".join("SP_" + s[0].upper() for s in SPECIES) + ", NSPECIES };",
         "enum { FACE_NEUTRAL, FACE_HAPPY, FACE_SAD, FACE_SLEEP, FACE_EAT, FACE_BLINK, FACE_SULK, NFACES };",
         "enum { IC_APPLE, IC_BALL, IC_MOON, IC_DROP, IC_BAG, IC_HEART, IC_BOLT, IC_COIN, IC_ACORN, IC_MUSH, IC_JAR, IC_STAR, IC_NOTE, IC_BACK, IC_LOCK, IC_CUP, IC_TOOL, IC_MAP, NICONS };",
         "enum { " + ", ".join("IT_" + n.upper() for n, _, _ in ITEMS) + ", N_ITEMS };",
         "#define N_FLAGS %d" % len(FLAGS), "#define IT_FLAG0 IT_FLAG_RAINBOW",
         "extern const struct wg_img wg_flag_b[N_FLAGS]; extern const uint32_t wg_flag_pal[N_FLAGS][16]; extern const char *const wg_flag_name[N_FLAGS];",
         "#define N_PALETTES 8", "#define N_EYES 5", "",
         "extern const struct wg_img wg_body[NSPECIES][2], wg_egg, wg_face[NFACES], wg_mouth[NFACES], wg_item[N_ITEMS], wg_icon[NICONS], wg_logo;",
         "extern const uint32_t wg_pal4[NSPECIES][N_PALETTES][4], wg_eye[N_EYES], wg_item_pal[16], wg_logo_pal[16];",
         "extern const int8_t wg_face_at[NSPECIES][2], wg_item_at[NSPECIES][N_ITEMS][2];",
         "extern const uint8_t wg_face_mouth[NSPECIES], wg_item_slot[N_ITEMS], wg_room_at[N_ITEMS][2];",
         "extern const char *const wg_sp_name[NSPECIES], *const wg_sp_desc[NSPECIES], *const wg_sp_style[NSPECIES], *const wg_sp_style_name[NSPECIES][2];",
         ]
    c = ["/* generated by tools/gen_art.py: do not edit */", '#include "art.h"', ""]
    anchors, geoms, mouths = [], [], []
    for si, (nm, fn, *_r) in enumerate(SPECIES):
        for st in (0, 1):
            cv, fa, mouth, g = fn(st)
            c.append(arr("body%d_%d" % (si, st), cv.pack()))
            if st == 0: anchors.append(fa); geoms.append(g); mouths.append(mouth)
    c.append(arr("egg0", egg().pack()))
    fl = ["neutral", "happy", "sad", "sleep", "eat", "blink", "sulk"]
    for i, k in enumerate(fl):
        fc, fm = face(k)
        c.append(arr("face%d" % i, fc.pack())); c.append(arr("mouth%d" % i, fm.pack()))
    items = []
    for i, (n, slot, fn) in enumerate(ITEMS):
        cv = fn(); items.append(cv); c.append(arr("item%d" % i, cv.pack()))
    fb = []
    for k in range(len(FLAGS)):
        cv, _p = flag_cv(k, 1); fb.append(cv); c.append(arr("flagb%d" % k, cv.pack()))
    for i, (n, fn) in enumerate(ICONS): c.append(arr("icon%d" % i, fn().pack()))
    c.append("const struct wg_img wg_body[NSPECIES][2] = {" + ", ".join("{{32, 32, body%d_0}, {32, 32, body%d_1}}" % (i, i) for i in range(ns)) + "};")
    c.append("const struct wg_img wg_egg = {32, 32, egg0};")
    c.append("const struct wg_img wg_face[NFACES] = {" + ", ".join("{24, 12, face%d}" % i for i in range(len(fl))) + "};")
    c.append("const struct wg_img wg_mouth[NFACES] = {" + ", ".join("{24, 12, mouth%d}" % i for i in range(len(fl))) + "};")
    c.append("const struct wg_img wg_item[N_ITEMS] = {" + ", ".join("{%d, %d, item%d}" % (o.w, o.h, i) for i, o in enumerate(items)) + "};")
    c.append("const struct wg_img wg_flag_b[N_FLAGS] = {" + ", ".join("{16, 22, flagb%d}" % k for k in range(len(FLAGS))) + "};")
    c.append("const uint32_t wg_flag_pal[N_FLAGS][16] = {" + ",\n  ".join("{" + ", ".join(c24(x) for x in p) + "}" for p in FLAG_PAL) + "};")
    c.append("const char *const wg_flag_name[N_FLAGS] = {" + ", ".join(q(f[1]) for f in FLAGS) + "};")
    c.append("const struct wg_img wg_icon[NICONS] = {" + ", ".join("{16, 16, icon%d}" % i for i in range(len(ICONS))) + "};")
    c.append("const uint8_t wg_item_slot[N_ITEMS] = {" + ", ".join(str(s) for _, s, _ in ITEMS) + "};")
    c.append("const uint32_t wg_pal4[NSPECIES][N_PALETTES][4] = {")
    for sp in SPECIES:
        pl = PALS[sp[0]]
        assert len(pl) == 8, sp[0]
        c.append("  {" + ", ".join("{" + ", ".join(c24(x) for x in p) + "}" for p in pl) + "},")
    c.append("};")
    c.append("const uint32_t wg_eye[N_EYES] = {" + ", ".join("0x" + e[1:] for e in EYES) + "};")
    c.append("const uint32_t wg_item_pal[16] = {" + ", ".join(c24(x) for x in ITEMPAL) + "};")
    c.append("const int8_t wg_face_at[NSPECIES][2] = {" + ", ".join("{%d, %d}" % a for a in anchors) + "};")
    c.append("const uint8_t wg_face_mouth[NSPECIES] = {" + ", ".join("1" if m else "0" for m in mouths) + "};")
    rows = []
    for si in range(ns):
        rows.append("{" + ", ".join("{%d, %d}" % item_anchor(n, items[i].w, items[i].h, geoms[si]) for i, (n, _, _) in enumerate(ITEMS)) + "}")
    c.append("const int8_t wg_item_at[NSPECIES][N_ITEMS][2] = {\n  " + ",\n  ".join(rows) + "};")
    c.append("const uint8_t wg_room_at[N_ITEMS][2] = {" + ", ".join("{%d, %d}" % ROOM_AT.get(n, (0, 0)) for n, _, _ in ITEMS) + "};")
    c.append("const char *const wg_sp_name[NSPECIES] = {" + ", ".join(q(s[2]) for s in SPECIES) + "};")
    c.append("const char *const wg_sp_desc[NSPECIES] = {" + ", ".join(q(s[3]) for s in SPECIES) + "};")
    c.append("const char *const wg_sp_style[NSPECIES] = {" + ", ".join(q(s[4]) for s in SPECIES) + "};")
    c.append("const char *const wg_sp_style_name[NSPECIES][2] = {" + ", ".join("{%s, %s}" % (q(s[5][0]), q(s[5][1])) for s in SPECIES) + "};")
    # title logo (tools/assets/logo-128.png, RGBA): 15 colours + clear, 4bpp
    from PIL import Image
    im = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "assets", "logo-128.png")).convert("RGBA")
    lw, lh = im.size
    solid = Image.new("RGB", im.size); solid.paste(im.convert("RGB"), mask=im.split()[3].point(lambda a: 255 if a >= 128 else 0))
    qi = solid.quantize(15, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    qp = qi.getpalette()[:45]
    ld = Cv(lw, lh)
    for y in range(lh):
        for x in range(lw):
            ld.p[y][x] = qi.getpixel((x, y)) + 1 if im.getpixel((x, y))[3] >= 128 else 0
    lpal = [(0, 0, 0)] + [tuple(qp[i * 3:i * 3 + 3]) for i in range(15)]
    c.append(arr("logo0", ld.pack()))
    c.append("const struct wg_img wg_logo = {%d, %d, logo0};" % (lw, lh))
    c.append("const uint32_t wg_logo_pal[16] = {" + ", ".join(c24(x) for x in lpal) + "};")
    open(os.path.join(outdir, "art.h"), "w").write("\n".join(h) + "\n#endif\n")
    open(os.path.join(outdir, "art.c"), "w").write("\n".join(c) + "\n")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
