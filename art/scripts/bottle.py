#!/usr/bin/env python3
"""The bottle that sometimes comes up on the kirp (Silver, Dec 24): green glass, a cork, a rolled-up note inside.

png/bottle.png  7x14, anchored at its neck, where the line holds it. game.c draws it on the line, on the ice,
in his hand and, twice its size, on the popup.
Run: python3 art/scripts/bottle.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'O': 'b07a45', 'G': '6f8a3a', 'g': '2f421c', 'W': 'f4f8fd', 'S': 'c3d4ea', 'Y': 'f2c46a'}
BOTTLE = ["..KKK..",
          "..KOK..",
          "..KOK..",
          "..KGK..",
          "..KGK..",
          ".KGGgK.",
          "KGWGGgK",
          "KWSYYgK",
          "KWSOYgK",
          "KGSYYgK",
          "KGSOYgK",
          "KGSYYgK",
          "KGggggK",
          ".KKKKK."]
im = np.zeros((14, 7, 4), np.uint8)
for y, r in enumerate(BOTTLE):
    assert len(r) == 7, (y, len(r))
    for x, ch in enumerate(r):
        if ch != '.':
            im[y, x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(im, 'RGBA').save(os.path.join(PNG, 'bottle.png'))
print('bottle.png 7x14')
