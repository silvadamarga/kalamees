#!/usr/bin/env python3
"""The maple (vaher), the fourth tree (Silver, Dec 18: "a separate wood, maple, needs woodcutting
20"; skis and the level 2 bow are made from it).

A winter maple: a short grey trunk that forks low into a few thick limbs, then a broad round
crown of fine twigs (wider than the birch), snow lying on the top of every limb, and a handful
of rust-red leaves and seed keys still hanging on, so it reads as a maple and not a bare birch.

Writes (art/png/):
  tree_maple.png  32 x 64, base centre (16, 63), like the other trees
  fall_maple.png  8 cells of 96 x 72, anchor (24, 66): anim.py's tree fall, fewer cells
Run: python3 art/scripts/maple.py   (preview /tmp/maple_preview.png)
"""
import math
import os
import random

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
PAL = {'K': '0b1020', 'B2': '1d2a4f', 'B1': '3b4f80', 'L': '8a88b4', 'S': 'c3d4ea', 'W': 'f4f8fd',
       'O': 'eba06a', 'M': '4a2f22', 'R': 'd9573a', 'Y': 'f2c46a'}
RGB = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for k, v in PAL.items()}


class Img:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.c = [[None] * w for _ in range(h)]

    def put(self, x, y, c, over=True):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h and (over or self.c[y][x] is None):
            self.c[y][x] = c

    def get(self, x, y):
        return self.c[y][x] if 0 <= x < self.w and 0 <= y < self.h else None

    def rgba(self):
        a = np.zeros((self.h, self.w, 4), np.uint8)
        for y in range(self.h):
            for x in range(self.w):
                if self.c[y][x]:
                    a[y, x, :3] = RGB[self.c[y][x]]; a[y, x, 3] = 255
        return a


