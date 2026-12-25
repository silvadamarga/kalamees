"""The river neighbour's boat (Silver, Dec 25): a haabjas, an aspen dugout, left on the bank for the winter. It is full of snow
and a drift has buried its stern; the bow and an oar stick out. Writes art/png/boat.png; the last row is on the ground."""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {k: [int(v[i:i + 2], 16) for i in (0, 2, 4)] + [255] for k, v in
     {'K': '0b1020', 'W': 'f4f8fd', 'S': 'c3d4ea', 'B': '7d9ac4', 'M': '4a2f22', 'o': '94522e', 'O': 'c79a62'}.items()}
W, H, X0, X1 = 48, 19, 1, 45                      # the hull from X0 to X1
im = np.zeros((H, W, 4), np.uint8)


def dot(x, y, k):
    if 0 <= x < W and 0 <= y < H:
        im[y, x] = C[k]


def rim(x):                                       # low in the middle, the ends turned up
    u = abs(x - (X0 + X1) / 2) / ((X1 - X0) / 2)
    return int(round(11 - 5 * u ** 2.6))


def keel(x):
    u = abs(x - (X0 + X1) / 2) / ((X1 - X0) / 2)
    return int(round(18 - 9 * u ** 5))


for i in range(15):                               # the oar, leaning out over the side: the blade up
    x, y = 25 + i // 2, 13 - i
    for d, k in ((-1, 'K'), (0, 'O'), (1, 'K')):
        dot(x + d, y, k)
for y in range(0, 5):
    for d, k in ((-2, 'K'), (-1, 'O'), (0, 'O'), (1, 'o'), (2, 'K')):
        dot(31 + d + (y < 2), y, k)
for d in range(-1, 3):
    dot(31 + d, 0, 'W')                           # a cap of snow on it
for x in range(X0 + 4, X1 - 3):                   # snow heaped in the hollow
    top = rim(x) - 1 - int(round(3 * np.sin(np.pi * (x - X0 - 4) / (X1 - X0 - 8)))) - (x % 11 == 3)
    for y in range(top, rim(x) + 1):
        dot(x, y, 'W' if y < rim(x) - 1 or x % 3 else 'S')
for x in range(X0, X1 + 1):
    a, b = rim(x), keel(x)
    for y in range(a, b + 1):
        v = (y - a) / max(1, b - a)
        dot(x, y, 'K' if y == b or x in (X0, X1) else 'O' if y == a else 'M' if y == a + 1 or v > .75 else 'o')
    if x % 13 == 6:                               # cracks along the grain
        for d in range(5):
            if a + 4 < keel(min(x + d, X1)) - 1:
                dot(x + d, a + 4, 'M')
for x in range(0, 4):
    dot(X0 + x, rim(X0 + x) - 1, 'W')             # snow on the bow's tip
for x in range(W):                                # the drift against it, deep at the stern
    t = x / (W - 1)
    top = int(round(17 - 9.5 * max(0, t - .3) ** 1.1 / .7 ** 1.1 + (x % 7 == 2)))
    if x > 42:
        top += (x - 42) * 2
    if x < 3:
        top = 18
    for y in range(top, H):
        if im[y, x, 3] or y > 12 or x > 30:
            dot(x, y, 'S' if y == top + 2 and x % 4 < 2 or y > 16 and x % 5 == 1 else 'W')
Image.fromarray(im, 'RGBA').save(os.path.join(PNG, 'boat.png'))
print('boat.png', W, 'x', H)
