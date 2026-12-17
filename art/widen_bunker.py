#!/usr/bin/env python3
"""world_v5.png -> world_v6.png: the bunker gets two more bays (INS px) on its right
end, and a workbench with tools is painted into them.

Rows above the dirt reuse a 16-px strip of sky/snow (keeps the 4-px dither phase),
the bunker rows reuse the clean bay at x 467..504 (window and bed rows swapped for
plain planks of the same board phase), rows below reuse the dirt under that bay.
Run: python3 art/widen_bunker.py
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, 'png')
INS, AT = 76, 505             # inserted width, insert column (right after the last bay post)
B0, B1 = 467, 505             # one bay: interior 467..501 + post 502..504 (38 px)
PAL = {'K': '0b1020', 'b': '1d2a4f', 'B': '3b4f80', 'L': '8a88b4', 'I': '7d9ac4', 'S': 'c3d4ea', 'W': 'f4f8fd',
       'O': 'eba06a', 'M': '4a2f22', 'R': 'd9573a', 'Y': 'f2c46a'}
C = {k: np.array([int(v[i:i + 2], 16) for i in (0, 2, 4)], np.uint8) for k, v in PAL.items()}

src = np.array(Image.open(os.path.join(PNG, 'world_v5.png')).convert('RGB'))
H, W, _ = src.shape

bay = src[:, B0:B1].copy()
bay[84:104, 0:35] = src[111:131, B0:B0 + 35]   # window rows -> planks 27 rows lower (board pitch 9)
bay[137:152, 0:35] = src[110:125, B0:B0 + 35]  # bed rows -> planks 27 rows higher
strip = np.concatenate([bay, bay], axis=1)
sky = src[:, 489:505]
for r in range(0, 56):
    strip[r] = np.concatenate([sky[r]] * 5, axis=0)[:INS]
out = np.concatenate([src[:, :AT], strip, src[:, AT:]], axis=1)


def put(x, y, rows):
    """Paint rows of palette letters at (x, y); '.' = keep."""
    for j, row in enumerate(rows):
        for i, ch in enumerate(row):
            if ch != '.':
                out[y + j, x + i] = C[ch]


X = AT  # new bays: interior 505..539, post 540..542, interior 543..577, post 578..580
# Pegboard rail with tools (wall, rows 88..112)
put(X + 6, 88, ['K' * 64, 'O' * 64, 'M' * 64])
# hammer
put(X + 10, 91, ['.KK.', 'KMMK', 'KMMK', 'KOMK', 'KOMK', 'KOMK', 'KOMK', 'KOMK', 'KOMK', 'KOMK', 'KKKK'])
put(X + 7, 91, ['KKKKKKKKKK', 'KISSSSSSIK', 'KKKKKKKKKK'])
# saw
put(X + 20, 91, ['KKKKK.............',
                 'KOOOKKKKKKKKKKKKKK',
                 'KOMOKSSSSSSSSSSSSK',
                 'KOOOKSWSSSSSSSSSIK',
                 'KKKKKSSSSSSSSSSIK.',
                 '....KISSSSSSSSIK..',
                 '....KKIKIKIKIKK...',
                 '.....K.K.K.K.K....'])
# axe
put(X + 44, 91, ['.KKKKK', 'KISSSK', 'KWSSIK', 'KISSIK', '.KKOK.', '...OK.', '...OK.', '...OK.',
                 '...OK.', '...OK.', '...OK.', '...MK.', '...KK.'])
# drill bit (auger) and spare tip-up flag
put(X + 54, 91, ['.KK.', 'KIIK', 'KSIK', 'KISK', 'KSIK', 'KISK', 'KSIK', 'KISK', 'KSIK', '.KK.'])
put(X + 61, 91, ['KK...', 'KRRK.', 'KRRRK', 'KRRK.', 'KK...', 'KO...', 'KO...', 'KO...', 'KO...', 'KK...'])
# shelf with lure box and jar
put(X + 8, 108, ['.....KKKKKKK..KKKK', '.....KRYRYRK..KYYK', '.....KYRYRYK..KOOK', 'KKKKKKKKKKKKKKKKKKKKKKKK',
                 'OOOOOOOOOOOOOOOOOOOOOOOO', 'MKKMMMMMMMMMMMMMMMMMMKKM', '.K..................K..'])
# Workbench: top y 126..129, legs to the floor (151), lower shelf at 142
bx, bw = X + 4, 66
put(bx, 125, ['K' * bw, 'K' + 'Y' * (bw - 2) + 'K', 'K' + 'O' * (bw - 2) + 'K', 'K' + 'M' * (bw - 2) + 'K', 'K' * bw])
for lx in (bx + 3, bx + bw - 8):
    for y in range(130, 152):
        put(lx, y, ['KOMK'])
for y in range(141, 144):
    put(bx + 3, y, ['K' + ('O' if y == 142 else 'M') * (bw - 8) + 'K'])
# vise on the left end
put(bx + 2, 116, ['..KKKKKK', '..KISSIK', '..KISSIK', 'KKKKKKKKKK', 'KIISSSSIIK', 'KKKKKKKKKK', '...KIIK...',
                  '...KIIK...', '...KKKK...'])
# plank in the vise and shavings, a half-carved lure and logs on the lower shelf
put(bx + 10, 120, ['KKKKKKKKKKKKKKKK', 'KYOYOYOYOYOYOYOK', 'KKKKKKKKKKKKKKKK'])
put(bx + 30, 123, ['.Y..O.Y', 'Y.O..Y.'])
put(bx + 44, 121, ['.KKKK..', 'KRYRYKK', '.KKKK..'])
for i, lx in enumerate((bx + 14, bx + 24, bx + 34)):
    put(lx, 135, ['.KKKKKKK.', 'KOMMMMMOK', 'KYOMOMOYK', 'KOMMMMMOK', '.KKKKKKK.'])

Image.fromarray(out).save(os.path.join(PNG, 'world_v6.png'))
print('world_v6.png', out.shape[1], 'x', out.shape[0])
