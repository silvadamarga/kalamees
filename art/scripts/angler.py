#!/usr/bin/env python3
"""The angler in the game (Dec 29, Silver: the old, cleaner one back): every pose of anim.py, drawn into art/png/people.

png/people/NAME.png       his strip
png/people/NAME_part.png  what each pixel is: 0 nothing the player can colour, 1 hat, 2 coat, 3 scarf, 4 mittens, 5 trousers.
                          Found by drawing him again with that piece in another colour.
png/people/axe.png        the golden blade for each frame of the chop, drawn over it
Run: python3 art/scripts/angler.py, then art/sleep.py (his head on the pillow) and art/export.py (the build scripts do that one).
"""
import json
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
import ideas   # noqa: E402

OUT = os.path.join(HERE, '..', 'png', 'people')
P = 'Q3'       # a colour none of his clothes has
PARTS = [{'hl': {'R': P, 's': P}}, {'coat': P, 'coat_d': P}, {'scarf': P, 'scarf_end': P, 'hl': {'Y': P}}, {'mitt': P}, {'legs': P}]
NAMES = ideas.ANGLER + ['turn', 'cold']      # the last two are not in the atlas
GOLD = {'c3d4ea': 'f2c46a', 'f4f8fd': 'fddc8c', '7d9ac4': 'f07f34'}


def strips(look):
    a = ideas.load_anim(look)['anims']
    return {n: np.concatenate([np.asarray(c, np.uint8) for c in a[n]['cells']], axis=1) for n in NAMES}


base = strips({})
parts = {n: np.zeros(a.shape[:2], np.uint8) for n, a in base.items()}
for i, look in enumerate(PARTS):
    for n, a in strips(look).items():
        parts[n][np.any(a != base[n], axis=2) & (parts[n] == 0)] = i + 1
f = os.path.join(OUT, 'people.json')
people = json.load(open(f))
for n, a in base.items():
    Image.fromarray(a, 'RGBA').save(os.path.join(OUT, n + '.png'))
    Image.fromarray(parts[n], 'L').save(os.path.join(OUT, n + '_part.png'))
    people['frames'][n] = a.shape[1] // 48
json.dump(people, open(f, 'w'), indent=1, sort_keys=True)
axe = np.zeros_like(base['chop'])
for y, x in zip(*np.nonzero(np.any(strips({'axe': ['Q1', 'Q2', 'Q3']})['chop'] != base['chop'], axis=2))):
    axe[y, x] = [*bytes.fromhex(GOLD[bytes(base['chop'][y, x, :3]).hex()]), 255]
Image.fromarray(axe, 'RGBA').save(os.path.join(OUT, 'axe.png'))
ideas.shutil.rmtree(ideas.workdir(), ignore_errors=True)
print(len(base), 'strips')
