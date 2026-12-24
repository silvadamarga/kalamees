#!/usr/bin/env python3
"""The carved spoons (Silver, Dec 24: collect them; few designs, to keep the size down).

png/spoon.png  4 frames of 11x24: PLAIN, HEART, FISH, STAR (game.c SPOON_NAME). Drawn once, in birch
               (W, S, L of the base palette); game.c draw_spoon recolours them for the other woods.
Run: python3 art/scripts/spoon.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'W': 'f4f8fd', 'S': 'c3d4ea', 'L': '8a88b4'}   # outline, light, wood, shade
STEM = "....KWSK..."
# the handle's end is up and the bowl hangs down, as on a rack
BOWL = ["...KWSSK...",
        "..KWSSSLK..",
        ".KWSLLSSLK.",
        ".KWLLLSSLK.",
        ".KWLLSSWLK.",
        ".KWSSSWWLK.",
        "..KWSSSLK..",
        "...KLLLK...",
        "....KKK...."]
TOPS = [
    ["....KKKK...", "....KWSK...", "....KWLK...", "....KWSK..."] + [STEM] * 11,                          # plain
    ["..KK...KK..", ".KWSK.KSSK.", ".KWSSKSSLK.", ".KWSSSSSLK.", ".KWSSSSSLK.", "..KWSSSLK..", "...KWSLK..."] + [STEM] * 8,   # heart
    ["..KKK.KKK..", "..KWSKSLK..", "...KWSLK...", "....KWK....", "...KWSLK...", "..KWSLSLK..", "..KWLSLLK..", "..KWSLSLK..",
     "..KWSSSLK..", "..KWKSSLK..", "...KWSLK..."] + [STEM] * 4,                                              # fish, tail up
    ["....KKK....", ".KK.KWK.KK.", ".KWKKWKKLK.", "..KWSSSLK..", "KKKSKKKSKKK", "KWWSKWKSLLK", "KKKSKKKSKKK", "..KWSSSLK..",
     ".KWKKSKKLK.", ".KK.KSK.KK.", "....KSK...."] + [STEM] * 4]                                              # the eight-pointed star of folk patterns
im = np.zeros((24, 44, 4), np.uint8)
for f, top in enumerate(TOPS):
    rows = top + BOWL
    assert len(rows) == 24 and all(len(r) == 11 for r in rows), (f, len(rows), [len(r) for r in rows])
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.':
                im[y, 11 * f + x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(im, 'RGBA').save(os.path.join(PNG, 'spoon.png'))
print('spoon.png 4 x 11x24')
