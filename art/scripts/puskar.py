#!/usr/bin/env python3
"""Puskar bottle for the pack (Silver, Dec 18: the bottle in the pack like the fish, to see and drink).

png/i_puskar.png: 9x18 clear bottle of potato moonshine with a cork and a paper label.
Drawn 1x in the pack grid and 3x on its card. Base palette only. Run: python3 art/scripts/puskar.py
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
HEX = {'K': '0b1020', 'B': '3b4f80', 'I': '7d9ac4', 'S': 'c3d4ea', 'W': 'f4f8fd', 'M': '4a2f22', 'O': 'eba06a',
       'Y': 'f2c46a', 'R': 'd9573a', 'L': '8a88b4'}
C = {k: np.array([int(v[i:i + 2], 16) for i in (0, 2, 4)] + [255], np.uint8) for k, v in HEX.items()}

ROWS = [
    "...KKK...",
    "...KOK...",
    "...KMK...",
    "...KSK...",
    "...KWK...",
    "..KSWIK..",
    ".KSWSSIK.",
    "KSWSSSSIK",
    "KWYYYYYIK",
    "KWYRRRYIK",
    "KWYYYYYIK",
    "KWSSSSSIK",
    "KWSLLLLIK",
    "KWLLLLLIK",
    "KSLLLLLIK",
    "KSLLLLLBK",
    ".KIIIIBK.",
    "..KKKKK..",
]
h, w = len(ROWS), max(len(r) for r in ROWS)
a = np.zeros((h, w, 4), np.uint8)
for y, r in enumerate(ROWS):
    for x, ch in enumerate(r):
        if ch != '.':
            a[y, x] = C[ch]
Image.fromarray(a, 'RGBA').save(os.path.join(PNG, 'i_puskar.png'))
print('i_puskar.png')
