#!/usr/bin/env python3
"""The treasure of the bird's nest maps (Silver, Dec 24): the chest you dig up and Kalev's golden hatchet.

png/chest.png    18x13, open, half in the ground, bottom row = the ground line
png/hatchet.png  13x13, the hatchet as it rises out of the chest
png/axe.png      6 frames of 48x48: the golden blade for each frame of the chop animation, drawn over it. Made from
                 the axe's own pixels in anim_atlas.png, so run this again if anim.py's chop changes.
Run: python3 art/scripts/treasure.py
"""
import json
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'M': '4a2f22', 'O': 'c79a62', 'Y': 'f2c46a', 'H': 'fddc8c', 'D': 'f07f34', 'o': '94522e', 'W': 'f4f8fd'}


def draw(rows, name):
    w = len(rows[0])
    im = np.zeros((len(rows), w, 4), np.uint8)
    for y, r in enumerate(rows):
        assert len(r) == w, (name, y, len(r))
        for x, ch in enumerate(r):
            if ch != '.':
                im[y, x] = [int(C[ch][i:i + 2], 16) for i in (0, 2, 4)] + [255]
    Image.fromarray(im, 'RGBA').save(os.path.join(PNG, name))


draw(["..KKKKKKKKKKKKKK..",
      ".KooYooooooooYooK.",
      ".KooYooooooooYooK.",
      ".KMMYMMMMMMMMYMMK.",
      ".KKKKKKKKKKKKKKKK.",
      ".KHYHYYWYHYYHYWYK.",
      ".KYYYDYYYYDYYYYYK.",
      "KKKKKKKKKKKKKKKKKK",
      "KooYoooKYYKoooYooK",
      "KooYoooKDDKoooYooK",
      "KMMYMMMMKKMMMMYMMK",
      "KMMYMMMMMMMMMMYMMK",
      "KKKKKKKKKKKKKKKKKK"], 'chest.png')
draw([".......KKKK..",
      "......KHHYYK.",
      ".....KHWYYYDK",
      "....KHHYYYDDK",
      "....KYYYYDDK.",
      ".....KYYKKKK.",
      ".....KKOKYK..",
      "....KOOKKK...",
      "...KOoK......",
      "..KOoK.......",
      ".KOoK........",
      "KOoK.........",
      "KKK.........."], 'hatchet.png')

m = json.load(open(os.path.join(PNG, 'anim_atlas.json')))['anims']['chop']
a = np.array(Image.open(os.path.join(PNG, 'anim_atlas.png')).convert('RGBA'))[m['y']:m['y'] + m['h'], :m['w'] * m['n']]
GOLD = {'c3d4ea': 'Y', 'f4f8fd': 'H', '7d9ac4': 'D'}
out = np.zeros_like(a)
for y in range(a.shape[0]):
    for x in range(a.shape[1]):
        fx = x % m['w']
        if a[y, x, 3] < 128 or (13 <= y <= 15 and 16 <= fx <= 22):   # the hat's bobble is not the axe
            continue
        g = GOLD.get('%02x%02x%02x' % tuple(a[y, x, :3]))
        if g:
            out[y, x] = [int(C[g][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(out, 'RGBA').save(os.path.join(PNG, 'axe.png'))
print('chest.png, hatchet.png, axe.png')
