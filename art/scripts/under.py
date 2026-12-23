#!/usr/bin/env python3
"""Things under the ground in the western woods (Silver, Dec 17: "interesting stuff under the
ground"). Small sprites in the 16 base colours, placed by game.c's UNDER table:

u_bear   a brown bear asleep in its den among roots (old forest)
u_fox    a fox curled up in its earth (mixed woods)
u_roots  the roots of a giant spruce
u_antler a shed elk antler
u_oak    a black bog oak trunk, thousands of years in the peat (not in the game any more: it read as a black box)
u_hoard  a clay pot of silver coins, buried long ago (bog)
u_sword  an old iron sword (bog)
u_frog   a frog sleeping the winter in the mud (bog)
Run: python3 art/scripts/under.py   (writes art/png/u_*.png)
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
HEX = {'K': '0b1020', 'b': '1d2a4f', 'B': '3b4f80', 'L': '8a88b4', 'I': '7d9ac4', 'S': 'c3d4ea', 'W': 'f4f8fd',
       'O': 'eba06a', 'T': '7a4a2a', 'U': 'a8683a', 'P': 'b0603a', 'g': '2f421c', 'G': '6f8a3a', 'M': '4a2f22', 'R': 'd9573a', 'Y': 'f2c46a'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}


def img(w, h):
    return np.zeros((h, w, 4), np.uint8)


def put(a, x, y, ch):
    h, w = a.shape[:2]
    if 0 <= x < w and 0 <= y < h:
        a[y, x] = C[ch]


def ell(a, cx, cy, rx, ry, ch, edge=None):
    for y in range(cy - ry, cy + ry + 1):
        for x in range(cx - rx, cx + rx + 1):
            d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
            if d <= 1:
                put(a, x, y, edge if edge and d > 0.72 else ch)


def rows(a, x, y, pic):
    for j, r in enumerate(pic):
        for i, ch in enumerate(r):
            if ch != '.':
                put(a, x + i, y + j, ch)


def save(name, a):
    Image.fromarray(a).save(os.path.join(PNG, name + '.png'))


rng = np.random.default_rng(3)

# bear in its den: a dark hollow, a round brown back, head tucked on its paws
a = img(64, 30)
ell(a, 32, 16, 31, 13, 'K', 'M')
ell(a, 30, 19, 20, 9, 'T')                 # body
for x in range(14, 46):                    # fur light along the back
    y = 19 - int(9 * np.sqrt(max(0, 1 - ((x - 30) / 20) ** 2)))
    put(a, x, y, 'U'); put(a, x, y + 1, 'U' if x % 3 else 'T')
ell(a, 47, 22, 6, 5, 'T')                  # head
put(a, 44, 18, 'T'); put(a, 45, 17, 'U'); put(a, 50, 18, 'T'); put(a, 51, 17, 'U')   # ears
for x in (48, 49):
    put(a, x, 22, 'K')                     # closed eye
ell(a, 53, 24, 2, 2, 'U'); put(a, 55, 24, 'K')   # muzzle and nose
ell(a, 40, 26, 4, 2, 'T'); ell(a, 22, 26, 5, 2, 'T')   # paws
for x in range(4, 60, 3):                  # leaves and moss bedding
    put(a, x, 27 + (x % 2), 'O' if x % 2 else 'G')
for k in range(6):                         # roots poking through the den roof
    x = 8 + k * 10
    for y in range(0, 5 + k % 3):
        put(a, x + y // 3, y, 'K' if y % 2 else 'M')
save('u_bear', a)

# fox curled in its earth: orange ring, white tail tip over the nose
a = img(40, 20)
ell(a, 20, 10, 19, 9, 'K', 'M')
ell(a, 20, 12, 11, 6, 'R')
ell(a, 20, 12, 7, 3, 'O')
ell(a, 27, 13, 4, 3, 'W')                  # tail tip curled round
ell(a, 13, 11, 3, 3, 'R'); put(a, 11, 8, 'K'); put(a, 14, 8, 'K')   # head and ears
put(a, 12, 11, 'K')
for x in range(3, 37, 4):
    put(a, x, 17, 'Y')                     # dry grass bedding
save('u_fox', a)

# roots of a giant spruce, spreading down and out
a = img(56, 44)
def root(x, y, dx, n):
    for i in range(n):
        put(a, int(x), int(y), 'K')
        put(a, int(x) + 1, int(y), 'M')
        x += dx + rng.uniform(-.4, .4)
        y += 1
        if i % 9 == 8 and n - i > 6:
            root(x, y, dx * 1.8 + rng.choice([-.7, .7]), (n - i) // 2)
for dx, n in ((-1.1, 30), (-.4, 40), (.2, 42), (.9, 34), (1.4, 22)):
    root(27, 0, dx, n)
save('u_roots', a)

# shed elk antler: a broad pale palm with tines
a = img(26, 14)
rows(a, 0, 0, ['...S....S....S....S.......',
               '..SL...SL...SL...SL.......',
               '..SS..SS...SS...SS........',
               '..SSSSSSSSSSSSSSSSL.......',
               '...SSWWSSSSSSSSSSL........',
               '....SSSSSSSSSSSSL.........',
               '.....LSSSSSSSL............',
               '.......LSSSSL.............',
               '........SSSS..............',
               '........SSL...............',
               '.......SSL................',
               '......SSL.................',
               '.....OSL..................',
               '.....OO...................'])
save('u_antler', a)

# bog oak: a long, near-black trunk with broken branch stubs
a = img(84, 12)
for x in range(2, 80):
    t = 3 + int(1.5 * np.sin(x * 0.2))
    for y in range(t, 11 - t // 3):
        put(a, x, y, 'K' if (x * 3 + y) % 7 else 'M')
    if x % 7 == 0:
        put(a, x, t, 'M')
for bx, d in ((18, -1), (44, 1), (63, -1)):
    for k in range(5):
        put(a, bx + d * k // 2, 3 - k // 2 if 3 - k // 2 >= 0 else 0, 'K')
rows(a, 78, 3, ['KK', 'KMK', 'KMK', 'KK'])   # broken end shows its brown core
save('u_oak', a)

# hoard: a cracked clay pot spilling silver and a few gold coins
a = img(22, 16)
rows(a, 2, 0, ['...KKKKKK..',
               '..KPOOOPPK.',
               '.KPOOOPPPPK',
               'KPOOPPPPPPK',
               'KPOPPPPPPPK',
               'KPOPPPKPPPK',
               'KPPPPPKKPPK',
               '.KPPPPPPPK.',
               '..KKKKKKK..'])
for x, y, c in ((13, 9, 'S'), (15, 10, 'W'), (17, 11, 'S'), (14, 12, 'Y'), (19, 12, 'S'), (16, 13, 'W'), (12, 13, 'S'),
                (20, 14, 'Y'), (18, 14, 'S'), (10, 14, 'S'), (15, 15, 'S')):
    put(a, x, y, c); put(a, x + 1, y, 'L')
save('u_hoard', a)

# old iron sword, rusted, with a bronze hilt
a = img(28, 7)
rows(a, 0, 0, ['.......K....................',
               '......KYK...................',
               'KKKK.KYK.KKKKKKKKKKKKKKKKK..',
               'KOYOKKYKKLIIIIRIIIIIRIIIILKK',
               'KKKK.KYK.KKKKKKKKKKKKKKKKK..',
               '......KYK...................',
               '.......K....................'])
save('u_sword', a)

# frog asleep in the mud for the winter
a = img(12, 8)
rows(a, 0, 0, ['..KK....KK..',
               '.KGGK..KGGK.',
               '.KGKGKKGKGK.',
               'KGGGGGGGGGGK',
               'KGgGGGGGGgGK',
               '.KGGgggGGGK.',
               'KgK.KKKK.KgK',
               'KK........KK'])
save('u_frog', a)
print('u_*.png written')
