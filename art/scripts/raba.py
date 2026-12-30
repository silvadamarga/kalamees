#!/usr/bin/env python3
"""band_bog.png, the bog of the small picture (1120 x 56, picture rows 0..55; BOG_W in game.c), drawn by hand at this size: flat tones with clean edges, faded straw,
grey olive and a little russet, dark pools (Silver, Dec 30: "hand draw the new bog ... for the low detail version"). What stands where is the browser's (art/hd/raba.py on
the HD branch), so both games have the same bog. The sky behind it is west.py's: the game asks this picture what is sky.
Run: python3 art/scripts/raba.py   (then art/export.py)"""
import os

import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
W, H, HOR, TOP = 1120, 56, 30, 50                                # the open bog's far edge, the ground you walk on
OLD = 640                                                        # BOG_OLD
C = {k: tuple(bytes.fromhex(v)) for k, v in dict(
    K='0b1020', b='1d2a4f', B='3b4f80', L='8a88b4', I='7d9ac4', S='c3d4ea', W='f4f8fd', Y='f2c46a', O='eba06a',
    e='1b1613', d='322319', m='543c29', n='785c3c', s='82704c', h='a38c70',      # earth and straw, dark to light
    v='242f1b', j='3c423a', o='50563a', p='696f49',                              # needles and grey olive
    r='391b13', u='5c2f1c', U='774227', q='94522e', a='67666a', f='464b54', R='9c3527').items()}
rng = np.random.default_rng(1230)
img = np.zeros((H, W, 3), np.uint8)


def put(x, y, c):
    if 0 <= x < W and 0 <= y < H and c != '.':
        img[y, x] = C[c]


