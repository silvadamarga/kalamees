#!/usr/bin/env python3
"""The bear suit's hood (Silver, Dec 18: "a whole new look, like a real bear fur costume").
Like the bear skins of the Romanian bear dancers: the bear's head is worn on top of the head, its
upper jaw and teeth over the forehead so the face shows under it. game.c recolours the clothes
into fur and puts this on the angler's hat (suit_head.png, 19 x 12, faces right; the bottom row
sits on the brow).
Run: python3 art/scripts/bear_suit.py"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png', 'people')
PAL = {'K': '0b1020', 'D': '2e1c14', 'M': '4a2f22', 'P': '7a4a2a', 'U': 'a8683a', 'T': 'c79a62',
       'W': 'f4f8fd', 'S': 'c3d4ea', 'Y': 'f2c46a'}
HOOD = [
    '..KKK..KKK.........',
    '.KMDMK.KMDMK.......',
    '.KMPMKKKMPMKK......',
    'KPPUUUUUUUUPPK.....',
    'KPUUTTUUUUUUUPK....',
    'KPUUUUUUUUUUUUPKKK.',
    'KPPUUUUKYKUUUUUUKKK',
    'KMPPPUUUKUUUUUUUKKK',
    'KMPPPPPPPPPPPPPPPKK',
    'KMMPPPPPPPMMMMMMMK.',
    '.KMMPPPKWKWKWKWK...',
    '..KKKKK.K.K.K.K....',
]
a = np.zeros((len(HOOD), len(HOOD[0]), 4), np.uint8)
for y, r in enumerate(HOOD):
    for x, ch in enumerate(r):
        if ch != '.':
            h = PAL[ch]
            a[y, x] = [int(h[i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(a).save(os.path.join(PNG, 'suit_head.png'))
Image.fromarray(a).resize((a.shape[1] * 8, a.shape[0] * 8), Image.NEAREST).save('/tmp/suit_head.png')
print('suit_head.png', a.shape[1], 'x', a.shape[0])
