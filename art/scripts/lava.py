#!/usr/bin/env python3
"""The lava under the bog, the compost pile and its worms (Silver, Dec 23: "ground lava to explain the
snowless area for growing potatoes", "a compost pile where you can find worms"; then: subtle, natural
veins glowing under the ground, not animated, and a larger pile). Nothing of the lava on the surface.

png/u_lava.png    480x42, picture rows 60..101 over the bog's soil: thin cracks of ember that come up from
                  below and branch, with a dim glow in the soil round them. The glow is the soil's own pixels
                  (world_v8.png) made warmer, so run this again if the soil under the bog changes. Stones stay
                  in front. Only colours the game's palette already has.
png/compost.png   6 frames of 54x23, bottom row = the ground line: the heap with 0..5 worms dug out of it.
png/worm.png      2 frames of 6x3: a worm wriggling on the heap (game.c WORM_AT places them).
png/i_worm.png    10x6 worm for the pack.
Run: python3 art/scripts/lava.py
"""
import math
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


# ---------------------------------------------------------------- the veins
W, H, TOP = 480, 42, 60
world = np.array(Image.open(os.path.join(PNG, 'world_v8.png')).convert('RGB'))
soil = np.concatenate([world[TOP:TOP + H, 160:320], world[TOP:TOP + H, 0:320]], 1)   # game.c SEGS
# soil colour -> the same a little and clearly warmed by the glow
WARM = {rgb(k): (rgb(a), rgb(b)) for k, a, b in (
    ('0b1020', '221310', '341912'), ('22191d', '301711', '441b11'), ('3c271f', '4a2215', '5f2715'),
    ('4a2f22', '5c2f1c', '6b331c'), ('563725', '64341e', '7a351c'), ('5c3c26', '6a3720', '7a351c'),
    ('7c5634', '85492a', '94522e'))}
CORE = [rgb(v) for v in ('6b331c', '84371c', '8d3013', 'a93d16', 'c1481a', 'd16a32')]
rng = np.random.default_rng(31)
heat = np.zeros((H, W))


def vein(x, y, ang, hot, n, depth=0):
    """One crack: wanders from x, y toward ang (degrees, up is negative), cools as it goes, branches."""
    a, fork = math.radians(ang), int(rng.integers(7, 14))
    turn = 0.
    for i in range(n):
        turn = .72 * turn + rng.normal(0, .2)
        x += math.cos(a + turn)
        y += math.sin(a + turn) * .8
        t = hot * (1 - .8 * i / n)
        xi, yi = int(round(x)), int(round(y)) - TOP
        if not (0 <= xi < W and 0 <= yi < H):
            return
        heat[yi, xi] = max(heat[yi, xi], t)
        if t > .74 and yi + 1 < H:                       # the hottest parts are two pixels wide
            heat[yi + 1, xi] = max(heat[yi + 1, xi], t * .72)
        fork -= 1
        if fork <= 0 and depth < 3 and n - i > 8:
            side = 1 if rng.random() < .5 else -1
            vein(x, y, ang + side * rng.uniform(28, 62), t * .78, int((n - i) * rng.uniform(.4, .75)), depth + 1)
            fork = int(rng.integers(9, 19))


for x, ang, hot, n in ((4, -32, .8, 62), (70, -140, .85, 50), (84, -38, .95, 78), (196, -148, .9, 66), (178, -30, .85, 66),
                       (300, -152, .8, 58), (296, -36, .95, 74), (408, -142, .9, 62), (392, -34, .7, 46)):
    vein(x, TOP + H - 2, ang, hot, n)
glow = np.zeros((H, W))
for y, x in zip(*np.nonzero(heat)):
    for dy in range(-5, 6):
        for dx in range(-6, 7):
            r = math.hypot(dx * .85, dy)
            if r < 5.2 and 0 <= y + dy < H and 0 <= x + dx < W:
                glow[y + dy, x + dx] = max(glow[y + dy, x + dx], heat[y, x] * (1 - r / 5.2))
fade = np.minimum(1, (W - 20 - np.arange(W)) / 60).clip(0)[None, :] * np.minimum(1, (H - np.arange(H)) / 7)[:, None]
heat, glow = heat * fade, glow * fade                    # it thins out before the snow, and into the deep
lava = np.zeros((H, W, 4), np.uint8)
for y in range(H):
    for x in range(W):
        warm = WARM.get(tuple(int(v) for v in soil[y, x]))
        if not warm:                                     # a stone, a worm: in front of the vein
            continue
        b = BAYER[y % 4, x % 4]
        if heat[y, x] > .12:
            c = CORE[int(min(5, max(0, heat[y, x] * 6.2 - .7 + (b - .5) * .8)))]
        else:
            lvl = int(glow[y, x] * 2.4 + b * .85)
            if not lvl:
                continue
            c = warm[min(1, lvl - 1)]
        lava[y, x] = c + (255,)
Image.fromarray(lava, 'RGBA').save(os.path.join(PNG, 'u_lava.png'))

# The light they throw (game.c LAVA_LIGHT): where most ember is close together, x and picture row
near = np.exp(-(np.arange(-12, 13) ** 2) / 50.)
pool = np.apply_along_axis(lambda v: np.convolve(v, near, 'same'), 0, np.apply_along_axis(lambda v: np.convolve(v, near, 'same'), 1, heat))
lights = []
while pool.max() > 5 and len(lights) < 16:
    ly, lx = np.unravel_index(int(pool.argmax()), pool.shape)
    lights.append((int(lx), int(ly) + TOP, round(float(pool.max()), 1)))
    yy, xx = np.mgrid[0:H, 0:W]
    pool[(xx - lx) ** 2 + (1.3 * (yy - ly)) ** 2 < 24 ** 2] = 0
print('light at', sorted(lights))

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
print('u_lava.png', W, 'x', H, '| compost.png (6 frames %dx%d) | worm.png | i_worm.png' % (PW, PH))
