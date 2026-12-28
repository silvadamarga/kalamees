#!/usr/bin/env python3
"""The carved spoon lures (Silver, Dec 27: lures to collect instead of the wooden spoons), 8 of them as game.c's LT_: bare spruce, pine, birch, maple, a better wood
bigger, and over them the fancy ones, red, perch, gold, silver, with a tail of bare maple.

png/lure.png       8 frames of 24x46, for the rack and the card
png/lure_line.png  24 frames of 9x16, front, side and back of each, for the jig's line and the chest
png/lures.png      9 frames of 5x7, for the string in the workshop; the last is the loop that waits for one
All in the base palette.
Run: python3 art/scripts/lure.py
"""
import os
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
sys.path.insert(0, os.path.join(HERE, '..'))
from hd.pen import Pen  # noqa: E402

C = dict(K='0b1020', B2='1d2a4f', B1='3b4f80', L='8a88b4', I='7d9ac4', S='c3d4ea', W='f4f8fd', O='eba06a', G2='2f421c', G1='6f8a3a', M='4a2f22', R='d9573a', Y='f2c46a')
WOOD = [('Y', 'O', 'M'), ('O', 'R', 'M'), ('W', 'S', 'L'), ('O', 'M', 'M')]      # light, wood, shade
PAINT = [('W', 'S', 'L'), ('G1', 'G1', 'O'), ('W', 'Y', 'O'), ('W', 'I', 'B1')]


