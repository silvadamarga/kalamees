#!/usr/bin/env python3
"""c_lair.png: the hollow in the cave's back wall behind the bear's bed, where it sleeps until you lay out fish.
game.c draws it under the heap of boughs (LAIR_X). The cave's own rock colours. Run: python3 art/scripts/lair.py"""
import math, os
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
HEX = {'K': '0b1020', 'r0': '15161f', 'r1': '1f2030', 'r2': '2d2e42', 'r3': '444560', 'r4': '5e5d78'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}
W, H = 72, 46
m = np.zeros((H, W, 4), np.uint8)
for x in range(W):
    u = (x - W / 2 + 0.5) / (W / 2)
    top = H - (H - 3) * math.sqrt(max(0, 1 - abs(u) ** 2.6)) + 1.6 * math.sin(x * 0.55) + 1.1 * math.sin(x * 1.3 + 2)
    for y in range(H):
        d = y - top
        if d < 0:
            continue
        side = min(x, W - 1 - x)
        if d < 1.2:
            c = 'r4' if 8 < x < 46 and x % 5 else 'r3'          # the lip, lit a little from the left
        elif d < 3.4 or side < 3:
            c = 'r3' if (x * 3 + y) % 7 < 2 else 'r2'
        elif d < 5.5 or side < 5:
            c = 'r1' if (x + y) % 2 else 'r2'
        elif d < 9 or side < 8:
            c = 'r0' if (x + y) % 2 else 'r1'
        else:
            c = 'K' if d > 13 or (x + y) % 2 else 'r0'
        m[y, x] = C[c]
Image.fromarray(m).save(os.path.join(HERE, '..', 'png', 'c_lair.png'))
print('c_lair.png', W, H)
