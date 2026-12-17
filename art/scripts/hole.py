#!/usr/bin/env python3
"""Ice hole (Silver, Dec 17: "make the hole nicer"): 24x21 cross-section of a drilled hole.
Snow and slush heaped on both lips, a dark round mouth with a glinting water surface, ice
walls with auger marks, water lightening down to the lake. Writes art/png/hole.png."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
P = dict(K='#0b1020', B2='#1d2a4f', B1='#3b4f80', L='#8a88b4', I='#7d9ac4', S='#c3d4ea', W='#f4f8fd',
         Q3='#0a232e', Q2='#174554', Q1='#2b6e7e')
W, H = 24, 21
a = np.zeros((H, W), object)
a[:] = None
OX, OY = 3, 3          # the 18-wide hole column starts here (old picture's x 0, row 0)


def put(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        a[y, x] = c


# snow and slush heaped up on both lips (shaded so they stand out from the ice)
heap = ["....BBB.",
        "..BBWWSB",
        ".BWWSSLL",
        "BWSSSLLB",
        "BSSLLLBB"]
for y, row in enumerate(heap):
    for x, c in enumerate(row):
        if c != '.':
            col = {'W': 'W', 'S': 'S', 'L': 'L', 'B': 'B1'}[c]
            put(x, y + 1, col)                 # left heap
            put(W - 1 - x, y + 1, {'W': 'W', 'S': 'S', 'L': 'I', 'B': 'B1'}[c])   # right heap, lit side
for x, y in [(10, 2), (14, 1), (1, 6), (22, 6)]:  # ice chips
    put(x, y, 'S')
# the mouth: dark rim, water with a glint
for x in range(8, 16):
    put(x, 4, 'K' if x in (8, 15) else 'Q3')
    put(x, 5, 'Q3')
for x, c in [(9, 'Q1'), (10, 'I'), (13, 'Q1')]:
    put(x, 5, c)
# walls: dark outer edge, lighter inner face, auger marks
for y in range(6, 19):
    put(OX + 2, y, 'B1'); put(OX + 15, y, 'B1')
    put(OX + 3, y, 'I' if y % 3 else 'B1'); put(OX + 14, y, 'L' if (y + 1) % 3 else 'B1')
    put(OX + 4, y, 'S' if y in (7, 8) else 'I' if y % 3 == 1 else 'Q2')
    put(OX + 13, y, 'Q2' if y % 3 else 'I')
# water column: dark near the surface, lighter where it opens into the lake
B = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
for y in range(6, 21):
    t = (y - 6) / 14 * 16
    for x in range(OX + 5, OX + 13):
        put(x, y, 'Q1' if t > B[y & 3][x & 3] + 2 else 'Q2')
for x, y in [(OX + 7, 7), (OX + 10, 8), (OX + 8, 10)]:   # slush bits
    put(x, y, 'S')
for y in (19, 20):                                # walls end, the lake spreads out
    for x in range(OX + 2, OX + 16):
        if a[y, x] in ('B1', 'I', 'L'):
            put(x, y, 'Q2' if (x + y) % 2 else 'Q1')
img = np.zeros((H, W, 4), np.uint8)
for y in range(H):
    for x in range(W):
        c = a[y, x]
        if c:
            h = P[c]
            img[y, x] = [int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16), 255]
Image.fromarray(img, 'RGBA').save(os.path.join(HERE, '..', 'png', 'hole.png'))
print('hole.png 24x21')