def big(p, t):
    cx, y0, (ln, w) = 12, 5, [(21, 5), (23.5, 5.6), (26, 6.4), (29, 7.4)][min(t, 3)]
    f = lambda u: y0 + ln * u
    body = p.curve((cx, y0), (cx + w * .5, f(.16)), (cx + w * .95, f(.42)), (cx + w, f(.62)), (cx + w * .66, f(.86)), (cx, f(1)), (cx - w * .66, f(.86)), (cx - w, f(.62)), (cx - w * .95, f(.42)), (cx - w * .5, f(.16)))
    ink = lambda m, c: p.fill(m & body, C[c])
    p.rows(10, 1, ['.SS.', 'S..S', 'S..S', '.SS.'], {'S': C['S']})
    p.rows(7, int(f(1)), ['....II....', '....II....', 'I...II...I', 'I...II...I', 'II..II..II', '.IIIIIIII.', '..II..II..'], {'I': C['I']})
    tone = lambda m, c: (ink(m, c[1]), ink(m & (p.X < cx - w * .45), c[0]), ink(m & (p.X > cx + w * .45), c[2]))
    every = p.Y > 0
    tone(every, WOOD[min(t, 3)])
    if t < 4:
        shade = 'K' if t == 3 else WOOD[t][2]
        for k, x in enumerate((cx - 2, cx + 2)):
            for y in range(int(f(.2)), int(f(.86))):
                if (y + k * 3) % 7 > 1: ink(p.box(x + (y // 5 + k) % 2, y, x + 1 + (y // 5 + k) % 2, y + 1), shade)
        ink(p.box(cx, f(.6), cx + 2, f(.6) + 3), shade)
    else:
        d, skin = t - 4, p.Y < f(.84)
        tone(skin, PAINT[d])
        if d == 0: tone(p.Y < f(.44) + (p.X - cx) * .35, ('O', 'R', 'M')); ink(p.box(0, f(.72), 24, f(.72) + 1), 'R')
        if d == 1:
            for i in range(5): ink(p.box(0, int(f(.24)) + i * 4, cx + w * .4, int(f(.24)) + i * 4 + 2) & skin, 'G2')
        if d == 2:
            p.rows(cx - 3, int(f(.42)), ['...R...', '...R...', 'RRRRRRR', '..RRR..', '.RR.RR.'], {'R': C['R']})
            for u in (.25, .8): ink(p.box(0, int(f(u)), 24, int(f(u)) + 1), 'O')
        if d == 3:
            for r in range(6): ink(p.box(0, int(f(.32)) + r * 2, 24, int(f(.32)) + r * 2 + 1) & ((p.X.astype(int) + r * 2) % 4 < 2) & (abs(p.X - cx) < w * .7), 'B1')
            ink(p.box(0, int(f(.8)), 24, int(f(.8)) + 2), 'Y')
        p.rows(cx - 3, int(f(.17)), ['KK.', 'KY.'], {'K': C['K'], 'Y': C['W' if d == 2 else 'Y']})
    p.ring(body, C['K'])


FRONT = [['.abc.', '.abc.', '.abc.', '..b..'], ['.abc.', 'aabbc', '.abc.', '.abc.', '..b..'], ['.abc.', 'aabbc', 'aabbc', '.abc.', '..b..'], ['.abc.', 'aabbc', 'aabbc', 'aabbc', '.abc.', '..b..']]


def line(p, k):
    """The body has a row more at each end, the outline is round it."""
    t, view = divmod(k, 3)
    rows, w = FRONT[min(t, 3)], WOOD[min(t, 3)]
    rows = [['..b..'], ['.abc.']][t > 1] + rows
    p.rows(3, 0, ['.S.', 'S.S'], {'S': C['S']})
    n = len(rows)
    for j, r in enumerate(rows):
        c = w if t < 4 or j >= n - 2 else ('O', 'O', 'M') if t == 5 and view == 2 else PAINT[t - 4]
        if t == 4 and j < n // 2: c = ('O', 'R', 'M')
        if t == 5 and view != 2 and j % 2: c = ('G2', 'G2', 'O')
        if t == 6 and view == 0 and j == 2: c = ('W', 'R', 'O')
        if t == 7 and j == n - 2: c = ('Y', 'Y', 'O')
        if view == 1: r = '..b..'
        for i, q in enumerate(r):
            if q != '.': p.dot(2 + i, 3 + j, C[c['abc'.index(q)]])
    m = p.a[..., 3] > 0
    m[:3] = False
    for y, x in zip(*np.nonzero(m)):
        for v, u in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if v > 1 and 0 <= u < 9 and not p.a[v, u, 3]: p.dot(u, v, C['K'])
    if view == 0: p.dot(3, 4, C['K'])
    p.rows(2, 4 + n, ['..I..', '..II.'] if view == 1 else ['I.I.I', '.III.'], {'I': C['I']})


WALL = [['..S..', '..a..', '.abc.', '..b..', '..w..', '..I..', '.....'], ['..S..', '..a..', '.abc.', '.abc.', '..b..', '..w..', '..I..'],
        ['..S..', '.abc.', '.abc.', '.abc.', '.abc.', '..w..', '..I..'], ['..S..', '.abc.', 'aabc.', 'aabc.', '.abc.', '.www.', '.I.I.']]


def small(p, t):
    if t == 8: return p.rows(0, 0, ['..L..', '.L.L.', '..L..'], {'L': C['L']})
    paint = t - 3
    c = WOOD[t] if t < 4 else [('R', 'R', 'M'), ('G1', 'G1', 'O'), ('W', 'Y', 'O'), ('W', 'I', 'B1')][t - 4]
    for y, r in enumerate(WALL[min(t, 3)]):
        for x, q in enumerate(r):
            if q == '.': continue
            i = 'abc'.find(q)
            o = WOOD[min(t, 3)][1] if q == 'w' else q if i < 0 else ('W', 'S', 'L')[i] if paint == 1 and y > 2 else 'G2' if paint == 2 and y == 3 and i < 2 else c[i]
            p.dot(x, y, C[o])


def save(name, draw, w, h, n):
    out = []
    for k in range(n):
        p = Pen(w, h)
        draw(p, k)
        out.append(p.a)
    Image.fromarray(np.concatenate(out, 1), 'RGBA').save(os.path.join(PNG, name + '.png'))
    print('%s.png %d x %dx%d' % (name, n, w, h))


save('lure', big, 24, 46, 8)
save('lure_line', line, 9, 16, 24)
save('lures', small, 5, 7, 9)
