"""The werewolf's fang (Dec 25): a bit of blood at the root, curving down to the tip. Writes art/png/i_fang.png."""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'W': 'f4f8fd', 'S': 'c3d4ea', 'B': '7d9ac4', 'R': 'c0392f', 'O': 'c79a62'}
ROWS = ["..KKKKK.",
        ".KRORRSK",
        "KOWWWSBK",
        "KWWWSSBK",
        "KWWWSBK.",
        "KWWSSBK.",
        "KWWSBK..",
        ".KWSBK..",
        ".KWWK...",
        "..KWK...",
        "...K...."]
im = np.zeros((len(ROWS), len(ROWS[0]), 4), np.uint8)
for y, r in enumerate(ROWS):
    for x, ch in enumerate(r):
        if ch != '.':
            im[y, x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(im, 'RGBA').save(os.path.join(PNG, 'i_fang.png'))
print('i_fang.png')
