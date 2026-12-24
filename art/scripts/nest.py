#!/usr/bin/env python3
"""The bird's nest that sometimes comes down with a log (Silver, Dec 24): twigs, a dusting of snow, two eggs.

png/nest.png  14x7, bottom row = the ground line. game.c draw_nests puts one beside its tree.
Run: python3 art/scripts/nest.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'O': 'b07a45', 'o': '673d27', 'Y': 'f2c46a', 'W': 'f4f8fd', 'S': 'c3d4ea'}
NEST = ["....WWK.WSK...",
        "...KWSKWWSKK..",
        "OK.oWSSoWSSoKO",
        "KOOoOOoYOOoOOK",
        ".KoOYoOOoOYoK.",
        "..KoOoYOoOoK..",
        "...KKKKKKKK..."]
im = np.zeros((7, 14, 4), np.uint8)
for y, r in enumerate(NEST):
    assert len(r) == 14, (y, len(r))
    for x, ch in enumerate(r):
        if ch != '.':
            im[y, x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(im, 'RGBA').save(os.path.join(PNG, 'nest.png'))
print('nest.png 14x7')
