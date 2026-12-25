#!/usr/bin/env python3
"""The libahunt, the werewolf behind the cave bear's den (Dec 25). It walks on its hind legs. Faces right, 5 frames of
48 x 52, anchor (24, 51): libahunt.png stand, run 1, run 2, swipe, and lying dead. The wolf's greys (art/scripts/hunt.py)
and palette colours. Run: python3 art/scripts/libahunt.py"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
HEX = {'K': '0b1020', 'E': '38383c', 'D': '67666a', 'L': 'a19f9c', 'W': 'f4f8fd', 'Y': 'f2c46a', 'R': 'd9573a'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}
W, H = 48, 52


def beast(legs, arm_back, arm_front, dy=0, mouth=0, tail=1):
    im = Image.new('L', (W, H), 0); d = ImageDraw.Draw(im)
    s = lambda pts: [(x, y + dy) for x, y in pts]
    if tail: d.line(s([(16, 32), (9, 36), (4, 33)]), fill=1, width=3)                    # tail
    d.line(s(arm_back), fill=1, width=4)
    for k, leg in enumerate(legs):
        d.line(leg, fill=1 + k, width=6 if k else 5); x, y = leg[-1]; d.rectangle([x - 2, y - 1, x + 6, y + 1], fill=1 + k)
    d.polygon(s([(17, 15), (30, 13), (33, 22), (29, 34), (18, 35), (14, 25)]), fill=2)          # body
    d.polygon(s([(25, 17), (31, 16), (32, 24), (28, 32), (25, 27)]), fill=3)                    # the light chest
    d.polygon(s([(20, 14), (22, 6), (31, 4), (36, 8), (34, 15), (26, 18)]), fill=2)             # head
    d.polygon(s([(32, 7), (43, 10), (43, 13), (33, 15)]), fill=3)                               # snout
    if mouth:
        d.polygon(s([(32, 15), (42, 17), (41, 19), (32, 18)]), fill=3)
    d.polygon(s([(21, 8), (21, 0), (26, 5)]), fill=1); d.polygon(s([(26, 6), (28, -1), (32, 5)]), fill=2)
    d.line(s(arm_front), fill=2, width=5)
    out = np.zeros((H, W, 4), np.uint8); a = np.array(im); e = np.array(im.point(lambda v: 255 if v else 0).filter(ImageFilter.MaxFilter(3)))
    out[(e > 0) & (a == 0)] = C['K']
    for k, c in ((1, 'E'), (2, 'D'), (3, 'L')):
        out[a == k] = C[c]
    ys, xs = np.nonzero(a == 2)
    for x, y in zip(xs, ys):
        if (x * 5 + y * 3) % 13 == 0: out[y, x] = C['L']                         # rough fur
        elif (x * 3 + y * 7) % 11 == 0: out[y, x] = C['E']

    def put(x, y, c):
        if 0 <= x < W and 0 <= y < H: out[y, x] = C[c]
    put(33, 8 + dy, 'Y'); put(34, 8 + dy, 'Y'); put(43, 10 + dy, 'K'); put(42, 10 + dy, 'K')
    for x in range(35, 43, 2): put(x, 14 + dy + (mouth > 0), 'W')
    for x, y in (arm_front[-1], arm_back[-1]):
        for k in range(3): put(x + 2 + k % 2, y + dy + k * 2 - 1, 'W')                # claws
    return out


A = [(28, 19), (35, 25), (39, 31)]; B = [(19, 19), (14, 26), (18, 32)]
f = [beast([[(20, 34), (17, 41), (19, 49)], [(27, 33), (30, 41), (28, 49)]], B, A),
     beast([[(20, 34), (12, 40), (7, 47)], [(27, 33), (34, 39), (35, 49)]], [(19, 19), (24, 27), (31, 29)], [(28, 19), (24, 28), (30, 34)], 1),
     beast([[(20, 34), (25, 41), (30, 48)], [(27, 33), (21, 41), (14, 48)]], [(19, 19), (12, 25), (10, 31)], [(28, 19), (37, 22), (43, 27)], 0),
     beast([[(20, 34), (15, 41), (15, 49)], [(27, 33), (32, 40), (33, 49)]], [(19, 18), (12, 12), (13, 6)], [(28, 18), (37, 17), (44, 22)], 0, 1)]
st = beast([[(20, 34), (15, 40), (18, 45)], [(27, 33), (31, 38), (29, 44)]], [(19, 19), (23, 25), (21, 30)], [(28, 19), (34, 23), (33, 28)], tail=0)
st = Image.fromarray(st).rotate(90, expand=True); st = st.crop(st.getbbox())       # on its back, legs drawn in
dead = Image.new('RGBA', (W, H)); dead.alpha_composite(st.crop((0, 0, min(W, st.width), st.height)), (max(0, (W - st.width) // 2), H - st.height))
da = np.array(dead); da[(da == C['Y']).all(-1)] = C['K']; f.append(da)
Image.fromarray(np.concatenate(f, 1)).save(os.path.join(HERE, '..', 'png', 'libahunt.png')); print('libahunt.png', W * 5, H)
