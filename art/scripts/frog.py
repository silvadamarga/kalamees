#!/usr/bin/env python3
"""The frog by the bog's warm pool (Silver, Dec 23: "add a frog to the bog"). Awake: the lava keeps its pool open.

png/frog.png  5 frames of 16x10, facing right, bottom row = the ground line: sitting, blinking, croaking (throat out),
              leaping, and in the water with only the eyes and the back showing. game.c draw_frog picks them.
Run: python3 art/scripts/frog.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'G': '6f8a3a', 'g': '2f421c', 'Y': 'f2c46a', 'W': 'f4f8fd', 'S': 'c3d4ea', 'I': '7d9ac4', 'B': '3b4f80'}
SIT = ["................",
       "........KKK.....",
       ".......KGYYK....",
       "....KKKKGYKKK...",
       "...KGGGGGGGGGK..",
       "..KGGgGGGGGKKK..",
       ".KGGgGGGGYYYK...",
       ".KGGGGKGGYYK....",
       "KgggGKKGGKgK....",
       ".KKKKK.KKKKKK..."]
BLINK = SIT[:2] + [".......KGGGK....", "....KKKKggKKK..."] + SIT[4:]
CROAK = SIT[:5] + ["..KGGgGGGGGKKKK.", ".KGGgGGGGYSWSSK.", ".KGGGGKGGYSSSSK.", "KgggGKKGGKYSSK..", ".KKKKK.KKKKKK..."]
LEAP = [".........KKKK...",
        "........KGYKGK..",
        "......KKGGGGGGK.",
        "....KKGGgGGGYYK.",
        "..KKGGgGGGYYKK..",
        ".KgGGGGKKYKgK...",
        "KgKKgGK..KgK....",
        "KgK.KgK...K.....",
        ".K..KgK.........",
        ".....K.........."]
SWIM = ["................"] * 6 + [
        ".......KK.KK....",
        "....KKKYKKYKK...",
        "...KGgGGGGGGGK..",
        "..IISSBIIISSBII."]
fr = np.zeros((10, 16 * 5, 4), np.uint8)
for f, rows in enumerate((SIT, BLINK, CROAK, LEAP, SWIM)):
    assert len(rows) == 10
    for y, r in enumerate(rows):
        assert len(r) == 16, (f, y, len(r))
        for x, ch in enumerate(r):
            if ch != '.':
                fr[y, f * 16 + x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(fr, 'RGBA').save(os.path.join(PNG, 'frog.png'))
print('frog.png 5 frames 16x10')
