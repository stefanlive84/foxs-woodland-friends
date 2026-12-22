#!/usr/bin/env python3
"""Generates templates.h (Pixel Studio, 10 chibi outline bases, 2 bits per pixel)
and ../fwf_tumble/fox.h (fallback fox for Leaf Tumble, 4 bits per pixel).
Original art: shapes are composed from ellipses/triangles/lines, outlined 1px.
Run: python3 gen_art.py   (needs Pillow, only to rasterise; also writes preview PNGs if given a dir)"""
import sys, os
from PIL import Image, ImageDraw

N = 32
SPECIES = ["fox", "hedgehog", "owl", "rabbit", "deer", "squirrel", "badger", "frog", "bear cub", "mouse"]

class Cv:
    def __init__(s):
        s.m = Image.new("L", (N, N), 0); s.d = ImageDraw.Draw(s.m)
        s.det = {}                     # (x,y) -> code, drawn after the outline
    def E(s, cx, cy, rx, ry): s.d.ellipse([cx - rx, cy - ry, cx + rx - 1, cy + ry - 1], fill=1)
    def T(s, *pts): s.d.polygon(list(pts), fill=1)
    def L(s, *pts): s.d.line(list(pts), fill=1, width=1)
    def put(s, x, y, code=1):
        if 0 <= x < N and 0 <= y < N: s.det[(x, y)] = code
    def ring(s, cx, cy, rx, ry, code=1):
        im = Image.new("L", (N, N), 0); dd = ImageDraw.Draw(im)
        dd.ellipse([cx - rx, cy - ry, cx + rx - 1, cy + ry - 1], outline=1)
        for y in range(N):
            for x in range(N):
                if im.getpixel((x, y)): s.put(x, y, code)
    def dline(s, a, b, code=1):
        im = Image.new("L", (N, N), 0); ImageDraw.Draw(im).line([a, b], fill=1)
        for y in range(N):
            for x in range(N):
                if im.getpixel((x, y)): s.put(x, y, code)
    def grid(s):
        """returns 32x32 of 0 empty / 1 outline / 2 dark / 3 pink / 4 inside(silhouette only)"""
        g = [[0] * N for _ in range(N)]
        for y in range(N):
            for x in range(N):
                if s.m.getpixel((x, y)):
                    edge = False
                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        xx, yy = x + dx, y + dy
                        if not (0 <= xx < N and 0 <= yy < N) or not s.m.getpixel((xx, yy)): edge = True
                    g[y][x] = 1 if edge else 4
        for (x, y), c in s.det.items():
            if g[y][x] in (1, 4): g[y][x] = c
        return g

def eyes(c, cy, dx=5, ey=None):
    ey = cy - 1 if ey is None else ey
    for sx in (16 - dx - 1, 16 + dx - 1):
        for yy in range(ey, ey + 3):
            for xx in (sx, sx + 1): c.put(xx, yy, 2)
    c.put(15, cy + 3, 3); c.put(16, cy + 3, 3)                 # nose
    c.put(16 - dx - 3, cy + 2, 3); c.put(16 + dx + 2, cy + 2, 3)   # blush

