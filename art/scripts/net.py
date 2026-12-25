#!/usr/bin/env python3
"""net.png, 1 of 56 x 34: the net under the lake's ice (Dec 25), in the palette's own colours. Only the wiki shows it;
the game draws its own as wide as its holes are apart (draw_net). Run: python3 art/scripts/net.py"""
import math, os
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
HEX = {'K': '0b1020', 'M': '4a2f22', 'O': 'eba06a', 'Y': 'f2c46a', 'W': 'f4f8fd', 'S': 'c3d4ea', 'I': '7d9ac4', 'L': '8a88b4',
       'g': '2f421c', 'G': '6f8a3a', 'R': 'd9573a', 'B': '3b4f80'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}


class Pic:
    def __init__(s, w, h, n=1):
        s.w, s.h, s.a = w, h, np.zeros((h, w * n, 4), np.uint8)

    def put(s, f, x, y, c):
        x, y = round(x), round(y)
        if 0 <= x < s.w and 0 <= y < s.h:
            s.a[y, f * s.w + x] = C[c]

    def line(s, f, x0, y0, x1, y1, c, w=1):
        n = int(max(abs(x1 - x0), abs(y1 - y0), 1))
        for i in range(n + 1):
            for k in range(w):
                s.put(f, x0 + (x1 - x0) * i / n + k, y0 + (y1 - y0) * i / n, c)

    def save(s, name):
        Image.fromarray(s.a).save(os.path.join(HERE, '..', 'png', name + '.png')); print(name, s.a.shape[1], s.h)


p = Pic(56, 34)
for x in range(56):
    sag = round(2 * math.sin(x / 55 * math.pi))
    p.put(0, x, sag, 'O')
    for y in range(sag + 1, 32):
        if (x + y - sag) % 6 == 0 or (x - y + sag) % 6 == 0:
            p.put(0, x, y, 'L' if y % 2 else 'I')
    if x % 9 == 4:
        for k in (-1, 0, 1):
            p.put(0, x + k, sag - 1 if sag else 0, 'Y')
        p.put(0, x, 32, 'S'); p.put(0, x, 33, 'L')                 # stones hold it down
p.save('net')
