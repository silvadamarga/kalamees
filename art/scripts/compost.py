#!/usr/bin/env python3
"""The compost pile in the bog and its worms (Silver, Dec 23: "a compost pile where you can find worms").

png/compost.png   6 frames of 54x23, bottom row = the ground line: the heap with 0..5 worms dug out of it.
png/worm.png      2 frames of 6x3: a worm wriggling on the heap (game.c WORM_AT places them).
png/i_worm.png    10x6 worm for the pack.
Run: python3 art/scripts/compost.py
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
HEX = {'K': '0b1020', 'O': 'eba06a', 'g': '2f421c', 'G': '6f8a3a', 'M': '4a2f22', 'Y': 'f2c46a', 'S': 'c3d4ea',
       'P': 'c47880',                                    # P: the worms art/scripts/ground_rich.py puts in the soil
       'd': '2e1c14', 'l': '5c3c26', 'h': '7c5634'}      # damp and lit earth
rgb = lambda v: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4))
C = {k: np.array(rgb(v) + (255,), np.uint8) for k, v in HEX.items()}
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + .5) / 16


def grid(rows):
    a = np.zeros((len(rows), max(len(r) for r in rows), 4), np.uint8)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.':
                a[y, x] = C[ch]
    return a


# ---------------------------------------------------------------- the compost pile
PW, PH = 54, 23
prng = np.random.default_rng(12)
bump = [prng.uniform(-1, 1) for _ in range(PW // 4 + 3)]
speck = prng.random((PH, PW))


def rough(x):                                            # the heap's lumps, the same in every frame
    i, f = divmod(x / 4, 1)
    return bump[int(i)] * (1 - f) + bump[int(i) + 1] * f


def height(x, dug):
    u = (x - (PW - 1) / 2) / (PW / 2)                    # -1 .. 1
    full = 21.5 * max(0, 1 - abs(u) ** 2.1) ** .8
    left = 9.5 * max(0, 1 - abs(u) ** 3.2) ** .8 - 5 * max(0, 1 - (u / .45) ** 2)   # dug through: a low ring
    k = (dug / 5) ** .85
    return max(1, full * (1 - k) + left * k + rough(x) * min(1.2, full * .12))


def pile(dug):
    a = np.zeros((PH, PW, 4), np.uint8)
    top = [PH - int(round(min(PH, height(x, dug)))) for x in range(PW)]
    for x in range(PW):
        for y in range(top[x], PH):
            d, slope = y - top[x], top[min(PW - 1, x + 2)] - top[max(0, x - 2)]     # slope > 0: the right side
            lit = .62 - .045 * d - (.16 if slope > 1 else -.06 if slope < -1 else 0) - .25 * (x / PW - .4)
            v = lit + (BAYER[y % 4, x % 4] - .5) * .42
            c = 'l' if v > .62 else 'M' if v > .26 else 'd'
            if dug and d < 4 and abs(x - PW / 2) < 14 and speck[y, x] < .6:          # freshly turned: damp
                c = 'd'
            n = speck[y, x]
            if n < .055:
                c = 'g'
            elif n < .085:
                c = 'G'
            elif n < .1:
                c = 'O'
            elif n < .11:
                c = 'h'
            if d == 0 or x in (0, PW - 1):
                c = 'K'
            a[y, x] = C[c]
        if 4 < x < PW - 4 and x % 7 == 3 and not (dug and abs(x - PW / 2) < 14):     # leaves on the top
            for k, ch in enumerate('Gg'):
                if top[x] + 1 < PH and x + k < PW:
                    a[top[x] + 1, x + k] = C[ch]
    for x0, y0, n, ch in ((8, 17, 5, 'h'), (38, 15, 6, 'h'), (19, 19, 4, 'Y'), (43, 20, 3, 'S')):   # straw, a twig, eggshell
        for k in range(n):
            if y0 - k // 2 > top[x0 + k] + 1:
                a[y0 - k // 2, x0 + k] = C[ch]
    return a, top


piles = [pile(d) for d in range(6)]
Image.fromarray(np.concatenate([p for p, _ in piles], 1), 'RGBA').save(os.path.join(PNG, 'compost.png'))
WORM_AT = ((25, 4), (18, 9), (33, 11), (11, 15), (35, 17))   # game.c has the same: the worm dug first is first
for d in range(5):
    for x, y in WORM_AT[d:]:
        assert all(piles[d][1][x + i] < y for i in range(6)), ('worm in the air', d, x, y)
Image.fromarray(np.concatenate([grid([
    ".PP...",
    "P..P.P",
    "....P.",
]), grid([
    "......",
    "PP..PP",
    "..PP..",
])], 1), 'RGBA').save(os.path.join(PNG, 'worm.png'))
Image.fromarray(grid([
    "..KKK.....",
    ".KPPPK....",
    "KPKKPPK.KK",
    "KPK.KPPKPK",
    ".K...KPPK.",
    "......KK..",
]), 'RGBA').save(os.path.join(PNG, 'i_worm.png'))
print('compost.png (6 frames %dx%d) | worm.png | i_worm.png' % (PW, PH))