def rows(x, foot, art, flip=False):
    """A drawing, its middle column at x and its last row on row foot."""
    art = [r for r in art.strip('\n').split('\n')]
    w = max(map(len, art))
    for j, r in enumerate(art):
        r = r.ljust(w, '.')
        for i, c in enumerate(r[::-1] if flip else r):
            put(x - w // 2 + i, foot - len(art) + 1 + j, c)


# ------------------------------------------------------------------ drawings
PINE = ["""
...........vppv...........
.........vpppppov.........
........vpoppoooov........
.........vvoovvvv..vppv...
...vppv.....Ur...vpppoov..
.vpppoov....Ur..vpooooovv.
vpoooooovv..qrrrrvvoovv...
.vvooovvrrr.Ur....vv......
...vv.....rrUr............
...........UUr............
..a........Uqr..vppv......
...aa..a..UUrr.vpppoov....
.....aaa..Uqr.rvoooovv....
........aaUUrrr..vv.......
..........qUr.............
..........UUr.............
...........UUr............
...........Uqr............
............UUr...........
............qUr...........
............UUr...........
...........UUr............
...........Uqr............
..........UUUr............
..........UqUrr...........
.........rUUUurr..........
""", """
.......vppv..........
.....vppppoov........
....vpoppoooov.......
.....vvoovvvv.vpv....
.........Ur.vpppov...
..vppv...Urrvooovv...
.vpppoov.qr...vv.....
vpoooovvrUr..........
.vvovv..rUUr.........
..........Uqr........
..........UUr..a.....
.........UUr.aa......
.........qUraa.......
.........UUr.........
........UUr..........
........Uqr..........
.......rUUur.........
""", """
....vppv.......
..vpppoov......
.vpooooovpv....
..vvovvrpoov...
.....Ur.vvv....
.vpv.Ur........
vpoovqr........
.vvv.UUr.......
......Ur.......
......qr.......
.....UUr.......
.....Uur.......
"""]
FAR_PINE = ["""
..vov..
.voopv.
..vrvvv
.vvr.v.
...r...
...r...
...r...
""", """
.vov.
vvovv
..r..
.vr..
..r..
""", """
.v.
vov
.r.
.r.
"""]
SNAG = """
......a......
......a...a..
.a....ah.a...
..a...ahaa...
...a..af.....
...aa.af.....
.....aah.....
......af...a.
......ah..a..
..a...afaa...
...aa.af.....
.....ahf.....
......af.....
......ah.....
......af.....
......af.....
......ah.....
......af.....
.....aaf.....
.....ahf.....
.....aaff....
"""
BIRCH = """
.......s.......
...s...a...n...
....a..a..a.s..
.n..a..a.a.....
..a..a.aa...n..
..sa.a.S..a....
....a.aSa.a.s..
.n...aaS.a.....
..aa...Wa..an..
.s..aa.W.aa..s.
......aWa......
.......W.......
.......K.......
.......W.......
.......WS......
.......WS......
.......WK......
.......WS......
.......WS......
.......KS......
.......WS......
.......WS......
.......WK......
.......WS......
.......WS......
.......KS......
.......WS......
......SWSS.....
"""
HUT = """
...WWWWWWWWWWWWWWWWWWWWWWWWWWW...
.SSWWWSSSSSWWWWSSSSSSSWWWSSSSSSS.
.rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr.
...nmmmrnmmrnmmrnmmrnmmrnmmrnmr..
...mrmmrmmrrrrrrrrrrrrrrmmmrmmr..
...mmmmrmmrYYYrYYYrYYYrrmmmrmmr..
...mmmmrmmrYYOrYYOrYOOrrmmmrmmr..
...mmmmrmmrrrrrrrrrrrrrrmmmrmmr..
...mmmmrmmmrmmmrmmmrmmmrmmmrmmr..
..hnnnnnnnnnnnnnnnnnnnnnnnnnnnnn.
..rrrrrrrrrrrrrrrrrrrrrrrrrrrrrr.
"""
COTTON = ["""
.WW....
.SW..W.
..j.WS.
..j..j.
..j..j.
...j.j.
...jj..
""", """
....WW.
.W..SW.
.SW.j..
..j.j..
..jj...
"""]
SEDGE = ["""
s...s..
.h.p..s
.sp.sp.
..opo..
""", """
.s..h.
..ps..
.sop..
"""]
HEATHER = """
..u.u..
.uqu.u.
.ruqur.
..r.r..
"""
LEDUM = """
..h..h.
.pop.p.
.popop.
..mpm..
"""

# ------------------------------------------------------------------ the sky, and the open bog
world = np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGB'))
img[:8] = np.tile(world[:8, :320], (1, W // 320 + 1, 1))[:, :W]
img[8:20], img[20:34], img[34:] = C['b'], C['B'], C['L']
X = np.arange(W)
wave = lambda *k: sum(a * np.sin(X / l + f) for a, l, f in k)
top = np.round(TOP - np.maximum(0, wave((1.3, 17, 1), (1.0, 7.3, 0), (.6, 41, 2)))).astype(int)      # hummocks (mättad)
flat = np.zeros(W, bool)
for x0, x1 in ((958, 1000), (786, 860), *((x - 14, x + 15) for x in (78, 196, 322, 446, 574, 1030))):      # the frog's pool, the potatoes, the iron: IRON_X
    flat[x0:x1] = True
top[flat] = TOP
def line(x0, y0, x1, y1, c, wide=1):
    n = max(abs(x1 - x0), abs(y1 - y0))
    for i in range(n + 1):
        for k in range(wide): put(round(x0 + (x1 - x0) * i / n) + k, round(y0 + (y1 - y0) * i / n), c)


def tower(x):
    for y0, y1, a, b in ((23, 33, 11, 13), (33, 42, 13, 14), (42, 50, 14, 15)):      # braces, then rails and legs over them
        line(x - a, y0, x + b, y1, 'r'); line(x + a, y0, x - b, y1, 'r')
    for y, a in ((33, 13), (42, 14)): line(x - a, y, x + a + 1, y, 'n')
    for s in (-1, 1):
        line(x + s * 11, 23, x + s * 15, 50, 'm', 2)
        line(x + s * 11 + (s < 0), 23, x + s * 15 + (s < 0), 50, 'r' if s > 0 else 'n')
    rows(x, 23, HUT)


# ridges and wet hollows lie across the bog, each a flat tone, wider the nearer they are; far off they turn blue
BANDS = ((30, 'b', 'b'), (31, 'f', 'j'), (33, 'j', 'f'), (35, 'j', 'o'), (38, 'o', 'j'), (41, 'o', 's'), (44, 's', 'o'), (47, 'o', 'p'))
for i, (y0, c, c2) in enumerate(BANDS):
    lift = np.round(wave((.9, 37 + 9 * i, i * 2.1), (.6, 13 + 3 * i, i)) * min(1, i / 3)).astype(int)
    patch = wave((1, 29 + 6 * i, i * 1.7), (.8, 11 + 2 * i, i * 3.1))
    for x in range(W):
        for y in range(max(HOR, y0 + lift[x]), H):
            put(x, y, c)
        if patch[x] > .75:                                       # a lens of the other moss
            for y in range(y0 + lift[x] + 1, y0 + lift[x] + 2 + (i > 3) + (patch[x] > 1.3)):
                put(x, y, c2)
for x, y, n, c in ((40, 40, 16, 'u'), (262, 43, 20, 'u'), (372, 37, 12, 'u'), (560, 41, 18, 'u'), (690, 43, 15, 'u'), (890, 39, 16, 'u')):      # a little russet
    for i in range(n):
        put(x + i, y, c)
        if 3 < i < n - 5: put(x + i + 1, y + 1, c)


def pool(x0, x1, y0, y1):
    """Still water: dark under the far bank, the sky in it, a lit wet edge nearest you."""
    cy, hh = (y0 + y1) / 2, max(1, (y1 - y0) / 2)
    for y in range(y0, y1 + 1):
        k = max(0, 1 - ((y - cy) / (hh + .6)) ** 2) ** .5
        a = round((x0 + x1) / 2 - (x1 - x0) / 2 * k + 2 * np.sin(y * 2.3 + x0))
        b = round((x0 + x1) / 2 + (x1 - x0) / 2 * k + 2 * np.sin(y * 1.7 + x1))
        for x in range(a, b + 1):
            put(x, y, 'K' if y == y0 or x in (a, b) else 'b' if y == y0 + 1 or x < a + 4 or x > b - 4 else 'B')
        if y0 + 1 < y:
            for x in range(a + 9 + 5 * (y % 3), b - 12, 31): 
                for i in range(4 + (x + y) % 4): put(x + i, y, 'I')
        if y == y1:
            for x in range(a + 2, b - 1): put(x, y + 1, 's' if y1 > 38 else 'o')


FAR = ((45, 165, 36, 39), (10, 105, 43, 47), (210, 280, 32, 33), (200, 350, 40, 44), (400, 505, 35, 37), (380, 480, 44, 47), (545, 685, 39, 43), (505, 560, 32, 33), (715, 800, 34, 36),
       (695, 770, 44, 46), (870, 950, 37, 40), (825, 880, 32, 34), (885, 925, 44, 47))
for p in FAR:
    pool(*p)
wet = lambda x, y: any(a - 3 <= x <= b + 3 and c - 1 <= y <= d + 1 for a, b, c, d in FAR)
for x0, hs in ((106, '2435364254332'), (462, '34253645352432'), (764, '2343542432')):      # wooded islands at the far edge
    for i, h in enumerate(hs):
        x, h = x0 + 4 * i + (i * 5) % 3 - 1, int(h)
        for k in range(h): put(x, HOR - k, 'b')
        for k in range(h - 1, 0, -2): put(x - 1, HOR - k, 'b'); put(x + 1, HOR - k + 1, 'b')
    for x in range(x0 - 4, x0 + 4 * len(hs) + 2): put(x, HOR, 'b')
for _ in range(34):                                              # the raba's own forest, stunted and far apart
    x, y = int(rng.integers(4, 960)), int(rng.integers(HOR + 3, 44))
    if not wet(x, y): rows(x, y, FAR_PINE[2 if y < 36 else 1])
for x, y, k in ((80, 41, 0), (195, 37, 1), (260, 38, 0), (305, 46, 0), (430, 41, 0), (530, 38, 1), (685, 45, 0), (830, 39, 0), (858, 43, 0)):
    rows(x, y, PINE[2] if y > 42 else FAR_PINE[k], x % 2)

# ------------------------------------------------------------------ the east edge turns into the mixed woods' forest
def spruce(cx, t, foot, half, c, edge, snow):
    """Boughs in tiers, each longer than the one over it and hanging at its ends."""
    y, w = t, 0
    put(cx, t - 1, edge)
    while y < foot:
        n = 3 + (y > t + 8) + (y > t + 20)
        long = min(half, 2 + (y - t) * half // max(8, foot - t))
        for k in range(n):
            w = max(0, long * (k + 1) // n - (k == n - 1 and long > 4))
            for x in range(cx - w, cx + w + 1): put(x, y + k, c) if y + k < foot else None
            put(cx - w, y + k, edge)
        if long > 2:
            put(cx - long, y + n, c); put(cx + long, y + n, c)
            if snow and (y + cx) % 3:
                for i in range(2 + long // 4): put(cx - long + 1 + i, y + n - 2, 'W' if i < 2 else 'S')
                if (y + cx) % 2: put(cx + long // 2, y + n - 2, 'I')
        y += n


for i, x in enumerate(range(996, W + 10, 11)):                   # the far row in its own blue, then the near one
    spruce(x + (i * 7) % 5, int(41 - (x - 990) * .23 - (i * 5) % 7), 49, 6, 'b', 'B', False)
for i, x in enumerate(range(1010, W + 12, 13)):
    t = int(43 - (x - 1000) * .2 - (i * 3) % 7)
    spruce(x + (i * 5) % 4, t, 50, 4 + (50 - t) // 7, 'K', 'v', x > 1046)

# ------------------------------------------------------------------ the turf, and the peat under it
under = wave((.9, 5.3, 2), (.8, 1.9, 0))
for x in range(W):                                               # moss peat, with stems still standing in it
    for y in range(int(top[x]) + 2, H): put(x, y, 'm')
for x in range(3, 1050, 7):
    x += int(rng.integers(0, 6))
    for y in range(54, 56): put(x, y, 'n' if x % 3 else 's')
MOSS = {'s': ('h', 's', 'n', 'm'), 'o': ('p', 'o', 'j', 'v'), 'u': ('U', 'u', 'r', 'r'), 'g': ('s', 'p', 'o', 'j')}
hum = top.copy()
x, i, kinds, old = -6, 0, 'osogosuogsogosougsogos', 'o'
kind = np.full((16, W), 'o')
while x < W:                                                     # sphagnum in soft swells that run into each other: straw, grey olive, here and there russet
    w = int(rng.integers(14, 34))
    for q in range(max(0, x), min(W, x + w)):
        rise = 0 if flat[q] else np.sin(np.pi * (q - x + .5) / w)
        hum[q] = TOP + 1 - round(1.7 * rise)
    for r in range(16):                                          # its edge leans and is torn
        a = x + round(2.5 * np.sin(r * 1.9 + i)) - r
        kind[r, max(0, a):max(0, a + w + 9)] = kinds[i % len(kinds)]
    x, i = x + w, i + 1
top = hum
thick = np.clip((1080 - X) / 90, 0, 1) * np.clip(np.maximum(784 - X, X - 861) / 9, 0, 1)      # thick everywhere (Silver, Dec 30) but by the woods and the tilled patch
hang = np.round(3.6 + .8 * under + thick * (6.2 + .9 * np.sin(X / 13) + .7 * np.sin(X / 5.3 + 2))).astype(int)      # how far the moss hangs over the peat
deep = {}                                                        # its rows under this picture: they go on bed_bog.png
def moss(x, y, c):
    if y < H: put(x, y, c)
    else: deep[x, y] = c
for x in range(W):
    t, n = int(top[x]), int(hang[x])
    for r in range(n + 1):
        lit, mid, low, foot_ = MOSS[kind[min(15, r), x]]
        c = foot_ if r == n else low if r >= n - 1 - n // 4 else mid
        if r == 0: c = lit if (x * 5 // 7) % 6 else mid
        elif r == 1 and (x // 2 * 7) % 11 < 2: c = lit           # sprigs that catch the light
        elif r == 2 and (x // 3 * 5) % 13 < 2: c = low
        elif 2 < r < n - 1 and (x * 7 + r // 3 * 5) % 17 < 2: c = (lit if lit == 'U' else low) if c == mid else mid      # stems, packed upright
        elif r == n - 1 and (x * 5) % 7 < 2: c = foot_
        moss(x, t + r, c)
    moss(x, t + n + 1, 'd' if (x * 3) % 7 < 5 else 'm')
for x in range(786, 860):                                        # the tilled patch, in rows
    e = x in (786, 787, 858, 859)
    for y in range(TOP + e, 56 - e):
        k = (x + 2 * y) % 9
        put(x, y, 'e' if k == 0 else 'd' if k in (1, 8) else 'n' if k == 4 and y < 53 else 'm')

# ------------------------------------------------------------------ what stands by the path
foot = lambda x: int(top[x]) + 1
for x, k, f in ((22, 1, 0), (150, 0, 0), (360, 0, 1), (510, 1, 1), (605, 0, 0), (1022, 1, 0)):
    rows(x, foot(x), PINE[k], f)
rows(210, foot(210), SNAG)
rows(450, foot(450), SNAG, True)
tower(OLD + 172)
rows(765, foot(765), BIRCH)
rows(940, foot(940), BIRCH, True)
for y in range(TOP - 1, 54):                                     # the frog's pool, FROG_POOL
    k = (1 - ((y - 51) / 3.2) ** 2) ** .5
    a, b = round(979 - 20 * k), round(979 + 20 * k)
    for x in range(a, b + 1): put(x, y, 'K' if y == TOP - 1 or x in (a, b) else 'b' if y == TOP or y == 53 else 'I' if y == 51 and (x // 4) % 5 == 1 else 'B')
free = lambda x: not any(a < x < b for a, b in ((952, 1006), (778, 868), (852, 920), *((v - 16, v + 16) for v in (78, 196, 322, 446, 574, 1030))))
for i, x in enumerate(range(8, 1046, 43)):                       # plants, few and far apart
    x += int(rng.integers(-9, 10))
    if free(x): rows(x, foot(x), (COTTON[0], SEDGE[0], HEATHER, SEDGE[1], LEDUM, COTTON[1], SEDGE[0])[i % 7], i % 2)
for x, k in ((953, 0), (1005, 1)):
    rows(x, foot(x), SEDGE[k]); rows(x + (6 if k else -6), foot(x), COTTON[k])
for x0, x1, d in ((1046, 1056, 1), (1060, 1067, 1), (1072, 1092, 2), (1088, W, 6)):      # snow comes back towards the mixed woods, in patches
    for x in range(x0, x1):
        edge = min(x - x0, x1 - 1 - x if x1 < W else 99)
        for y in range(int(top[x]) - (edge > 2) - (d > 5 and edge > 9), min(H, int(top[x]) + min(d, 1 + edge // 2) + (d > 5) * 3)):
            put(x, y, 'W' if y < top[x] + 1 else 'S')
Image.fromarray(img).save(os.path.join(PNG, 'band_bog.png'))
print('band_bog.png', W, 'x', H, len(np.unique(img.reshape(-1, 3), axis=0)), 'colours')

# ------------------------------------------------------------------ what lies under it: bed_bog.png and bed_bog_low.png, picture rows 56..101 and 126..151 (the game leaves those between out)
E0, E1 = 56, 152
bed = np.zeros((E1 - E0, W, 4), np.uint8)
Z = dict(C, **{k: tuple(bytes.fromhex(v)) for k, v in dict(P='44301f', D='3c271f', E='2c231c', F='221514', G='38383c').items()})


def dig(x, y, c, over=False):
    """y: the picture row as if none were left out"""
    if y >= 102: y += 24
    if 0 <= x < W and E0 <= y < E1 and c != '.' and (over or bed[y - E0, x, 3]):
        bed[y - E0, x] = (*Z[c], 255)


out = np.clip((1110 - X) / 170, 0, 1)
out = out * out * (3 - 2 * out)                                  # the old lake's shore: it all thins out towards the mixed woods
dip = out * (.88 + .12 * np.sin(X / 95 + 1) + .04 * np.sin(X / 31))
lim = [np.round(50 + d * dip + a * out * np.sin(X / l + f)).astype(int) for d, a, l, f in ((17, 1.4, 27, 0), (37, 1.8, 39, 2), (54, 1.2, 47, 1), (58, 1.0, 47, 1), (69, 1.0, 53, 2))]
for x in range(W):
    for y in range(E0, lim[4][x]):
        k = sum(y >= q[x] for q in lim)
        c = 'mPEjf'[k]
        if k == 4: c = 'faGf'[(y - lim[3][x]) % 4]              # a pale and a dark band for every year of the ice's melting (viirsavi)
        dig(x, y, c, True)
    for i, q in enumerate(lim[:3]): dig(x, q[x], 'dFe'[i])      # a dark seam between them
    if lim[4][x] > E0: dig(x, lim[4][x], 'e', True)
r2 = np.random.default_rng(77)
for n, a, b, c, tall in ((120, 57, 66, 'n', 0), (60, 58, 66, 'd', 0), (110, 68, 86, 'm', 0), (90, 68, 86, 'D', 0), (80, 88, 103, 'P', 0), (60, 88, 103, 'F', 0)):      # fibres lie flat in it, long and short
    for _ in range(n):
        x, y, w = int(r2.integers(0, 1070)), int(r2.integers(a, b)), int(r2.integers(4, 19))
        lo, hi = ((E0, lim[0]), (lim[0], lim[1]), (lim[1], lim[2]))[0 if b < 67 else 1 if b < 87 else 2]
        for q in range(x, min(W, x + w)):
            yy = y + (q - x > w * .6) * (w > 10)
            if (lo if isinstance(lo, int) else lo[q]) < yy < hi[q] - 1: dig(q, yy, c)
for x in range(5, 1040, 11):                                     # moss stems still stand in the youngest
    x += int(r2.integers(0, 9))
    for y in range(E0, E0 + int(r2.integers(1, 5))): dig(x, y, 's' if x % 2 else 'n')


for (x, y), c in deep.items(): dig(x, y, c, True)              # the moss's lower half


def bury(x, y, art):
    for j, r in enumerate(art.strip('\n').split('\n')):
        for i, c in enumerate(r): dig(x + i, y + j, c)


STUMP = """
..........eqqqqe..........
..........eUnnUe..........
..........emUUre..........
..........emUUre..........
.........emUmUrre.........
.......eemUUmUrrree.......
....eemmUUemUUeemrrree....
..emmUUee.emUre..eeemrre..
emUUee...emUe.e.....eemre.
.eee.....eUe...........ee.
.........ee...............
"""
TRUNK = """
.................................U...........
....................e.........eeUe..........
.eeee..............eUe.....eeeUUe...........
eqnUUeeeeeeeeeeeeeeUUeeeeeemUUUeeeeeeee.....
enhnUUUUUUUUUUUUUUUUUUUUUUUUUUUmmUUUUUUeeee.
eqnmmmmmUmmmmmmmmmmmmmmUmmmmmmmmmmmmrrrrrrUe
.eermrrrrrrrrrrrrmrrrrrrrrrrrrrrrreeeeeeee..
...eeeeeeeeeeUeeeeeeeeeeeeeeeeeee...........
.............Ue.............................
..............U.............................
"""
ORE = """
..eee..
.eqOqe.
eUqqUue
eUUuure
.eruue.
..eee..
"""
for x, y in ((105, 84), (467, 83), (693, 86)): bury(x, y, STUMP)
bury(296, 77, TRUNK)
for x, y in ((45, 74), (172, 75), (253, 78), (421, 72), (540, 75), (714, 78), (876, 74), (922, 72)): bury(x, y, ORE)      # deep bog iron, each lump alone: only to look at
for x, h in ((22, 1), (150, 1), (360, 1), (510, 1), (605, 1), (1022, 1)):      # the pines' roots run shallow and wide
    for s in (-1, 1):
        y = 60.0
        for i in range(15 + (x + s) % 7):
            y += .16 + .2 * np.sin(i / 3 + x)
            dig(x + s * (i + 1), int(y), 'q' if i % 5 == 1 else 'U' if i < 11 else 'u'); dig(x + s * (i + 1), int(y) + 1, 'r')
bed[:2, 1100:] = 0                                                # there the woods' snow goes down to (art/scripts/snow.py)
Image.fromarray(bed[:46]).save(os.path.join(PNG, 'bed_bog.png'))
Image.fromarray(bed[70:]).save(os.path.join(PNG, 'bed_bog_low.png'))
