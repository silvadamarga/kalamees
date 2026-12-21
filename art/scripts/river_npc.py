"""The river neighbour (Silver, Dec 22: no house, just an NPC): an old man with a green hat, a big white
beard and a red coat, standing on the river's east bank with a lantern and a tub of roe. He faces the
river (left). 4 frames: standing, breathing, a puff of breath, a raised lantern. 26 x 28, anchor (12, 27)
= his boots. Writes art/png/river_npc.png (frames side by side) and i_roe.png, the roe jar icon."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
PAL = dict(K='#0b1020', B='#1d2a4f', L='#8a88b4', I='#7d9ac4', S='#c3d4ea', W='#f4f8fd', O='#eba06a',
           G='#2f421c', g='#6f8a3a', M='#4a2f22', R='#d9573a', Y='#f2c46a')
PAL = {k: [int(v[i:i + 2], 16) for i in (1, 3, 5)] + [255] for k, v in PAL.items()}
W, H = 26, 28


def pic(rows):
    a = np.zeros((len(rows), max(map(len, rows)), 4), np.uint8)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.':
                a[y, x] = PAL[ch]
    return a


HEAD = pic([
    '....KKKKKK..',
    '...KggggGGK.',
    '..KggGGGGGGK',
    '..KgGGGGGGGK',
    'KKKKKKKKKKKK',
    'KSWSWSWSWSWK',
    '.KOOOOOOOMK.',
    '.KOKOOOOOMK.',
    'KOOOOOOWWWK.',
    'KROOWWWWWWK.',
    '.KWWWWWWWWK.',
    '.KWWWWWWWSK.',
    '..KWWWWWSK..',
])
BODY = pic([
    '..KRRWWWSRRK..',
    '.KRRRRWWRRRRK.',
    '.KRRRRMRRRRRK.',
    '.KRRRRMRRRRRK.',
    '.KRRRRMRRRRRK.',
    '.KMMMMYMMMMMK.',
    '.KRRRRMRRRRRK.',
    '.KRRRRMRRRRRK.',
    '.KSWSWSWSWSWK.',
    '..KBBBKKBBBK..',
    '..KBBBKKBBBK..',
    '.KKKKKKKKKKK..',
])
LANTERN = pic(['.KKK.', 'K...K', '.KKK.', 'KYWYK', 'KWYWK', 'KYWYK', '.KKK.'])
TUB = pic(['.KKKKKK.', 'KROYRORK', 'KMOMMOMK', 'KKKKKKKK', 'KMOMMOMK', '.KKKKKK.'])


def paste(c, a, x, y):
    m = a[..., 3] > 0
    c[y:y + a.shape[0], x:x + a.shape[1]][m] = a[m]


frames = []
for bob, up, breath in ((0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 2, 0)):
    c = np.zeros((H, W, 4), np.uint8)
    paste(c, TUB, 18, H - 6)
    paste(c, BODY, 5, H - 12)
    paste(c, HEAD, 6, 3 + bob)
    ly = 17 - up                                     # the arm and the lantern in front of him
    for x in range(3, 8):
        c[ly, x] = PAL['K']; c[ly + 1, x] = PAL['R']; c[ly + 2, x] = PAL['K']
    c[ly + 1, 2] = PAL['M']; c[ly + 1, 3] = PAL['M']
    paste(c, LANTERN, 0, ly + 2)
    if breath:
        for x, y in ((4, 11), (3, 10), (2, 10), (1, 9)):
            c[y, x] = PAL['S']
    frames.append(c)
Image.fromarray(np.concatenate(frames, 1)).save(os.path.join(PNG, 'river_npc.png'))
Image.fromarray(pic(['.KKKKKKK.', '.KSSSSSK.', 'KKKKKKKKK', 'KRORORORK', 'KORYRORYK', 'KRORORORK', 'KYRORYRRK', 'KRORORORK',
                     '.KKKKKKK.'])).save(os.path.join(PNG, 'i_roe.png'))
print('river_npc.png', W, 'x', H, 'x', len(frames))
