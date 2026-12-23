#!/usr/bin/env python3
"""Backdrops for the new western woods (Silver, Dec 17: more forest, a different snowy biome).

band_old.png  OLD FOREST: giant old spruces close up, thick trunks, hanging lichen, deep snow.
band_mix.png  MIXED WOODS: spruce and birch, white trunks among dark spruces.
band_bog.png  THE BOG: open raised bog, low twilight sky, stunted bog pines, a watchtower,
              mossy hummocks and warm open pools; its right end thickens into forest.

Each is 320 x 56 (the bog 480, Dec 23: 160 more columns after its potato field): picture rows 0..55 (sky, treeline, snow). The game draws it over the
deep-woods strip, whose soil rows (56+) carry on below. Only the 16 base colours are used
and dithering is kept to a few rows, so the sprites stay small.
Run: python3 art/scripts/west.py   (writes art/png/band_old.png, band_bog.png)
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
W, H = 320, 56
HEX = {'K': '0b1020', 'b': '1d2a4f', 'B': '3b4f80', 'L': '8a88b4', 'I': '7d9ac4', 'S': 'c3d4ea', 'W': 'f4f8fd',
       'O': 'eba06a', 'g': '2f421c', 'G': '6f8a3a', 'M': '4a2f22', 'Y': 'f2c46a', 'R': 'd9573a'}
C = {k: np.array([int(v[i:i + 2], 16) for i in (0, 2, 4)], np.uint8) for k, v in HEX.items()}
rng = np.random.default_rng(7)
world = np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGB'))


def new():
    return np.zeros((H, W, 3), np.uint8)


def put(a, x, y, ch):
    if 0 <= x < a.shape[1] and 0 <= y < H:
        a[y, x] = C[ch]


def sky(a, glow):
    """Rows 0..7 copied from the picture (so the generated sky above joins), then bands
    getting lighter toward the horizon, dithered only on the row where they meet."""
    a[0:8] = world[0:8, 0:W]
    stops = [(8, 'b'), (20, 'B')] + ([(34, 'L')] if glow else [])
    for y in range(8, H):
        col = 'b'
        for sy, c in stops:
            if y >= sy:
                col = c
        a[y] = C[col]
        for sy, c in stops[1:]:
            if y in (sy - 2, sy - 1):    # meeting rows: checker of the two colours
                prev = stops[stops.index((sy, c)) - 1][1]
                for x in range(W):
                    if (x + y) % 2 == (0 if y == sy - 1 else 1) and (x * 7 + y) % 3:
                        a[y, x] = C[c] if y == sy - 1 else C[prev]
    for _ in range(40):                  # stars
        x, y = rng.integers(0, W), rng.integers(1, 26)
        if tuple(a[y, x]) != tuple(C['K']):
            put(a, int(x), int(y), 'W' if rng.random() < .3 else 'S')


def snow(a):
    a[47:H] = world[47:H, 0:W]           # the deep woods' snow edge and surface


def spruce(a, cx, top, base, half, snowy=True, lichen=False, trunk=0, fill='K', edge='g'):
    """Tiered spruce silhouette from row top to base, widest half-width at the bottom."""
    hgt = base - top
    for y in range(top, base):
        t = (y - top) / max(1, hgt)
        tier = ((y - top) % 7) / 7.0          # each tier flares out, then steps in
        hw = int(1 + half * t * (0.55 + 0.45 * tier))
        for x in range(cx - hw, cx + hw + 1):
            put(a, x, y, fill)
        put(a, cx - hw, y, edge)
        if snowy and (y - top) % 7 >= 5 and hw > 2:   # snow lying on each tier
            for x in range(cx - hw, cx + hw // 2):
                if (y - top) % 7 == 6 or (x + y) % 2:
                    put(a, x, y, 'W' if x < cx - hw // 3 else 'S')
        if lichen and (y - top) % 7 == 6 and hw > 4:
            for k in (cx + hw // 2, cx - hw // 4):
                for d in range(1, 4):
                    put(a, k, y + d, 'L' if d < 3 else 'B')
    put(a, cx, top - 1, 'W')
    for y in range(base, base + trunk):        # thick old trunk with bark light on the left
        for x in range(cx - 2, cx + 3):
            put(a, x, y, 'K' if x > cx - 2 else 'M')


def bog_pine(a, cx, base, h, top='W'):
    """Stunted bog pine: thin crooked stem, a flat round crown with snow on top."""
    lean = int(rng.integers(-1, 2))
    for y in range(base - h, base):
        x = cx + (lean if y < base - h // 2 else 0)
        put(a, x, y, 'K')
    cy = base - h
    r = max(2, h // 4)
    for k in range(3):                     # two or three flat, uneven tufts up the stem
        ty = cy + k * (h // 3)
        tw = r + 1 - k + int(rng.integers(0, 2))
        if k and tw < 2:
            continue
        side = (-1) ** k
        for y in (ty - 1, ty):
            for x in range(cx + lean - tw + side, cx + lean + tw + side + 1):
                put(a, x, y, 'K')
        for x in range(cx + lean - tw + side + 1, cx + lean + tw + side):
            if x % 3:
                put(a, x, ty - 1, top)


# ---------------------------------------------------------------- OLD FOREST
old = new()
sky(old, glow=False)
for x in range(W):                         # hazy far wall of trees
    t = 18 + int(6 * np.sin(x * 0.21) + 4 * np.sin(x * 0.07 + 1))
    old[t:47, x] = C['B']
for cx in range(-10, W + 20, 26):          # middle row of big spruces, in shadow
    spruce(old, cx + int(rng.integers(-5, 6)), int(rng.integers(4, 12)), 46, 13, snowy=False, fill='b', edge='B')
for cx in (24, 92, 168, 236, 300):         # the giants, close up: lichen and thick trunks
    spruce(old, cx, int(rng.integers(0, 3)), 40, 25, lichen=True, trunk=7)
snow(old)
for x in range(W):                         # deep drifts: a soft, higher snow line
    d = int(2 + 2 * np.sin(x * 0.06) + np.sin(x * 0.23))
    for y in range(47 - d, 48):
        old[y, x] = C['S'] if y > 47 - d else C['W']
Image.fromarray(old).save(os.path.join(PNG, 'band_old.png'))

# ---------------------------------------------------------------- MIXED WOODS (spruce and birch)
def birch(a, cx, top, base, lean=0, tip='S'):
    """White birch trunk with black marks and a thin, bare, snow-dusted crown."""
    for y in range(top, base):
        x = cx + (lean * (base - y)) // 30
        for dx in (0, 1):
            put(a, x + dx, y, 'W' if dx == 0 else 'S')
        if (y * 7 + cx) % 5 == 0:
            put(a, x + (y % 2), y, 'K')
    for k in range(5):                     # bare twigs fanning out of the top
        y0 = top + k * 3
        d = (-1) ** k
        for j in range(1, 6 - k // 2):
            put(a, cx + (lean * (base - y0)) // 30 + d * j, y0 - j // 2, 'L')
        put(a, cx + d * (6 - k // 2), y0 - 3, tip)


mix = new()
sky(mix, glow=False)
for x in range(W):                         # far wall, hazy
    t = 22 + int(5 * np.sin(x * 0.17 + 2) + 3 * np.sin(x * 0.05))
    mix[t:47, x] = C['B']
for cx in range(-6, W + 20, 22):           # spruces in shadow
    spruce(mix, cx + int(rng.integers(-4, 5)), int(rng.integers(8, 16)), 46, 10, snowy=False, fill='b', edge='B')
for cx in range(6, W, 19):                 # birches between them, some far, some near
    birch(mix, cx + int(rng.integers(-4, 5)), int(rng.integers(6, 18)), 47, int(rng.integers(-2, 3)))
for cx in (40, 130, 210, 290):             # a few near, snowy spruces
    spruce(mix, cx, int(rng.integers(6, 12)), 45, 15)
snow(mix)
for x in range(W):
    d = int(1 + np.sin(x * 0.08) + np.sin(x * 0.31))
    for y in range(47 - max(0, d), 48):
        mix[y, x] = C['S'] if y > 47 - d else C['W']
Image.fromarray(mix).save(os.path.join(PNG, 'band_mix.png'))

# ---------------------------------------------------------------- THE BOG
# v12 (Silver, Dec 17): the far west has no snow, so potatoes can grow there. Warm springs
# keep the bog thawed: green moss, open dark pools, bare wet trees, a tilled patch.
bog = new()
sky(bog, glow=True)
for x in range(W):                         # far, low forest edge on the horizon
    t = 42 + int(1.5 * np.sin(x * 0.3) + np.sin(x * 0.11))
    bog[t:47, x] = C['b'] if x < 250 else C['K']
for x in range(250, W):                    # the bog's east edge turns back into forest
    t = int(42 - (x - 250) * 0.4 + 3 * np.sin(x * 0.5))
    bog[max(8, t):47, x] = C['K']
for cx in range(258, W + 10, 13):
    spruce(bog, cx, int(40 - (cx - 250) * 0.45), 46, 6, snowy=False)
for cx, h in ((14, 12), (63, 15), (128, 7), (190, 9), (241, 7)):
    bog_pine(bog, cx, 47, h, top='G')
for cx, t in ((40, 30), (101, 26), (151, 32), (226, 28)):   # dwarf birches: the bog is birch country now
    birch(bog, cx, t, 47, tip='G')
tx = 172                                   # watchtower: four legs, braces, a roofed lookout
for y in range(20, 47):
    for lx in (tx - 6 + (47 - y) // 8, tx + 6 - (47 - y) // 8):
        put(bog, lx, y, 'K')
    if y % 8 == 0:
        for x in range(tx - 6 + (47 - y) // 8, tx + 7 - (47 - y) // 8):
            put(bog, x, y, 'K')
for y in range(12, 20):
    for x in range(tx - 6, tx + 7):
        put(bog, x, y, 'K')
for x in range(tx - 8, tx + 9):
    put(bog, x, 11, 'M' if x % 2 else 'O')        # plank roof, no snow
put(bog, tx - 2, 15, 'Y'); put(bog, tx - 1, 15, 'O')   # a lit lantern up there
def steam(a, cx):                                        # warm-spring steam over a pool
    for k in range(3):
        for y in range(40 - k * 2, 47, 2):
            put(a, cx - 6 + k * 6 + (y // 2) % 2, y, 'L' if y > 42 else 'B')


for cx in (47, 125, 235):
    steam(bog, cx)

# Silver (Dec 23): the bog a bit larger, in the same style.
# 160 columns set in at x 216, right after the potato field; what was east of there moved 160 px east.
# The lava that keeps the snow away glows in the soil below: art/scripts/lava.py.
CUT, NEW = 216, 160
river_rng, rng = rng, np.random.default_rng(1223)        # its own dice: the river below stays as it was
mid = new()
sky(mid, glow=True)
for x in range(W):
    t = 42 + int(1.5 * np.sin((x + CUT) * 0.3) + np.sin((x + CUT) * 0.11))
    mid[t:47, x] = C['b']
for cx, h in ((52, 13), (104, 8), (150, 11)):
    bog_pine(mid, cx, 47, h, top='G')
for cx, t in ((8, 31), (64, 27), (138, 30)):
    birch(mid, cx, t, 47, tip='G')
steam(mid, 123)
bog = np.concatenate([bog[:, :CUT], mid[:, :NEW], bog[:, CUT:]], 1)

# The ground (Silver, Dec 23: "get rid of the planks", the original style and colours otherwise): one
# mossy, uneven surface over the whole bog, the pools set into it, and peat that runs on into the soil below.
BW = W + NEW
soil = np.array(Image.open(os.path.join(PNG, 'world_v8.png')).convert('RGB'))
soil = np.concatenate([soil[:, 160:320], soil[:, 0:320]], 1)     # the soil columns under the bog (game.c SEGS)
CLOD = np.array([0x5c, 0x3c, 0x26], np.uint8)                    # a lit clod, from the soil's own colours
for x in range(BW):
    top = 47 - round(max(0, 1.1 * np.sin(x * .071 + 1) + .9 * np.sin(x * .163) + .5 * np.sin(x * .41)))   # hummocks
    low = 52 + round(.9 * np.sin(x * .19 + 2) + .8 * np.sin(x * .53))                                     # moss hangs over the peat
    bog[52:H, x] = soil[57:57 + H - 52, x]
    for y in range(top, low + 1):
        c = 'G' if y < top + 2 else 'g'
        if (y == top and (x * 7) % 5 == 0) or (y == low and x % 3 == 0):
            c = 'g'
        elif top + 2 <= y < low and (x + y) % 3 == 0:
            c = 'G'
        put(bog, x, y, c)
    put(bog, x, low + 1, 'K' if (x * 5) % 7 < 3 else 'M')


def tussock(x, h, tip='G'):                              # a clump of sedge, blades bending outward
    for d in (-3, -2, -1, 0, 1, 2, 3):
        for k in range(h - abs(d) + (d % 2)):
            put(bog, x + d + (d > 0) * (k > 2) - (d < 0) * (k > 2), 47 - k, tip if k >= h - abs(d) - 1 else 'g')


def cotton(x, h):                                        # cotton grass
    for k in range(h):
        put(bog, x, 46 - k, 'g')
    put(bog, x, 46 - h, 'W')
    put(bog, x + 1, 46 - h, 'S')


for x in range(1, BW, 3):                                # short grass
    if (x * 11) % 7 < 4:
        put(bog, x, 45, 'g')
        put(bog, x, 46, 'G')
for cx, hw in ((47, 19), (125, 14), (339, 19), (395, 15)):      # open pools, warm: they steam
    for y, f in ((48, .5), (49, .85), (50, 1), (51, .95), (52, .7)):
        x0, x1 = round(cx - hw * f + np.sin(y * 2.1 + cx)), round(cx + hw * f + np.sin(y * 1.7 + cx * 2))
        for x in range(x0, x1 + 1):
            put(bog, x, y, 'K' if x in (x0, x1) or y == 48 else 'b')
        for x in range(x0 + 3 + y % 2 * 4, x1 - 3, 9):           # the evening sky on the water
            for k in range(2 + (x + y) % 3):
                put(bog, min(x1 - 1, x + k), y, 'B' if y != 50 or k else 'I')
    tussock(cx - hw - 2, 5)
    tussock(cx + hw + 1, 4)
    for x, h in ((cx - hw - 7, 4), (cx - hw - 4, 6), (cx + hw + 5, 5)):
        cotton(x, h)
for x, h in ((8, 4), (82, 5), (102, 3), (222, 4), (284, 5), (300, 3), (368, 5), (424, 4)):
    tussock(x, h)
for x, h in ((12, 4), (79, 4), (87, 6), (288, 5), (296, 4), (305, 6), (364, 4), (428, 5)):
    cotton(x, h)
for cx in (18, 74, 104, 278, 312, 372, 418):             # cranberries in the moss
    for x, y in ((0, 48), (3, 49), (-3, 50), (6, 48), (1, 51)):
        put(bog, cx + x, y, 'R')
for x in range(150, 216):                                # the potato field (plots at 158..206): earth ridges
    edge = x in (150, 151, 214, 215)
    for y in range(48 + edge, 54 - edge):
        put(bog, x, y, 'K' if (x + 2 * y) % 8 == 0 else 'M')
        if (x + 2 * y) % 8 in (2, 3) and (x * 3 + y) % 4 == 0:
            bog[y, x] = CLOD
patch = np.random.default_rng(5).random((9, BW // 5 + 2))        # snow comes back toward the mixed woods, in patches
for x in range(424, BW):
    for y in range(46, H):
        n = .7 * patch[(y - 46) // 2, x // 5] + .3 * patch[8 - (y - 46) // 2, (x + 2) // 5]
        if n < (x - 424) / 50 - max(0, y - 49) * .07:
            put(bog, x, y, 'W' if y < 47 or (y > 50 and (x * 7 + y * 3) % 5 < 2) else 'S')
rng = river_rng
Image.fromarray(bog).save(os.path.join(PNG, 'band_bog.png'))

# ---------------------------------------------------------------- THE RIVER (v12)
# Silver (Dec 17): a river between the forests, iced over, for trout. The game draws the
# picture's lake shore below this (strip 560..719, then the same mirrored), so the ice runs
# from x 50 to 270 and the soil banks rise on both sides. The ice rows match the lake's.
riv = new()
sky(riv, glow=True)
lake = world[:, 640:640 + 220]
for x in range(W):                                       # the river valley: far, low trees
    t = 38 + int(1.5 * np.sin(x * 0.27) + np.sin(x * 0.09))
    riv[t:47, x] = C['b']
for cx in range(-4, 70, 9):                              # near banks: dense snowy spruce
    spruce(riv, cx, 6 + (cx * 7) % 9 + max(0, cx - 40) // 2, 47, 8)
for cx in range(254, W + 8, 9):
    spruce(riv, cx, 6 + (cx * 5) % 9 + max(0, 280 - cx) // 2, 47, 8)
snow(riv)
for x in range(48, 272):                                  # the ice: the lake's own rows
    riv[44:H, x] = lake[44:H, min(219, max(0, x - 50))]
for x in range(48, 272):                                  # snow drifts at the banks thin out onto the ice
    d = max(0, 8 - min(x - 48, 271 - x)) // 2
    for y in range(47, 47 + d):
        put(riv, x, y, 'W' if (x + y) % 3 else 'S')
for rx in (70, 76, 243, 249):                              # reeds frozen in at the edges
    for y in range(40, 47):
        put(riv, rx + (y % 3 == 0), y, 'M' if y > 42 else 'O')
for sx, sy in ((120, 50), (188, 52)):                     # snowy stones poking through
    for x in range(sx - 2, sx + 3):
        put(riv, x, sy, 'K'); put(riv, x, sy - 1, 'W' if abs(x - sx) < 2 else 'S')
Image.fromarray(riv).save(os.path.join(PNG, 'band_river.png'))
print('band_old.png, band_mix.png, band_bog.png, band_river.png', W, 'x', H)

# ---------------------------------------------------------------- bog birch without snow (v12)
# The game's birch sprite with its snow turned to leaves and moss: drawn for the bog's trees.
tb = np.array(Image.open(os.path.join(PNG, 'tree_birch.png')).convert('RGBA'))
snowy = lambda p: tuple(p[:3]) in (tuple(C['W']), tuple(C['S'])) and p[3]
for y in range(tb.shape[0]):
    for x in range(tb.shape[1]):
        if not snowy(tb[y, x]):
            continue
        if y >= tb.shape[0] - 1 and not 14 <= x <= 17:
            tb[y, x, :3] = C['G'] if x % 2 else C['g']
        elif y <= 22 and (not 13 <= x <= 18 or y < 18):
            tb[y, x, :3] = C['G'] if (x + y) % 3 else C['g']
Image.fromarray(tb, 'RGBA').save(os.path.join(PNG, 'tree_birch_bog.png'))
