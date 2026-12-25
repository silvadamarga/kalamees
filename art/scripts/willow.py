#!/usr/bin/env python3
"""The old willow by the bog's warm pools, its bark is fibre for cord (Dec 25). A thick leaning trunk that forks low,
a broad crown and long withies hanging down to the grass; the bog has no snow, so it still has its narrow leaves.
willow.png  2 of 60 x 64, side by side: whole, and with the bark stripped off the trunk. Anchor (30, 63)
Run: python3 art/scripts/willow.py"""
import math, os, random
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
HEX = {'K': '0b1020', 'M': '4a2f22', 'O': 'eba06a', 'Y': 'f2c46a', 'L': '8a88b4', 'g': '2f421c', 'G': '6f8a3a'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}
W, H = 60, 64


def trunk_mid(y):                                  # leans a little to the right on its way up
    u = (63 - y) / 30
    return 29 + 3 * u * u


def draw(stripped):
    rng = random.Random(7)
    a = np.zeros((H, W, 4), np.uint8)

    def put(x, y, c):
        x, y = round(x), round(y)
        if 0 <= x < W and 0 <= y < H:
            a[y, x] = C[c]

    def dome(x):                                   # the crown's top edge
        d = (x - 31) / 28
        return 3 + 17 * (1 - math.sqrt(max(0, 1 - d * d))) + (1 if x % 5 == 0 else 0)

    def withy(x0, y0, y1, dark):                   # a hanging twig: narrow leaves in light and shade, a yellow tip now and then
        sway, ph = rng.uniform(.4, 1.2), rng.uniform(0, 6)
        out = (x0 - 31) / 28
        for y in range(int(y0), int(y1) + 1):
            u = (y - y0) / max(1, y1 - y0)
            x = x0 + out * 2 * u + math.sin(ph + y * .22) * sway * u
            put(x, y, 'g' if dark or (y + int(ph)) % 4 == 0 else 'G')
        if not dark and rng.random() < .45:
            put(x, y1, 'Y')

    # the back of the crown: dark, with gaps for the sky
    for x in range(4, 58):
        if rng.random() < .62:
            withy(x, dome(x) + 2, 33 + rng.randint(0, 12) + abs(x - 31) * .2, True)
    # limbs, three from the fork
    for x1, y1, w in ((14, 15, 3), (30, 9, 3), (47, 14, 3), (22, 10, 2), (40, 9, 2)):
        for i in range(61):
            u = i / 60
            x, y = 32 + (x1 - 32) * u ** .8, 36 + (y1 - 36) * u
            ww = max(1, round(w * (1 - u * .6)))
            for k in range(-1, ww + 1):
                put(x + k, y, 'K' if k in (-1, ww) else 'M')
            if i % 7 < 3:
                put(x, y, 'O' if i % 14 < 3 else 'L')
    # trunk: thick, furrowed bark, roots spread at the foot
    for y in range(33, 64):
        m = trunk_mid(y)
        half = 3.6 + max(0, y - 56) * .55 + max(0, 37 - y) * .4
        l, r = round(m - half), round(m + half)
        for x in range(l, r + 1):
            k = (x - l) / max(1, r - l)
            bare = stripped and 40 + (x * 5) % 4 <= y <= 57 + (x * 7) % 4   # torn at both ends
            if x in (l, r):
                c = 'K'
            elif bare:
                c = 'M' if k > .84 else 'O' if k > .55 or (x * 3 + y) % 11 == 0 else 'Y'
            else:
                f = (x * 2 + round(math.sin(y * .5) * 1.4)) % 5
                c = 'K' if f == 0 and y % 7 else 'L' if k < .35 and (x + y) % 3 else 'M'
            put(x, y, c)
    if stripped:                                   # a strip of bark still hanging, another in the grass
        for i in range(9):
            x = 26 - 4 * math.sin(i / 8 * 1.9)
            put(x, 42 + i, 'M'); put(x - 1, 42 + i, 'K')
        for x in range(38, 46):
            put(x, 62 + (x % 4 == 0), 'M')
    # the front of the crown: a leafy cap, then curtains that part around the trunk
    for x in range(3, 59):
        t = dome(x)
        for y in range(int(t), int(t) + 7):
            if rng.random() < .8 - (y - t) * .07:
                put(x, y, 'G' if (x + y) % 3 or y < t + 2 else 'g')
        if rng.random() < .3:
            put(x, t, 'Y')
    for x in range(3, 59):
        side = abs(x - 31)
        if x % 3 == 1 or (side > 17 and x % 3 == 2):
            low = 24 + rng.randint(0, 7) if side < 9 else 40 + rng.randint(0, 9) + (side - 9) * .35
            withy(x, dome(x) + 3, min(low, 57), False)
    for x in range(20, 41):                        # grass at the foot
        if a[63, x, 3] == 0 or x % 4 == 0:
            put(x, 63, 'G' if x % 2 else 'g')
            if x % 5 == 0:
                put(x, 62, 'G')
    return a


a = np.concatenate([draw(0), draw(1)], 1)
Image.fromarray(a).save(os.path.join(HERE, '..', 'png', 'willow.png')); print('willow', a.shape[1], a.shape[0])
