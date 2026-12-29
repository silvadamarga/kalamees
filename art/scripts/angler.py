#!/usr/bin/env python3
"""The angler in the game (Dec 29, Silver: the old original one): every pose of anim.py, drawn into art/png/people. Only the dark
lines inside him are softened, each to a dark shade of the piece it lies in (soft_lines); the outline round him stays.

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
GOLD = {'c3d4ea': 'f2c46a', 'f4f8fd': 'fddc8c', '7d9ac4': 'f07f34'}


def strips(look):
    a = ideas.load_anim(look)['anims']
    return {n: np.concatenate([np.asarray(c, np.uint8) for c in a[n]['cells']], axis=1) for n in ideas.ANGLER}


# The pieces of him: 1-5 as in the part maps, 6 his skin, 7 the hat's brim. LINE: the dark lines in each (1-5 also in art/export.py PART_LINE)
LINE = {1: '7e2316', 2: '222644', 3: 'a85f30', 4: '2e1c14', 5: '131425', 6: '96735e', 7: '2e1c14'}
rgb = lambda h: list(bytes.fromhex(h))
BLACK, SKIN, BROWN = rgb('0b1020'), rgb('eba06a'), rgb('4a2f22')


def soft_lines(a, part):
    """Colour the black pixels of one frame that have no air beside them; they join the part map too."""
    h, w = part.shape
    solid, black = a[..., 3] > 0, np.all(a[..., :3] == BLACK, axis=2)
    piece = part.astype(int)
    hat = np.argwhere(part == 1)
    if len(hat):
        top, (x0, x1) = hat[:, 0].min(), (hat[:, 1].min(), hat[:, 1].max())
        for y, x in np.argwhere(solid & (part == 0)):
            c = list(a[y, x, :3])
            if c == SKIN and abs(y - top) < 16:
                piece[y, x] = 6
            elif c == BROWN and y - top < 6 and x0 <= x <= x1:
                piece[y, x] = 7
    for y, x in np.argwhere(solid & black):
        near = [(y + j, x + i) for j, i in ((0, -1), (0, 1), (-1, 0), (1, 0))]
        if not all(0 <= j < h and 0 <= i < w and solid[j, i] for j, i in near):
            continue                                        # the outline
        own = [piece[q] for q in near if piece[q]]
        if not own or own.count(6) >= 3:                    # inside a boot or a tool; the eye
            continue
        k = 5 if {2, 5} <= set(own) else 2 if {2, 3} <= set(own) else max(sorted(set(own)), key=own.count)
        a[y, x, :3] = rgb(LINE[k])
        part[y, x] = k if k < 6 else 0


base = strips({})
parts = {n: np.zeros(a.shape[:2], np.uint8) for n, a in base.items()}
for i, look in enumerate(PARTS):
    for n, a in strips(look).items():
        parts[n][np.any(a != base[n], axis=2) & (parts[n] == 0)] = i + 1
plain = base['chop'].copy()
for n in base:
    for x in range(0, base[n].shape[1], 48):
        soft_lines(base[n][:, x:x + 48], parts[n][:, x:x + 48])
f = os.path.join(OUT, 'people.json')
people = json.load(open(f))
for n, a in base.items():
    Image.fromarray(a, 'RGBA').save(os.path.join(OUT, n + '.png'))
    Image.fromarray(parts[n], 'L').save(os.path.join(OUT, n + '_part.png'))
    people['frames'][n] = a.shape[1] // 48
people['frames']['axe'] = plain.shape[1] // 48
json.dump(people, open(f, 'w'), indent=1, sort_keys=True)
axe = np.zeros_like(plain)
for y, x in zip(*np.nonzero(np.any(strips({'axe': ['Q1', 'Q2', 'Q3']})['chop'] != plain, axis=2))):
    axe[y, x] = [*bytes.fromhex(GOLD[bytes(plain[y, x, :3]).hex()]), 255]
Image.fromarray(axe, 'RGBA').save(os.path.join(OUT, 'axe.png'))
ideas.shutil.rmtree(ideas.workdir(), ignore_errors=True)
print(len(base), 'strips')
