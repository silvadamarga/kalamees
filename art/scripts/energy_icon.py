#!/usr/bin/env python3
"""Energy bolt for the top bar (Silver, Dec 17: an energy meter). Writes art/png/energy.png (6x9)."""
import os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
C = {'Y': (0xf2, 0xc4, 0x6a, 255), 'W': (0xf4, 0xf8, 0xfd, 255), 'O': (0xeb, 0xa0, 0x6a, 255), '.': (0, 0, 0, 0)}
rows = ["...YY.",
        "..YW..",
        ".YWY..",
        "YYYYYO",
        "..YYO.",
        "..YO..",
        ".YO...",
        ".O....",
        "O....."]
im = Image.new('RGBA', (6, len(rows)))
for y, r in enumerate(rows):
    for x, ch in enumerate(r):
        im.putpixel((x, y), C[ch])
im.save(os.path.join(HERE, '..', 'png', 'energy.png'))
print('energy.png')