def make(sp):
    c = Cv()
    if sp == "fox":
        c.E(16, 15, 11, 9); c.E(16, 26, 7, 5); c.T((5, 11), (7, 1), (14, 7)); c.T((27, 11), (25, 1), (18, 7)); c.E(26, 26, 5, 5); c.T((29, 20), (31, 25), (28, 28))
        for p in ((8, 5), (8, 6), (24, 5), (24, 6)): c.put(*p, 3)
        eyes(c, 15)
    elif sp == "hedgehog":
        c.E(16, 16, 14, 11); c.E(16, 22, 9, 8); c.E(16, 29, 7, 3)
        pts = []
        import math
        for i in range(0, 15):
            a = math.pi * (1.05 + 0.9 * i / 14)
            r = 14 if i % 2 else 17
            pts.append((16 + r * math.cos(a), 15 + (r - 3) * math.sin(a) * 0.95))
        c.T(*pts, (16, 15))
        c.ring(16, 22, 9, 8); eyes(c, 22, 4)
    elif sp == "owl":
        c.E(16, 18, 11, 13); c.T((5, 9), (6, 1), (13, 6)); c.T((27, 9), (26, 1), (19, 6)); c.E(11, 30, 4, 2); c.E(21, 30, 4, 2)
        c.ring(11, 14, 5, 5); c.ring(21, 14, 5, 5)
        for sx in (10, 20):
            for yy in (13, 14): c.put(sx, yy, 2); c.put(sx + 1, yy, 2)
        c.put(15, 18, 3); c.put(16, 18, 3); c.put(15, 19, 3); c.put(16, 19, 3)
        c.dline((9, 25), (23, 25))
    elif sp == "rabbit":
        c.E(16, 19, 10, 8); c.E(16, 28, 6, 4); c.E(10, 7, 4, 8); c.E(22, 7, 4, 8)
        for y in range(4, 11):
            c.put(10, y, 3); c.put(22, y, 3)
        eyes(c, 19, 4)
    elif sp == "deer":
        c.E(16, 18, 9, 8); c.E(16, 28, 6, 4); c.E(5, 13, 4, 3); c.E(27, 13, 4, 3)
        c.L((11, 10), (9, 5), (6, 2)); c.L((9, 5), (11, 2)); c.L((21, 10), (23, 5), (26, 2)); c.L((23, 5), (21, 2))
        c.put(5, 13, 3); c.put(27, 13, 3)
        eyes(c, 18, 4)
    elif sp == "squirrel":
        c.E(15, 15, 9, 8); c.E(14, 26, 6, 5); c.E(25, 18, 6, 12); c.E(9, 7, 4, 4); c.E(21, 7, 4, 4)
        c.dline((25, 12), (27, 20)); c.dline((27, 20), (25, 27))
        c.put(9, 7, 3); c.put(21, 7, 3)
        eyes(c, 15, 4)
    elif sp == "badger":
        c.E(16, 16, 12, 9); c.E(16, 27, 8, 5); c.E(6, 8, 4, 4); c.E(26, 8, 4, 4)
        c.dline((13, 8), (13, 14)); c.dline((19, 8), (19, 14)); c.dline((14, 15), (14, 15))
        eyes(c, 17, 5)
    elif sp == "frog":
        c.E(16, 19, 14, 8); c.E(16, 28, 8, 3); c.E(7, 10, 5, 5); c.E(25, 10, 5, 5)
        for sx in (6, 24):
            for yy in (9, 10): c.put(sx, yy, 2); c.put(sx + 1, yy, 2)
        c.dline((7, 23), (12, 25)); c.dline((12, 25), (20, 25)); c.dline((20, 25), (25, 23))
        c.put(13, 19, 1); c.put(18, 19, 1)
        c.put(5, 21, 3); c.put(26, 21, 3)
    elif sp == "bear cub":
        c.E(16, 16, 10, 9); c.E(16, 27, 8, 5); c.E(8, 6, 5, 5); c.E(24, 6, 5, 5)
        c.ring(16, 20, 5, 4); c.put(8, 6, 3); c.put(24, 6, 3)
        eyes(c, 15, 5); c.put(15, 19, 2); c.put(16, 19, 2); c.put(15, 18, 2); c.put(16, 18, 2)
    elif sp == "mouse":
        c.E(16, 18, 9, 8); c.E(16, 28, 6, 4); c.E(7, 8, 6, 6); c.E(25, 8, 6, 6)
        c.L((22, 29), (27, 27), (30, 23), (30, 19))
        for p in ((7, 8), (7, 9), (25, 8), (25, 9), (8, 8), (24, 8)): c.put(*p, 3)
        eyes(c, 18, 4)
    return c.grid()

