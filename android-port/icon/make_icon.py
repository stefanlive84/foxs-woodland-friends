#!/usr/bin/env python3
"""App icon from the game's own fox: sample the 128x160 screen out of an emulator
screenshot, cut the fox out (flood-fill the sky from the edges) and put it on a
rounded cream tile. make_icon.py SCREENSHOT.png OUT_RES_DIR"""
import sys
from PIL import Image, ImageDraw
shot, res = sys.argv[1], sys.argv[2]
im = Image.open(shot).convert('RGB')
W, H = im.size
# same maths as host.c layout() for portrait (window = full screenshot)
s = min(W * 0.94 / 128, H * 0.60 / 160)
sw = int(128 * s); x0 = (W - sw) // 2
# find the LCD top: first row under the status area that is not the bezel colour
y0 = None
for y in range(0, H // 3):
    if im.getpixel((W // 2, y)) not in ((0x3b, 0x2a, 0x1e), (0x24, 0x19, 0x12), (0, 0, 0)):
        y0 = y; break
fb = Image.new('RGB', (128, 160))
for y in range(160):
    for x in range(128):
        fb.putpixel((x, y), im.getpixel((int(x0 + (x + .5) * s), int(y0 + (y + .5) * s))))
box = (36, 21, 92, 70)                       # the fox on the "Make it yours" screen
fox = fb.crop(box).convert('RGBA')
w, h = fox.size
px = fox.load()
OUT = (0x6b, 0x45, 0x2a)
def is_outline(c): return abs(c[0] - OUT[0]) + abs(c[1] - OUT[1]) + abs(c[2] - OUT[2]) < 60
seen, stack = set(), [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
while stack:
    x, y = stack.pop()
    if (x, y) in seen or not (0 <= x < w and 0 <= y < h): continue
    seen.add((x, y))
    c = px[x, y]
    if c[0] - c[2] >= 25 and c[0] >= c[1] - 10: continue   # fox colours are warm; sky, trees, grass and greys are not
    px[x, y] = (0, 0, 0, 0)
    stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
bb = fox.getbbox(); fox = fox.crop(bb)
fox.save(res + '/../../../../../icon/fox-sprite.png')
sizes = {'mdpi': 48, 'hdpi': 72, 'xhdpi': 96, 'xxhdpi': 144, 'xxxhdpi': 192}
for name, n in list(sizes.items()) + [('play', 512)]:
    big = n * 4
    tile = Image.new('RGBA', (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(tile)
    d.rounded_rectangle((0, 0, big - 1, big - 1), radius=big // 5, fill=(0xf6, 0xe7, 0xc8, 255))
    d.rounded_rectangle((0, int(big * .70), big - 1, big - 1), radius=big // 5, fill=(0x5f, 0xa8, 0x4f, 255))
    d.rectangle((0, int(big * .70), big - 1, int(big * .80)), fill=(0x5f, 0xa8, 0x4f, 255))
    k = int(big * .78) // max(fox.size)
    f = fox.resize((fox.size[0] * k, fox.size[1] * k), Image.NEAREST)
    tile.alpha_composite(f, ((big - f.size[0]) // 2, int(big * .90) - f.size[1]))
    out = tile.resize((n, n), Image.LANCZOS)
    if name == 'play':
        out.save(res + '/../../../../../icon/icon-512.png')
    else:
        out.save('%s/mipmap-%s/ic_launcher.png' % (res, name))
print('fox', fox.size, 'lcd y0', y0, 'scale', round(s, 2))
