#!/usr/bin/env python3
"""Ice hole (Silver, Dec 26: "even more realistic"): 24x21, a drilled hole cut open down its middle like the ice
round it. Above, the far half of its round mouth with a wet rim and the ice wall behind; the water stands a
little below the snow with slush floating on it; below, a round shaft: darker to the sides, lighter where it
opens into the lake, its ice edges catching the light. No heaps of snow beside it (Silver: every hole like the
one in the tent). The middle of the water's top (row 7) is WATER in
game.c's draw_dip, and the glint drifts along it. Writes art/png/hole.png."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
P = dict(K='#0b1020', b='#1d2a4f', B='#3b4f80', G='#757c9f', L='#8a88b4', I='#7d9ac4', S='#c3d4ea', W='#f4f8fd',
         D='#0a232e', Q='#174554', T='#2b6e7e', V='#37837b')
W, H = 24, 21
# the mouth and the ice edges by hand; ',' = water, filled in below
ART = ["........................",
       "........................",
       ".........IIIIII.........",
       "......IIGGGGGGGGII......",
       "....SIGGISSSSSSIGGIS....",
       "....IGISBDDDDDDBSIGI....",
       "...SIGBDQQBBBBQQDBGIS...",
       "...WIBDQBBGIIGBBQDBIW...",
       "...SIBDIQBBBBBBQIDBIS...",
       "....IBDDIIISSIIIDDBI....",
       "....SG,,,,,,,,,,,,GI....",
       "....IB,,,,,,,,,,,,GS....",
       "....IG,,,,,,,,,,,,BI....",
       "....SG,,,,,,,,,,,,GI....",
       "....IB,,,,,,,,,,,,GS....",
       "....IG,,,,,,,,,,,,BI....",
       "....IG,,,,,,,,,,,,GI....",
       "....GB,,,,,,,,,,,,BG....",
       "....B,,,,,,,,,,,,,,B....",
       "...B,,,,,,,,,,,,,,,,B...",
       "...,,,,,,,,,,,,,,,,,,..."]
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def water(x, y):
    """A round shaft of water: light comes up from the lake and down the middle, the sides stay dark."""
    side = abs(x - 11.5) / 6                     # 0 in the middle, 1 at the ice
    v = (y - 9) / 10 * 1.1 + .35 - side * side * .8
    if y >= 18:
        v = .98
    lvl = v * 1.35 + (BAYER[y & 3][x & 3] - 7.5) / 16 * .8
    return 'D' if lvl < .35 else 'Q' if lvl < 1.3 else 'T'


img = np.zeros((H, W, 4), np.uint8)
for y, row in enumerate(ART):
    assert len(row) == W, (y, len(row))
    for x, c in enumerate(row):
        if c == ',':
            c = water(x, y)
        if c != '.':
            h = P[c]
            img[y, x] = [int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16), 255]
for x, y, c in [(7, 12, 'I'), (15, 14, 'I'), (8, 15, 'L'), (16, 11, 'T')]:   # air bubbles frozen to the wall
    h = P[c]
    img[y, x, :3] = [int(h[i:i + 2], 16) for i in (1, 3, 5)]
Image.fromarray(img, 'RGBA').save(os.path.join(HERE, '..', 'png', 'hole.png'))
print('hole.png 24x21')