def emit_templates(path):
    out = ["/* generated by gen_art.py: 10 chibi outline bases, 2 bits per pixel, row-major,",
           "   pixel 0 in the low bits of each byte. 0 empty, 1 outline, 2 eye, 3 pink */",
           "static const uint8_t tpl_data[10][256] = {"]
    for sp in SPECIES:
        g = make(sp); b = []
        flat = [min(g[y][x], 3) if g[y][x] != 4 else 0 for y in range(N) for x in range(N)]
        for i in range(0, N * N, 4):
            b.append(flat[i] | flat[i + 1] << 2 | flat[i + 2] << 4 | flat[i + 3] << 6)
        out.append("    {" + ",".join(str(v) for v in b) + "},  /* " + sp + " */")
    out.append("};")
    out.append('static const char *const tpl_names[10] = {' + ",".join('"%s"' % s.title() for s in SPECIES) + "};")
    open(path, "w").write("\n".join(out) + "\n")

def rgbt(v): return ((v >> 16) & 255, (v >> 8) & 255, v & 255)
PAL = [0x5c2c1e, 0xee8a3c, 0xfff4e4, 0x3c9650, 0x2c3268, 0xf4a9b8, 0xffffff, 0x9a8a80,
       0xf0a060, 0xe2c29a, 0x8a5236, 0xbfdcf0, 0xe0605a, 0xf0cc60, 0x7cc56a, 0x8a5ac8]

def emit_fox(path):
    g = make("fox")
    px = [[15] * N for _ in range(N)]          # 15 = transparent in the fox sprite
    for y in range(N):
        for x in range(N):
            v = g[y][x]
            if v == 0: continue
            px[y][x] = {1: 0, 2: 4, 3: 5, 4: 1}[v]
    # cream muzzle/cheeks and belly, cream tail tip, dark ear tips are left orange
    for y in range(N):
        for x in range(N):
            if px[y][x] == 1:
                if y >= 17 and y <= 22 and 8 <= x <= 23 and ((x - 16) ** 2 / 49.0 + (y - 19.5) ** 2 / 9.0) < 1.0: px[y][x] = 2
                if y >= 24 and 11 <= x <= 20: px[y][x] = 2
                if x >= 28 and y >= 22: px[y][x] = 2
                if (y <= 9 and ((x < 16 and (x - 7) ** 2 + (y - 7) ** 2 <= 4) or (x >= 16 and (x - 25) ** 2 + (y - 7) ** 2 <= 4))): px[y][x] = 5
    for (x, y) in ((11, 14), (20, 14), (11, 15), (20, 15)): px[y][x] = 6        # eye shine
    flat = [px[y][x] for y in range(N) for x in range(N)]
    b = [flat[i] | flat[i + 1] << 4 for i in range(0, N * N, 2)]
    open(path, "w").write("/* generated by ../fwf_studio/gen_art.py: fallback fox, 4 bits per pixel (15 = clear) */\n"
                          "static const uint8_t fox_data[512] = {" + ",".join(str(v) for v in b) + "};\n")
    return px

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    emit_templates(os.path.join(here, "templates.h"))
    px = emit_fox(os.path.join(here, "..", "fwf_tumble", "fox.h"))
    if len(sys.argv) > 1:
        W = 4
        im = Image.new("RGB", (N * W * 5, N * W * 3), (255, 244, 228)); d = ImageDraw.Draw(im)
        for i, sp in enumerate(SPECIES):
            g = make(sp); ox, oy = (i % 5) * N * W, (i // 5) * N * W
            for y in range(N):
                for x in range(N):
                    col = {1: PAL[0], 2: PAL[4], 3: PAL[5]}.get(g[y][x] if g[y][x] != 4 else 0)
                    if col is not None: d.rectangle([ox + x * W, oy + y * W, ox + x * W + W - 1, oy + y * W + W - 1], fill=rgbt(col))
        oy = N * W * 2
        for y in range(N):
            for x in range(N):
                if px[y][x] != 15: d.rectangle([x * W, oy + y * W, x * W + W - 1, oy + y * W + W - 1], fill=rgbt(PAL[px[y][x]]))
        im.save(os.path.join(sys.argv[1], "templates_preview.png"))
