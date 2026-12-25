#!/usr/bin/env python3
"""The treasure of the bird's nest maps (Silver, Dec 24): the chest you dig up and Kalev's golden hatchet.

png/chest.png    18x13, open, half in the ground, bottom row = the ground line
png/hatchet.png  13x13, the hatchet as it rises out of the chest
png/axe.png      8 frames of 48x48: the golden blade for each frame of the chop animation, drawn over it. Made from
                 anim.py's chop, so run this again if that changes.
Run: python3 art/scripts/treasure.py
"""
import os
import shutil
import sys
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

# the blade is what changes when anim.py draws the axe in another steel
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import ideas   # noqa: E402


def chop(look):
    return np.concatenate([np.asarray(getattr(c, 'a', c), np.uint8) for c in ideas.load_anim(look)['anims']['chop']['cells']], axis=1)


a, other = chop({}), chop({'axe': ['Q1', 'Q2', 'Q3']})
shutil.rmtree(ideas.workdir(), ignore_errors=True)
GOLD = {'c3d4ea': 'Y', 'f4f8fd': 'H', '7d9ac4': 'D'}
out = np.zeros_like(a)
for y, x in zip(*np.nonzero(np.any(a != other, axis=2))):
    g = GOLD['%02x%02x%02x' % tuple(a[y, x, :3])]
    out[y, x] = [int(C[g][i:i + 2], 16) for i in (0, 2, 4)] + [255]
Image.fromarray(out, 'RGBA').save(os.path.join(PNG, 'axe.png'))
print('chest.png, hatchet.png, axe.png')
