#!/usr/bin/env python3
"""raven_fly.png (4 frames of 28 x 26: the raven on its way up to the radio's aerial and back), the small picture made from the HD one (art/hd/beings.py):
each 2 x 2 becomes the base colour it has most of. The raven on the snow is art/scripts/ideas_extra.py's.
Silver, Dec 30: "make the crow fly on top of the radio antenna and sit there occasionally".
Run: python3 art/scripts/raven.py   (then art/hd.py)"""
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
sys.path.insert(0, os.path.join(HERE, '..'))
from hd import beings  # noqa: E402
from hd.pen import strip  # noqa: E402

P = np.array([[int(v[i:i + 2], 16) for i in (0, 2, 4)] for v in ('0b1020', '1d2a4f', '3b4f80', '8a88b4')])
W, H, N = 28, 26, 4
a = strip(beings.raven_fly, W, H)(np.zeros((H, W * N, 4), np.uint8), N)
b = a.reshape(H, 2, W * N, 2, 4).swapaxes(1, 2).reshape(H, W * N, 4, 4).astype(int)
out = np.zeros((H, W * N, 4), np.uint8)
for y, x in zip(*np.nonzero((b[..., 3] > 0).sum(-1) >= 2)):
    c = b[y, x][b[y, x][:, 3] > 0][:, :3]
    out[y, x] = (*P[np.bincount(((c[:, None] - P) ** 2 * (2, 4, 1)).sum(-1).argmin(-1)).argmax()], 255)
Image.fromarray(out).save(os.path.join(PNG, 'raven_fly.png'))
