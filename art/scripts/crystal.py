"""The glowing crystal the winter's first werewolf leaves (Dec 26): the light of the headlamp, as warm as its beam. Writes art/png/i_crystal.png."""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'W': 'fff6d8', 'Y': 'ffd75e', 'O': 'e8923a', 'R': '9a4a24'}
ROWS = ["....KK.....",
        "...KWYK....",
        "..KWWYOK...",
        "..KWWYOKKK.",
        "..KWWYOKWOK",
        "KKKWWYOKYOK",
        "KWKWWYOKYOK",
        "KYKWWYOKYRK",
        "KYKWYYOKYRK",
        "KOKYYORKORK",
        ".KKKKKKKKK."]
im = np.zeros((len(ROWS), len(ROWS[0]), 4), np.uint8)
for y, r in enumerate(ROWS):
    for x, ch in enumerate(r):
        if ch != '.':
            im[y, x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(im, 'RGBA').save(os.path.join(PNG, 'i_crystal.png'))
print('i_crystal.png')
