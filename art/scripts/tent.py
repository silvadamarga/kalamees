#!/usr/bin/env python3
"""The ice fishing tent on the lake: an orange pop-up shelter seen cut open like the bunker, with a
small iron stove near its left end (9 px off the wall: Silver, Dec 24) and the pipe out through the roof. 88 x 60, anchor (44, 59) = the ice
you stand on. The fire, its light and the smoke are drawn by game.c (draw_tent), and so is everything
that must stay in step with this picture: TENT_HALF0/1 (the walls), TSTOVE_X (the stove's middle, SX)
and TBENCH_X (the bench, art/scripts/bench.py, past the hole in the middle).
Writes art/png/tent.png with colours the palette already has."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
W, H, CX = 88, 60, 44
SX = 25                         # the stove's middle; its board ends just before the hole at x 44
TOP, FLOOR = 8, 59              # the roof's row and the ice; the pipe goes up to row 0
C = dict(rim='#d9573a', hot='#f07f34', dark='#a93d16', wall='#84371c', lit='#974221', seam='#6b331c', deep='#5c2f1c',
         pole='#1d2a4f', W='#f4f8fd', S='#c3d4ea', I='#7d9ac4', B='#3b4f80', K='#140a08', iron='#332322', edge='#635554',
         shine='#836b60', wood='#7a4a2c', woodl='#b07a45', wool='#d9573a', glass='#7d9ac4')
a = np.zeros((H, W, 4), np.uint8)


def put(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        h = C[c]
        a[y, x] = [int(h[i:i + 2], 16) for i in (1, 3, 5)] + [255]


def rect(x0, y0, x1, y1, c):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            put(x, y, c)


def half(y):                    # the walls lean in towards the roof: 26 px each way up there, 42 on the ice
    return 26 + (y - TOP) * 16 // (FLOOR - TOP)


B4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
for y in range(TOP, 56):        # the back wall; below it the ice shows
    for x in range(CX - half(y), CX + half(y) + 1):
        d = abs(x - CX - 2)
        t = 13 - d * 13 // 42 - (y - TOP) // 8          # paler in the middle, darker to the sides and down
        put(x, y, 'lit' if t > B4[y & 3][x & 3] else 'wall')
for k in (-1, 1):               # seams of the panels, leaning like the walls
    for y in range(TOP + 3, 56):
        x = CX + k * half(y) * 10 // 21
        put(x, y, 'seam')
        if (x + y) % 4 == 0:
            put(x + 1, y, 'lit')
for x in range(CX - half(TOP + 3), CX + half(TOP + 3) + 1):
    put(x, TOP + 3, 'seam')
for y in range(TOP, 56):        # shade in the corners
    for i in range(1, 4):
        if (y + i) % 2 or i == 1:
            put(CX - half(y) + i, y, 'deep')
            put(CX + half(y) - i, y, 'deep')
for x in range(CX - half(55), CX + half(55) + 1):   # the skirt, with snow heaped on it
    put(x, 54, 'deep')
    put(x, 55, 'S' if (x * 7) % 5 else 'W')
    if (x * 5) % 11 < 4:
        put(x, 54, 'S')

# a small window, dusk outside
rect(50, 20, 62, 29, 'seam')
rect(51, 21, 61, 28, 'pole')
rect(51, 26, 61, 28, 'B')
for x in range(51, 62):
    put(x, 28, 'I')
rect(56, 21, 56, 28, 'seam')

# the walls and the roof, cut through
for y in range(TOP, FLOOR + 1):
    for k in (-1, 1):
        x = CX + k * half(y)
        put(x, y, 'rim')
        put(x + k, y, 'dark')
        if y % 13 == 0:
            put(x, y, 'hot')
rect(CX - 26, TOP - 1, CX + 26, TOP - 1, 'hot')
rect(CX - 27, TOP, CX + 27, TOP, 'rim')
rect(CX - 26, TOP + 1, CX + 26, TOP + 1, 'dark')
for x in range(CX - 25, CX + 26):                   # snow on the roof, melted round the pipe
    if abs(x - SX - 4) < 4:
        continue
    n = (x * 13 + x * x // 7) % 5
    put(x, TOP - 2, 'W')
    if n > 1:
        put(x, TOP - 3, 'W' if n > 2 else 'S')
    if n == 4:
        put(x, TOP - 1, 'S')
for k in (-1, 1):                                   # snow heaped at the feet of the walls
    for i, h in enumerate((4, 4, 3, 2, 1)):
        x = CX + k * (half(FLOOR) + i - 1)
        for y in range(FLOOR - h + 1, FLOOR + 1):
            put(x, y, 'W' if y == FLOOR - h + 1 else 'S')

# the pipe: from the stove up through a tin collar in the roof, and a cap. It stands at SX + 3..5,
# behind the stove's right half
for y in range(3, 44):
    put(SX + 3, y, 'iron'); put(SX + 4, y, 'edge'); put(SX + 5, y, 'K')
    if y in (18, 31):
        put(SX + 2, y, 'edge'); put(SX + 3, y, 'edge'); put(SX + 4, y, 'shine'); put(SX + 5, y, 'edge'); put(SX + 6, y, 'iron')
rect(SX + 1, TOP - 1, SX + 7, TOP, 'edge')
rect(SX + 1, 1, SX + 7, 1, 'iron'); rect(SX + 2, 0, SX + 6, 0, 'edge')
put(SX + 2, 2, 'iron'); put(SX + 6, 2, 'iron')

# the stove: a small iron box on legs, SX +-7, its door SX - 4..SX + 2 x 48..52 (the fire is game.c's)
rect(SX - 8, 43, SX + 8, 44, 'iron'); rect(SX - 8, 43, SX + 8, 43, 'edge'); rect(SX - 6, 43, SX - 2, 43, 'shine')
rect(SX - 7, 45, SX + 7, 55, 'iron')
rect(SX - 7, 45, SX - 7, 55, 'edge'); rect(SX + 7, 45, SX + 7, 55, 'K'); rect(SX - 7, 55, SX + 7, 55, 'K')
rect(SX - 5, 47, SX + 3, 53, 'edge'); rect(SX - 4, 48, SX + 2, 52, 'K')
rect(SX + 5, 49, SX + 5, 51, 'shine')
for x in (SX - 6, SX - 5, SX + 5, SX + 6):
    rect(x, 56, x, 57, 'K')
rect(SX - 8, 58, SX + 8, 59, 'wood'); rect(SX - 8, 58, SX + 8, 58, 'woodl')      # on a board, so it does not melt in

# mittens drying on a string from the pipe
for x in range(SX + 7, SX + 21):
    put(x, 22 + (x > SX + 10) + (x > SX + 16), 'seam' if x % 2 else 'K')
for mx in (SX + 11, SX + 16):
    rect(mx, 24, mx + 2, 25, 'S')
    rect(mx, 26, mx + 2, 29, 'wool'); put(mx + 3, 27, 'wool'); put(mx, 29, 'dark')
Image.fromarray(a, 'RGBA').save(os.path.join(HERE, '..', 'png', 'tent.png'))
print('tent.png', W, 'x', H)
