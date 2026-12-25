#!/usr/bin/env python3
"""tower.png: the bog's watchtower, 2 frames of 40 x 66: broken, and repaired with spruce.
Anchor (20, 65) stands on GROUND_Y; the floor he stands on is row 33 (TOWER_UP in game.c is 65 - 33).
Run: python3 art/scripts/tower.py"""
import os
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
HEX = {'K': '0b1020', 'M': '4a2f22', 'O': 'eba06a', 'Y': 'f2c46a', 'W': 'f4f8fd', 'g': '2f421c', 'G': '6f8a3a',
       'R': 'd9573a', 'L': '8a88b4', 'B': '3b4f80'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}
W, H, FLOOR = 40, 66, 33
img = np.zeros((H, W * 2, 4), np.uint8)


def put(f, x, y, c):
    if 0 <= x < W and 0 <= y < H:
        img[y, f * W + x] = C[c]


def rect(f, x0, y0, x1, y1, c):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            put(f, x, y, c)


def line(f, x0, y0, x1, y1, c, w=1):
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(n + 1):
        x, y = round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n)
        for k in range(w):
            put(f, x + k, y, c)


def leg(f, x0, y0, x1, y1):                       # a round log: dark edge, brown, a lit left side
    line(f, x0 - 1, y0, x1 - 1, y1, 'K', 5)
    line(f, x0, y0, x1, y1, 'M', 3)
    n = y1 - y0
    for i in range(0, n + 1):
        if i % 7 < 5:
            put(f, round(x0 + (x1 - x0) * i / n), y0 + i, 'O' if f else 'L')


for f in (0, 1):
    # braces first, behind the legs
    if f:
        line(f, 9, 38, 31, 49, 'M', 2); line(f, 30, 38, 8, 49, 'M', 2)
        line(f, 8, 51, 33, 63, 'M', 2); line(f, 32, 51, 7, 63, 'M', 2)
    else:
        line(f, 9, 38, 31, 49, 'M', 2)
        line(f, 32, 51, 22, 56, 'M', 2)            # snapped halfway
        line(f, 7, 63, 14, 60, 'M', 2)
    leg(f, 9, FLOOR + 2, 5, H - 1)
    leg(f, 28, FLOOR + 2, 32, H - 1)
    # the ladder up the middle
    if f:
        rect(f, 15, FLOOR, 15, H - 1, 'O'); rect(f, 24, FLOOR, 24, H - 1, 'O')
        for y in range(FLOOR + 3, H - 1, 4):
            rect(f, 16, y, 23, y, 'Y'); rect(f, 16, y + 1, 23, y + 1, 'M')
    else:
        rect(f, 15, 46, 15, H - 1, 'M'); rect(f, 24, 53, 24, H - 1, 'M')
        for y in (55, 63):
            rect(f, 16, y, 23, y, 'M')
        line(f, 16, 59, 20, 61, 'M')
    # posts of the lookout and its roof
    if f:
        for x in (6, 32):
            rect(f, x - 1, 5, x + 2, FLOOR, 'K'); rect(f, x, 5, x + 1, FLOOR, 'M'); rect(f, x, 6, x, FLOOR - 1, 'O')
        for k in range(6):                         # plank roof
            rect(f, 13 - k * 2 - 1, k, 26 + k * 2 + 1, k, 'K')
            rect(f, 13 - k * 2, k, 26 + k * 2, k, 'O' if k % 2 == 0 else 'M')
        rect(f, 2, 6, 37, 6, 'K')
        rect(f, 19, 7, 19, 8, 'K'); rect(f, 18, 9, 20, 11, 'Y'); put(f, 19, 10, 'W')      # a lantern under it
    else:
        rect(f, 5, 12, 8, FLOOR, 'K'); rect(f, 6, 12, 7, FLOOR, 'M')
        rect(f, 31, 21, 34, FLOOR, 'K'); rect(f, 32, 21, 33, FLOOR, 'M'); put(f, 32, 20, 'K')
        for k in range(4):                         # what is left of the roof hangs from one post
            line(f, 2 + k, 8 + k, 19 - k * 3, 13 + k * 2, 'K' if k in (0, 3) else 'M', 2)
    # floor
    if f:
        rect(f, 1, FLOOR, 38, FLOOR + 3, 'K'); rect(f, 2, FLOOR, 37, FLOOR, 'Y'); rect(f, 2, FLOOR + 1, 37, FLOOR + 2, 'O')
        for x in range(7, 37, 6):
            rect(f, x, FLOOR + 1, x, FLOOR + 2, 'M')
        rect(f, 8, FLOOR - 9, 31, FLOOR - 9, 'M')  # the rail behind him
    else:
        for a, b in ((1, 12), (27, 38)):
            rect(f, a, FLOOR, b, FLOOR + 3, 'K'); rect(f, a + 1, FLOOR + 1, b - 1, FLOOR + 2, 'M')
        line(f, 12, FLOOR + 1, 17, FLOOR + 7, 'M', 2)
        for x, y in ((3, 32), (4, 32), (9, 32), (30, 32), (35, 32), (5, 64), (33, 64), (6, 65), (31, 65), (34, 65)):
            put(f, x, y, 'G')                      # moss
        for x, y in ((4, 31), (36, 32), (10, 33), (29, 33)):
            put(f, x, y, 'g')
Image.fromarray(img).save(os.path.join(HERE, '..', 'png', 'tower.png'))
print('tower.png', W * 2, H)
