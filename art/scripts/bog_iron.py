#!/usr/bin/env python3
"""bog_iron.png (10 x 8, a lump of bog iron) and iron_pit.png (4 frames of 28 x 14: the pit after one, two and three spadefuls, with what came out of it
beside it, and the bare patch it leaves till the iron is back), the small pictures made from the HD ones (art/hd/things.py): each 2 x 2 becomes the base colour it has most of.
Silver, Dec 30: "add a few more close to surface iron balls and add dig option and animation".
Run: python3 art/scripts/bog_iron.py   (then art/hd.py)"""
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
sys.path.insert(0, os.path.join(HERE, '..'))
from hd import things  # noqa: E402

P = np.array([[int(v[i:i + 2], 16) for i in (0, 2, 4)] for v in ('0b1020', '2e1c14', '4a2f22', '5c3c26', '7c5634', 'eba06a', '2f421c')])


def small(draw, w, h, n):
    a = things.strip(draw, w, h)(np.zeros((h, w * n, 4), np.uint8), n)
    b = a.reshape(h, 2, w * n, 2, 4).swapaxes(1, 2).reshape(h, w * n, 4, 4).astype(int)
    out = np.zeros((h, w * n, 4), np.uint8)
    for y, x in zip(*np.nonzero((b[..., 3] > 0).sum(-1) >= 2)):
        c = b[y, x][b[y, x][:, 3] > 0][:, :3]
        out[y, x] = (*P[np.bincount(((c[:, None] - P) ** 2 * (2, 4, 1)).sum(-1).argmin(-1)).argmax()], 255)
    return Image.fromarray(out)


small(things.bog_iron, 10, 8, 1).save(os.path.join(PNG, 'bog_iron.png'))
small(things.iron_pit, 28, 14, 4).save(os.path.join(PNG, 'iron_pit.png'))
