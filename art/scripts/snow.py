#!/usr/bin/env python3
"""The snow on land in Low detail (Silver, Dec 30: "make the low res snow a bit thicker and nicer", "everything for the low res should be hand drawn"):
a bank behind you, where the row of black dots and the dithering were, and three rows more of it down into the soil. The lake's snow cover is flat too. No dither.
Every edge is set by hand: 'row*columns' from left to right. A strip that is mirrored in the game (SEGS in src/game.c) or stands beside another one
has the same rows at its ends: top 42, pale 45, blue 48. Rows 0-55 of the woods are the bands' own, from 56 down they all have the world picture's.
Changes world_v8.png, band_old.png, band_mix.png and band_river.png in place; running it again changes nothing more. After west.py, ground_rich.py or hatch.py run it again.
Run: python3 art/scripts/snow.py   (then art/export.py)"""
import os

import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
W, V, S, I, E, K = [tuple(bytes.fromhex(c)) for c in ('f4f8fd', 'dde7f4', 'c3d4ea', '96b2d6', '566fa6', '22191d')]      # lit, pale, blue, shade, its foot, frozen soil


def line(s, n):
    r = [int(p.split('*')[0]) for p in s.split() for _ in range(int(p.split('*')[1]))]
    assert len(r) == n, (len(r), n, s[:30])
    return r


# where the white, the pale and the blue snow begin
OLD = (line('42*14 41*12 40*16 39*22 38*26 39*14 40*9 41*8 42*10 43*16 42*9 41*11 40*18 39*24 40*12 41*10 42*13 43*22 42*12 41*14 40*28', 320),
       line('45*18 44*22 43*18 42*24 43*18 44*20 45*24 46*14 45*18 44*24 43*22 44*16 45*22 46*24 45*14 44*22', 320),
       line('48*24 47*30 46*22 47*18 48*26 49*32 48*20 47*34 48*16 49*28 48*22 47*26 48*22', 320))
MIX = (line('48*6 47*7 46*7 45*8 44*9 43*11 42*16 41*22 40*26 41*14 42*12 43*20 42*11 41*16 40*30 39*22 40*12 41*10 42*14 43*18 42*29', 320),
       line('49*12 48*12 47*14 46*18 45*20 44*26 45*18 46*24 45*16 44*22 43*30 44*24 45*18 46*22 45*44', 320),
       line('50*22 49*26 48*24 47*28 48*20 49*30 48*24 47*34 48*28 49*36 48*48', 320))
RIVER = (line('42*20 43*16 44*12', 48), line('45*26 46*22', 48), line('48*30 49*18', 48))      # its right bank is the same, mirrored
WORLD = (line('42*20 41*18 40*24 39*20 40*13 41*11 42*15 43*24 42*12 41*14 40*22 41*12 42*11 43*26 42*14 41*18 40*27 41*11 '
              '42*12 41*12 40*16 39*19 40*4 41*9 40*3 38*19 39*20 40*14 41*10 42*30 43*24 42*14 41*16 40*14 41*8 42*22 43*18 44*14', 610),
         line('45*18 44*22 43*26 44*14 45*20 46*24 45*12 44*18 43*30 44*16 45*22 46*28 45*14 44*20 45*36 '
              '44*24 43*22 44*16 43*20 42*22 43*18 44*14 45*26 46*28 45*18 44*20 45*34 46*28', 610),
         line('48*24 47*30 46*22 47*18 48*26 49*32 48*20 47*34 48*16 49*28 48*22 47*26 48*22 '
              '47*26 48*20 47*24 46*28 47*22 48*30 49*26 48*22 47*28 48*36 49*28', 610))
