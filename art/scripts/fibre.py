#!/usr/bin/env python3
"""Forest fibres for cord (Dec 25). Frames side by side, all in the palette's own colours:
nettle.png  2 of 26 x 20: dry woody nettle stalks by the compost pile, and picked (stubs). Anchor (13, 19)
willow.png  2 of 38 x 34: a bare willow bush on the river bank, and with the bark stripped off. Anchor (19, 33)
Run: python3 art/scripts/fibre.py"""
import math, os
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
HEX = {'K': '0b1020', 'M': '4a2f22', 'O': 'eba06a', 'Y': 'f2c46a', 'W': 'f4f8fd', 'S': 'c3d4ea', 'I': '7d9ac4', 'L': '8a88b4',
       'g': '2f421c', 'G': '6f8a3a', 'R': 'd9573a', 'B': '3b4f80'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}
rng = np.random.default_rng(12)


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


p = Pic(26, 20, 2)
for i, (x, h, lean) in enumerate(((3, 11, -1), (6, 16, 0), (9, 13, 1), (12, 18, 0), (15, 14, -1), (18, 17, 1), (21, 12, 1), (23, 9, 1))):
    p.line(0, x, 19, x + lean, 19 - h, 'M')
    p.line(0, x, 19, x + lean * .6, 19 - h * .6, 'O')
    for y in range(4, h, 4):                                       # withered leaves, in pairs
        c = 'GgO'[(i + y) % 3]
        cx = x + lean * y / h
        p.put(0, cx - 1, 19 - y, c); p.put(0, cx + 1, 19 - y, c); p.put(0, cx - 2, 20 - y, 'g'); p.put(0, cx + 2, 20 - y, 'g')
    p.put(0, x + lean, 18 - h, 'Y')
    p.line(1, x, 19, x, 17 - i % 2, 'M'); p.put(1, x, 17 - i % 2, 'O')
p.save('nettle')

p = Pic(38, 34, 2)
for f in (0, 1):
    for i, (dx, h) in enumerate(((-15, 20), (-11, 27), (-7, 30), (-3, 33), (1, 31), (5, 33), (9, 28), (13, 25), (16, 18))):
        bare = f and i % 2 == 0
        for t in range(h + 1):
            u = t / h
            x = 18 + dx * u ** 1.3 + math.sin(i * 2 + u * 3) * .8
            low = t < 13
            p.put(f, x, 33 - t, ('Y' if bare and low else 'M') if t < h - 6 else 'R' if t % 2 else 'O')
            if low:
                p.put(f, x + 1, 33 - t, 'O' if bare else 'K')
        for t in (h * .5, h * .72):                                # side twigs with a grey catkin
            x = 18 + dx * (t / h) ** 1.3
            d = 1 if i % 2 else -1
            p.line(f, x, 33 - t, x + 3 * d, 30 - t, 'M'); p.put(f, x + 3 * d, 29 - t, 'S')
p.save('willow')