def tree():
    im = Img(32, 64)
    rng = random.Random(20)
    limbs = []          # (x0, y0, x1, y1, width) drawn after the twigs, so they sit on top

    def branch(x, y, ang, length, width, depth):
        x1, y1 = x + math.cos(ang) * length, y - math.sin(ang) * length
        limbs.append((x, y, x1, y1, width))
        if depth == 0:
            return
        n = 2 if depth > 1 else 3
        for i in range(n):
            spread = (i - (n - 1) / 2) * (0.62 if depth > 1 else 0.5) + rng.uniform(-.12, .12)
            na = ang + spread
            # keep the crown round: the outer limbs bend outwards and stay shorter
            branch(x1, y1, na, length * rng.uniform(.62, .74), max(1, width - 1), depth - 1)

    # trunk 4 wide from the ground up to the fork at row 40
    for y in range(40, 64):
        for x in range(14, 18):
            c = 'L' if x == 14 else 'B1' if x == 17 else ('L' if (x + y // 3) % 4 == 0 else 'B1' if (y * 5 + x) % 7 == 0 else 'L')
            im.put(x, y, c)
        if y % 5 == 2:
            im.put(15 + (y // 5) % 2, y, 'B1')            # bark furrows
        im.put(13, y, 'K'); im.put(18, y, 'K')
    for x in (12, 19):                                     # root flare
        for y in (61, 62, 63):
            im.put(x, y, 'K')
    im.put(13, 60, 'K'); im.put(18, 60, 'K')
    # three main limbs from the fork, then forks of their own
    for ang, ln in ((math.radians(128), 12), (math.radians(90), 13), (math.radians(52), 12)):
        branch(16, 40, ang, ln, 3, 3)
    # twigs: a fine dark haze over the whole round crown first
    for _ in range(420):
        a = rng.random() * math.pi * 2
        r = rng.random() ** .5
        x, y = 16 + math.cos(a) * r * 15.5, 22 - math.sin(a) * r * 16
        if y > 34:
            continue
        im.put(x, y, 'M' if rng.random() < .7 else 'K', over=False)
    for x0, y0, x1, y1, w in sorted(limbs, key=lambda l: -l[4]):
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(n + 1):
            t = i / n
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            if w >= 3:
                im.put(x - 1, y, 'K'); im.put(x, y, 'L'); im.put(x + 1, y, 'B1')
            elif w == 2:
                im.put(x, y, 'L'); im.put(x + 1, y, 'K')
            else:
                im.put(x, y, 'K' if rng.random() < .5 else 'B1')
    # snow on top of the limbs: every limb pixel whose pixel above is empty, most of them
    snow = []
    for y in range(1, 44):
        for x in range(32):
            c = im.get(x, y)
            if c in ('L', 'B1', 'K') and im.get(x, y - 1) is None and rng.random() < .7:
                snow.append((x, y - 1))
    for x, y in snow:
        im.put(x, y, 'W' if (x + y) % 3 else 'S')
    # rust leaves and seed keys still hanging on
    for _ in range(16):
        a = rng.random() * math.pi; r = .55 + rng.random() * .45
        x, y = 16 + math.cos(a) * r * 14, 22 - math.sin(a) * r * 15
        im.put(x, y, 'R' if rng.random() < .6 else 'O')
        if rng.random() < .4:
            im.put(x + 1, y + 1, 'R')
    for x in range(9, 24):                                 # snow at the base, like the others
        im.put(x, 63, 'S')
    im.put(15, 63, 'K'); im.put(16, 63, 'K')
    return im.rgba()


def stump_check():
    pass


def fall(t):
    """anim.py's tree fall for this tree, in fewer cells to save flash (8 at 206 ms = the same
    1.65 s as the others' 15 at 110 ms): 6 tilt cells, the last two with snow bursting, 2 of a puff."""
    TREE_W, TREE_H, PVX, PVY = 96, 72, 24, 66
    big = Image.fromarray(t).resize((128, 256), Image.NEAREST)
    cells = []
    for ang in (3, 16, 40, 70, 92, 88):
        canvas = Image.new('RGBA', (TREE_W * 4, TREE_H * 4), (0, 0, 0, 0))
        lift = int(round(12 * math.sin(math.radians(min(ang, 90)))))
        canvas.paste(big, (PVX * 4 - 64, (PVY - lift) * 4 - 252), big)
        r = canvas.rotate(-ang, resample=Image.NEAREST, center=(PVX * 4, (PVY - lift) * 4))
        c = np.array(r)[1::4, 1::4].copy()
        if ang >= 86:
            k = len(cells)
            for i in range(14):
                x = PVX + 10 + (i * 37) % 54
                y = PVY - 2 - ((i * 13 + k * 3) % (5 + k))
                c[y, x] = RGB['W' if i % 2 else 'S'] + (255,)
        cells.append(c)
    for k in (0, 2):
        c = np.zeros((TREE_H, TREE_W, 4), np.uint8)
        for i in range(30 - k * 9):
            x = PVX + 6 + (i * 29 + k * 7) % 60
            y = PVY - 1 - (i * 7 + k * 5) % (4 + 2 * k)
            c[y, x] = RGB['W' if (i + k) % 3 else 'S'] + (255,)
        cells.append(c)
    return np.concatenate(cells, axis=1)


if __name__ == '__main__':
    t = tree()
    Image.fromarray(t, 'RGBA').save(os.path.join(PNG, 'tree_maple.png'))
    Image.fromarray(fall(t), 'RGBA').save(os.path.join(PNG, 'fall_maple.png'))
    # preview: the four trees side by side on snow, 4x
    bg = Image.new('RGB', (4 * 40, 72), RGB['B2'])
    for i, n in enumerate(('spruce', 'pine', 'birch', 'maple')):
        im = Image.open(os.path.join(PNG, 'tree_%s.png' % n)).convert('RGBA')
        bg.paste(im, (4 + i * 40, 4), im)
    for x in range(bg.width):
        for y in range(67, 72):
            bg.putpixel((x, y), RGB['S'])
    bg.resize((bg.width * 4, bg.height * 4), Image.NEAREST).save('/tmp/maple_preview.png')
    print('wrote tree_maple.png, fall_maple.png')
