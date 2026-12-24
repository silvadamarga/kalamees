#!/usr/bin/env python3
"""Kalev's things from the treasure chests (Silver, Dec 24).

png/i_thermos.png: 8x16 red flask with a steel cup for a lid. Drawn 1x in the pack, 3x on its card.
png/i_mittens.png: 15x10, a pair of red knitted mittens, over the open chest.
Base palette only. Run: python3 art/scripts/kalev.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'I': '7d9ac4', 'S': 'c3d4ea', 'W': 'f4f8fd', 'M': '4a2f22', 'O': 'eba06a', 'Y': 'f2c46a', 'R': 'd9573a', 'L': '8a88b4'}
THERMOS = [".KKKKKK.",
        ".KSWSIK.",
        ".KSWSIK.",
        ".KSWSIK.",
        "KLLLLLLK",
        "KRORRRMK",
        "KRORRRMK",
        "KYYYYYYK",
        "KRORRRMK",
        "KRORRRMK",
        "KRORRRMK",
        "KRORRRMK",
        "KYYYYYYK",
        "KRORRRMK",
        "KSSSSIIK",
        ".KKKKKK."]
MITTENS = [".KKKK.....KKKK.",
           "KRRRRK...KRRRRK",
           "KRWRRK...KRRWRK",
           "KWRWRKK.KKRWRWK",
           "KRWRRRRKRRRRWRK",
           "KRRRRRRKRRRRRRK",
           "KRRRRKK.KKRRRRK",
           ".KWWWK...KWWWK.",
           ".KSSSK...KSSSK.",
           "..KKK.....KKK.."]


def save(name, rows):
    w = len(rows[0])
    im = np.zeros((len(rows), w, 4), np.uint8)
    for y, r in enumerate(rows):
        assert len(r) == w, (name, y, len(r))
        for x, ch in enumerate(r):
            if ch != '.':
                im[y, x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
    Image.fromarray(im, 'RGBA').save(os.path.join(PNG, name))
    print(name, '%dx%d' % (w, len(rows)))


save('i_thermos.png', THERMOS)
save('i_mittens.png', MITTENS)
