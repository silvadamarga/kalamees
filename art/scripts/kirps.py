"""The kirps in the water (Silver, Dec 23), one 11x11 frame each; the line comes down to column 5.
Frame order as in game.c kirp_look: the one you start with (willow leaf), the silver kirp (crescent
moon), BLOODWORM JIG (gold bead, red tails), SILVER MINNOW (a small fish hanging level), then the
silver kirp with 2 stars (a bigger moon with a gold star) and 3 stars (a full ring edged in gold, tails).

png/kirp.png   Run: python3 art/scripts/kirps.py, then art/export.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'B': '3b4f80', 'I': '7d9ac4', 'S': 'c3d4ea', 'W': 'f4f8fd', 'K': '0b1020', 'O': 'eba06a', 'R': 'd9573a', 'Y': 'f2c46a'}
KIRPS = [
    ['...I...', '..WSI..', '..WSI..', '.WWSSI.', '.WSSSI.', '.WSSII.', '..WSI..', '...I...', '...Y...'],
    ['...I...', '..WWS..', '.WSI...', 'WSI....', 'WSI....', 'WSI....', '.WSI...', '..WWS..', '...R...'],
    ['....I....', '...YWO...', '...YYO...', '....O....', '...RRR...', '..R.R.R..', '..R.R.R..', '.R..R..R.', '.....R...'],
    ['.....I.....', 'B...BBB....', 'BI.BBIIBB..', '.IIIISSSKW.', 'II.SSWWWW..', 'I...WWW....', '......R....'],
    ['....I....', '...WWWS..', '..WSI....', '.WSI..Y..', '.WSI.YYY.', '.WSI..Y..', '..WSI....', '...WWWS..', '....R....', '...R.R...'],
    ['.....I.....', '...YWWWY...', '..WWSISSY..', '.WWI....SY.', '.WSI.Y...S.', '.WSIYYY..S.', '.WSI.Y...S.', '.WWI....SY.', '..WWSISSY..',
     '...YRYRY...', '..R..R..R..'],
]
N = 11
out = np.zeros((N, N * len(KIRPS), 4), np.uint8)
for k, rows in enumerate(KIRPS):
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.':
                h = C[ch]
                out[y, k * N + N // 2 - len(r) // 2 + x] = [int(h[i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(out, 'RGBA').save(os.path.join(PNG, 'kirp.png'))
print('kirp.png', len(KIRPS), 'frames')
