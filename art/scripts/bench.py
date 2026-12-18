"""The little bench in front of the fireplace (Silver, Dec 18): the angler sits on it after standing
still by the stove for a moment (the 'sit' animation in anim.py). 18 x 6, anchor (9, 5) = floor row.
Writes art/png/bench.png."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
C = {'.': None, 'M': '#4a2f22', 'T': '#b07a45', 'F': '#7a4a2c', 'D': '#5c3820'}
ROWS = [
    'MMMMMMMMMMMMMMMMMM',
    'MTTTTTTTTTTTTTTTTM',
    'MFFFFFFFFFFFFFFFFM',
    '.MDDMMMMMMMMMMDDM.',
    '.MDDM........MDDM.',
    '.MDDM........MDDM.',
]
a = np.zeros((len(ROWS), len(ROWS[0]), 4), np.uint8)
for y, r in enumerate(ROWS):
    for x, ch in enumerate(r):
        if C[ch]:
            a[y, x] = [int(C[ch][i:i + 2], 16) for i in (1, 3, 5)] + [255]
Image.fromarray(a).save(os.path.join(PNG, 'bench.png'))
print('bench.png', a.shape[1], 'x', a.shape[0])