# a drift lies in front, where you walk: its edge catches the light (row, first column, how many), 160 columns, then the same mirrored
LIPS = ((50, 0, 9), (51, 9, 14), (50, 23, 11), (51, 47, 8), (50, 55, 19), (49, 74, 12), (50, 86, 9), (51, 112, 10), (52, 122, 12), (51, 134, 13), (50, 147, 13))
SHADE = line('54*16 53*14 54*12 55*18 56*10 55*14 54*20 53*18 54*10 55*16 54*12', 160)      # the shade at its foot, 56: none above the soil
FOOT = line('58*14 59*18 58*10 57*12 58*22 59*14 60*12 59*16 58*18 57*8 58*16', 160)        # the first row of soil
SPARKS = ((44, 17), (47, 52), (45, 96), (43, 131), (52, 38), (53, 104), (52, 150))          # a crystal here and there


# the snow on the ice, 160 columns and the same mirrored: where the blue, the pale and the white begin, and the blue under its edge. The ice below stays as it was
LAKE = (line('45*14 44*18 45*22 46*16 45*12 44*20 45*24 46*14 45*20', 160), line('48*20 47*16 48*18 49*22 48*14 47*24 48*16 49*18 48*12', 160),
        line('50*26 51*14 50*30 49*12 50*28 51*18 50*32', 160), line('52*22 53*20 52*34 53*16 52*28 53*12 52*28', 160))
RIDGES = ((46, 12, 9), (47, 44, 13), (45, 70, 7), (46, 98, 11), (47, 128, 8), (46, 146, 10))      # what the wind has packed: lit above, its shade below
SHORE = {44: 3, 45: 7, 46: 12, 47: 8, 48: 15, 49: 19, 50: 13, 51: 22, 52: 10, 53: 4}      # so far the lake's snow runs up on the land in each row, so there is no upright edge
SNOWY = [tuple(bytes.fromhex(c)) for c in ('f4f8fd', 'dde7f4', 'c3d4ea', '96b2d6', '7d9ac4', '8a88b4')]      # the tent and the reeds stay


def fold(x):
    x %= 320
    return x if x < 160 else 319 - x


def lay(a, edges, x0=0, skip=(), flip=False):
    n = len(edges[0])
    for i in range(n):
        x = x0 + i
        if x in skip:
            continue
        top, pale, blue = [e[n - 1 - i if flip else i] for e in edges]
        for y in range(top, 56):
            a[y, x] = W if y < max(pale, top + 2) else V if y < blue else S if y < SHADE[fold(x)] else I
        for y, k, w in LIPS:
            if k <= fold(x) < k + w:
                a[y, x], a[y + 1, x] = W, V
        for y, k in SPARKS:
            if fold(x) == k and y > top + 2:
                a[y, x] = W


def lake(a, x0, x1, first, left=False, right=False):
    """first: the row of the far shore's foot; left, right: there is land on that side."""
    for x in range(x0 - 22 * left, x1 + 22 * right):
        k, on = fold(x), max(x0 - x, x - x1 + 1)
        blue, pale, white, low = [e[k] for e in LAKE]
        for y in range(first, 54):
            if on > 0 and on > SHORE.get(y, 0):
                continue
            c = I if y < blue else S if y < pale else V if y < white else W if y < low else S
            for r, i, n in RIDGES:
                if i <= k < i + n and y in (r, r + 1):
                    c = W if y == r else I if i < k < i + n - 2 else c
            if tuple(a[y, x]) in SNOWY:
                a[y, x] = c


def load(name):
    return np.array(Image.open(os.path.join(PNG, name)).convert('RGB'))


def save(a, name):
    Image.fromarray(a).save(os.path.join(PNG, name))


old, mix, river, world = [load(n) for n in ('band_old.png', 'band_mix.png', 'band_river.png', 'world_v8.png')]
lay(old, OLD)
lay(mix, MIX)
lay(river, RIVER)
lay(river, RIVER, 272, flip=True)
lay(world, WORLD, skip=range(449, 464))                       # the hatch's shaft
lake(river, 48, 272, 44, True, True)
lake(world, 610, world.shape[1], 43, True)
for x in (*range(447), *range(466, 610)):
    foot = FOOT[fold(x)]
    world[56:foot - 1, x] = I
    world[foot - 1, x], world[foot, x] = E, K
for a, n in ((old, 'band_old.png'), (mix, 'band_mix.png'), (river, 'band_river.png'), (world, 'world_v8.png')):
    save(a, n)
