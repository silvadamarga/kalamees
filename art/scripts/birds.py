#!/usr/bin/env python3
"""Tiny birds for the trees (Silver, Dec 24): a great tit and a bullfinch, winter birds of an Estonian forest.

png/birds.png  8 frames of 8x6, facing right, feet on the bottom row: the tit sitting, pecking, wings up, wings down,
               then the bullfinch the same. game.c draw_birds picks them.
Run: python3 art/scripts/birds.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'W': 'f4f8fd', 'S': 'c3d4ea', 'I': '7d9ac4', 'L': '8a88b4', 'Y': 'f2c46a', 'R': 'd9573a'}
TIT = [["...KKK..",
        "..KWWKS.",
        "..IYYY..",
        ".IIYYY..",
        "KK.YY...",
        "...K.K.."],
       ["........",
        "...KKK..",
        "..IWWKS.",
        ".IIYYY..",
        "KKIYY...",
        "...K.K.."],
       [".S.S....",
        ".SIIKKK.",
        "..IIWWKS",
        "KKYYYY..",
        "...YY...",
        "........"],
       ["........",
        "....KKK.",
        ".KIIWWKS",
        "KKYYYY..",
        "..SIY...",
        "..SS...."]]
FINCH = [[r.translate(str.maketrans('WYI', 'RRL')) for r in f] for f in TIT]   # red from the cheek down, grey back
fr = np.zeros((6, 8 * 8, 4), np.uint8)
for f, rows in enumerate(TIT + FINCH):
    assert len(rows) == 6
    for y, r in enumerate(rows):
        assert len(r) == 8, (f, y, len(r))
        for x, ch in enumerate(r):
            if ch != '.':
                fr[y, f * 8 + x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(fr, 'RGBA').save(os.path.join(PNG, 'birds.png'))
print('birds.png 8 frames 8x6')
