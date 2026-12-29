#!/usr/bin/env python3
"""The wolf headdress (Silver, Dec 21: "and wolf headdress maybe"): the head of the wolf you shot,
worn over the hat like the bear suit's hood: pointed ears up, the burning eye, the snout and
upper teeth over the brow so the face shows under it. Same size and anchor as suit_head.png
(19 x 12, faces right, the bottom row sits on the brow), in the wolf's greys (art/scripts/hunt.py).
Run: python3 art/scripts/wolf_head.py"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png', 'people')
PAL = {'K': '0b1020', 'E': '38383c', 'D': '67666a', 'L': 'a19f9c', 'W': 'f4f8fd', 'Y': 'f2c46a'}
HOOD = [
    '..K....K...........',
    '.KEK..KEK..........',
    '.KLDK.KLDK.........',
    'KDLDDKDLDDK........',
    'KDDDDDDDDDDK.......',
    'KEDDDDDDDDDDKK.....',
    'KEDDDDDDYKDDDDKK...',
    'KEEDDDDDDDDLLLLLKK.',
    'KEEDDDDDDDLLLLLLLKK',
    'KEEEDDDDDLLLLLLLLKK',
    '.KEEEDDKWKWKWKWKK..',
    '..KKKKK.K.K.K.K....',
]
a = np.zeros((len(HOOD), len(HOOD[0]), 4), np.uint8)
for y, r in enumerate(HOOD):
    for x, ch in enumerate(r):
        if ch != '.':
            h = PAL[ch]
            a[y, x] = [int(h[i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(a).save(os.path.join(PNG, 'wolf_head.png'))
print('wolf_head.png', a.shape[1], 'x', a.shape[0])
