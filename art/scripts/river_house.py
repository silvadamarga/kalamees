"""The river neighbour's little house (Silver, Dec 22): a log cabin on the river's east bank, snow on its
roof, a lit window, a fish drying under the eaves. Two frames: the door shut, and the neighbour in the
doorway with a lantern (drawn when you are near). 52 x 42, anchor (26, 40) = the snow row.
Writes art/png/river_house.png (the frames side by side)."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
PAL = dict(K='#0b1020', B2='#1d2a4f', B1='#3b4f80', L='#8a88b4', I='#7d9ac4', S='#c3d4ea', W='#f4f8fd', O='#eba06a',
           G2='#2f421c', G1='#6f8a3a', M='#4a2f22', R='#d9573a', Y='#f2c46a')
PAL = {k: [int(v[i:i + 2], 16) for i in (1, 3, 5)] + [255] for k, v in PAL.items()}
W, H = 52, 42


def frame(is_open):
    a = np.zeros((H, W, 4), np.uint8)

    def rect(x0, y0, x1, y1, c):
        a[max(0, y0):y1 + 1, max(0, x0):x1 + 1] = PAL[c]

    def put(x, y, c):
        if 0 <= x < W and 0 <= y < H:
            a[y, x] = PAL[c]

    # stone chimney, left; its snow cap (the game's smoke rises from it)
    rect(11, 3, 17, 16, 'K'); rect(12, 5, 16, 16, 'B1')
    for x, y in ((12, 7), (15, 7), (13, 10), (16, 10), (12, 13), (15, 13)):
        put(x, y, 'L'); put(x, y + 1, 'B2')
    rect(11, 2, 17, 3, 'W'); rect(11, 4, 17, 4, 'S')
    # log walls: 4 px logs, light on top, their round ends at the corners
    rect(6, 19, 45, 40, 'K')
    for i, y in enumerate(range(20, 40, 4)):
        rect(7, y, 44, y + 2, 'M')
        for x in range(7, 45):
            if (x * 7 + i * 13) % 11 < 6:
                put(x, y, 'O' if (x * 5 + i * 3) % 7 == 0 else 'M')
        for ex in (4, 45):
            rect(ex, y - 1, ex + 2, y + 2, 'K'); rect(ex, y, ex + 2, y + 1, 'O'); put(ex + 1, y + 1, 'M')
    # the roof: a low gable, dark boards at the edge, thick snow
    for i in range(12):
        y, x0, x1 = 8 + i, 24 - 2 * i, 27 + 2 * i
        if y >= 8:
            rect(x0 - 1, y, x1 + 1, y, 'W' if i < 9 else 'S')
    for x in range(1, W - 1):
        rect(x, 19, x, 19 + (1 if x % 5 in (0, 1) else 0), 'S' if x % 3 else 'I')
    for i in range(12):
        for x in range(24 - 2 * i, 28 + 2 * i):
            if 3 < i < 11 and (x * 3 + i * 5) % 13 == 0:
                put(x, 8 + i, 'S')
    rect(12, 5, 16, 11, 'B1'); rect(11, 4, 11, 12, 'K'); rect(17, 4, 17, 10, 'K'); put(14, 7, 'L'); put(13, 10, 'L')
    rect(2, 20, 49, 20, 'M')
    for x in range(1, W - 1, 4):
        put(x, 21, 'S')                                  # icicles
    # window, lit, right
    rect(32, 24, 41, 33, 'K'); rect(33, 25, 40, 32, 'Y')
    rect(36, 25, 37, 32, 'M'); rect(33, 28, 40, 28, 'M')
    put(33, 25, 'W'); put(38, 25, 'W'); rect(31, 34, 42, 34, 'W'); rect(31, 35, 42, 35, 'S')
    # door
    rect(17, 23, 28, 40, 'K')
    if is_open:
        rect(18, 24, 27, 40, 'O'); rect(19, 24, 26, 25, 'Y'); rect(18, 24, 18, 40, 'M'); rect(27, 24, 27, 40, 'M')
        # the river neighbour: green hat, white beard, brown coat, a lantern
        rect(20, 25, 25, 27, 'G2'); rect(20, 25, 24, 25, 'G1'); rect(19, 28, 26, 28, 'K')
        rect(20, 29, 25, 31, 'O'); put(21, 29, 'K'); put(24, 29, 'K'); rect(20, 31, 25, 33, 'W'); rect(21, 34, 24, 34, 'S')
        rect(19, 34, 20, 39, 'R'); rect(25, 34, 26, 39, 'R'); rect(20, 35, 25, 39, 'R'); rect(22, 35, 22, 39, 'M')
        rect(20, 40, 21, 40, 'K'); rect(24, 40, 25, 40, 'K')
        rect(28, 34, 30, 37, 'K'); put(29, 35, 'W'); put(29, 36, 'Y'); put(28, 35, 'Y'); put(30, 35, 'Y'); put(29, 33, 'K')
    else:
        rect(18, 24, 27, 40, 'M')
        for x in (20, 23, 26):
            rect(x, 24, x, 40, 'K')
        rect(18, 27, 27, 27, 'B2'); rect(18, 36, 27, 36, 'B2'); put(26, 32, 'Y')
    # a fish drying on a string under the eaves, left
    put(10, 21, 'S'); put(10, 22, 'S')
    for y, x0, x1, c in ((23, 9, 11, 'K'), (24, 9, 11, 'I'), (25, 8, 11, 'S'), (26, 8, 11, 'S'), (27, 9, 11, 'S'), (28, 9, 10, 'I'), (29, 9, 11, 'B1')):
        rect(x0, y, x1, y, c)
    rect(3, 40, 48, 40, 'S'); rect(1, 41, 50, 41, 'W')   # snow drifted against the wall
    rect(17, 40, 28, 40, 'I')
    return a


Image.fromarray(np.concatenate([frame(0), frame(1)], 1)).save(os.path.join(PNG, 'river_house.png'))
print('river_house.png', W, 'x', H, 'x 2')

# roe jar icon for the pack and the river shop: 9 x 9
ROE = ['.KKKKKKK.', '.KSSSSSK.', 'KKKKKKKKK', 'KRORORORK', 'KORYRORYK', 'KRORORORK', 'KYRORYRRK', 'KRORORORK', '.KKKKKKK.']
r = np.zeros((9, 9, 4), np.uint8)
for y, row in enumerate(ROE):
    for x, ch in enumerate(row):
        if ch != '.':
            r[y, x] = PAL[ch]
Image.fromarray(r).save(os.path.join(PNG, 'i_roe.png'))
