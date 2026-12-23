#!/usr/bin/env python3
"""The dark forest's cave (Silver, Dec 18). First: "a forest past the lake, even darker, the wolf
lives there, and a cave that leads into an underground cavern". Then: "make the cave much bigger,
wider; an angry bear lives there".

The cavern is 736 px wide and built from two pieces so it costs little flash:
  cave_end   96 px  the west end, a rounded wall (drawn mirrored for the east end)
  cave_mid  136 px  a long chamber, drawn 4 times, every other one mirrored (so the seams meet)
  END MID MID' MID MID' END'
Each piece is one picture in screen rows (rows 0..105; row 21 is the snow line, the floor you
stand on row 98 = picture row 152), split at the view cut into _top (rows 0..71 = picture rows
30..101) and _bot (rows 72..105 = picture rows 126..159). Around the hollow it is transparent so
the soil shows.
cave_shaft  the rock shaft from the mouth down through the ceiling (game.c draws the rope)
cave_mouth  44 x 24, rocks round a black hole in the snow; anchor (22, 23) on the snow line
c_*         things placed by game.c's CAVE_DECO table (printed below): the bear's den, mushrooms
            (game.c lights them), crystals, bones, a pool
Run: python3 art/scripts/cave.py   (writes art/png/cave_*.png, c_*.png, preview /tmp/cave_full.png)
"""
import math
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
HEX = {'K': '0b1020', 'b': '1d2a4f', 'B': '3b4f80', 'L': '8a88b4', 'S': 'c3d4ea', 'W': 'f4f8fd',
       'O': 'eba06a', 'Y': 'f2c46a', 'R': 'd9573a', 'M': '4a2f22', 'q': '0a232e', 'Q': '174554', 'w': '2b6e7e',
       'g': '2f421c', 'G': '6f8a3a', 'P': '7a4a2a', 'U': 'a8683a',
       # cave rock (dark, cold) and the glow
       'r0': '15161f', 'r1': '1f2030', 'r2': '2d2e42', 'r3': '444560', 'r4': '5e5d78',
       'c1': '4fc6d6', 'c2': 'a6f0f2', 'v1': '7a5bc4', 'v2': 'b9a2f0', 'T': 'a8683a', 't': '6b4226'}
C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) + (255,) for k, v in HEX.items()}
rng = np.random.default_rng(11)
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0

W_END, W_MID, NMID = 96, 136, 4
TOTAL = 2 * W_END + NMID * W_MID          # 736
H, SURF, FLOOR, Y_E = 147, 21, 140, 36    # rows; Y_E = the ceiling where two pieces meet. Floor = picture row 194
SHAFT = 620                               # cave x of the mouth (CAVE_X - CAVE_L); Silver: at the dark forest's end
_k, _lx = divmod(SHAFT - W_END, W_MID)
SHAFT_MID = W_MID - 1 - _lx if _k & 1 else _lx   # the same x inside an unflipped mid piece
LW = W_END + W_MID                        # the long strip: end then mid
PAD = 4


def ceil_y(x):
    """Ceiling row at strip x (0..LW-1, may run past for the mirrored pad)."""
    if x >= LW:
        x = 2 * LW - 1 - x                # the next mid is mirrored
    if x < W_END:
        u = max(0.0, (x - 6) / (W_END - 6))
        return Y_E + 80 * (1 - u) ** 2.4 + (1 - u) * u * 6 * math.sin(x * 0.4)
    u = (x - W_END) / W_MID
    s = math.sin(math.pi * u)
    return Y_E - 10 * s ** 1.4 + s * (2.5 * math.sin(x * 0.31) + 1.5 * math.sin(x * 0.83 + 1)) + 3 * math.sin(2 * math.pi * u) ** 2


def floor_y(x):
    if x >= LW:
        x = 2 * LW - 1 - x
    end = max(0.0, 1 - (x - 6) / 22) if x < 28 else 0.0
    return FLOOR + 3 - 44 * end ** 2


SW = LW + PAD                             # strip plus the start of the next (mirrored) mid
a = np.zeros((H, SW, 4), np.uint8)


def put(x, y, ch, img=None):
    img = a if img is None else img
    x, y = int(round(x)), int(round(y))
    if 0 <= x < img.shape[1] and 0 <= y < img.shape[0]:
        img[y, x] = C[ch]


inside = np.zeros((H, SW), bool)
for x in range(SW):
    c, f = ceil_y(x), floor_y(x)
    if x < 6 or c >= f:
        continue
    inside[int(c):int(f) + 1, x] = True
# rim: a band of lighter rock just outside the hollow, so it reads against the soil
rim = np.zeros_like(inside)
for dy in (-2, -1, 0, 1, 2):
    for dx in (-2, -1, 0, 1, 2):
        if dx * dx + dy * dy <= 5:
            sh = np.roll(np.roll(inside, dy, 0), dx, 1)
            if dx > 0:
                sh[:, :dx] = False
            if dx < 0:
                sh[:, dx:] = False
            rim |= sh
rim &= ~inside
rim[:SURF + 1] = False

# back wall: dark rock in big blocks (smoothed noise), darker towards walls, ceiling and floor
coarse = rng.random((H // 6 + 3, SW // 10 + 3))
field = np.array(Image.fromarray((coarse * 255).astype(np.uint8)).resize(((SW // 10 + 3) * 10, (H // 6 + 3) * 6), Image.BICUBIC))[:H, :SW] / 255.0
for y in range(H):
    for x in range(SW):
        if rim[y, x]:
            a[y, x] = C['r3'] if (x * 7 + y * 3) % 5 else C['r4']
        if not inside[y, x]:
            continue
        d = min(9, abs(y - ceil_y(x)) / 2, abs(floor_y(x) - y) / 2, (x - 6) / 3)
        v = 0.2 + 0.55 * field[y, x] + 0.05 * d - 0.3 + (BAYER[y & 3, x & 3] - 0.5) * 0.3
        a[y, x] = C['r0'] if v < 0.12 else C['r1'] if v < 0.42 else C['r2']
# cracks between the blocks (not on the mirrored seam)
for k in range(30):
    x, y = int(rng.integers(12, LW - 8)), int(rng.integers(34, FLOOR - 6))
    for j in range(int(rng.integers(4, 12))):
        if inside[y, x] and x < LW - 3:
            a[y, x] = C['r0']
        x += int(rng.integers(-1, 2)); y += 1
# floor: rubble you stand on
for x in range(SW):
    f = int(floor_y(x))
    for y in range(f - 2, min(H, f + 4)):
        if inside[y, x] or rim[y, x]:
            a[y, x] = C['r3'] if y == f - 2 else C['r2'] if (x + y) % 3 else C['r3']
    if rng.random() < 0.18 and x < LW - 2:
        put(x, f - 3, 'r3')
# stalactites from the ceiling, stalagmites by the end wall
for x in range(12, LW - 6):
    if rng.random() < 0.15 and abs(x - (W_END + SHAFT_MID)) > 12:
        c = int(ceil_y(x)) + 1
        n = int(rng.integers(3, 15))
        for k in range(n):
            wdt = max(0, int(2.2 * (1 - k / n)))
            for d in range(-wdt, wdt + 1):
                put(x + d, c + k, 'r3' if d < 0 else 'r2')
        put(x, c + n, 'L' if rng.random() < 0.5 else 'r4')    # a drip
for x in (14, 21, 30):
    f = int(floor_y(x)) - 2
    n = int(rng.integers(5, 11))
    for k in range(n):
        wdt = max(0, int(2 * (1 - k / n)))
        for d in range(-wdt, wdt + 1):
            put(x + d, f - k, 'r3' if d <= 0 else 'r2')

# a great stalactite over a great stalagmite in the middle piece (it shows four times, mirrored)
cx = W_END + 52
for y in range(int(ceil_y(cx)), int(floor_y(cx)) - 1):
    c0, f0 = ceil_y(cx), floor_y(cx)
    up = (y - c0) / (f0 - c0)                         # 0 at the ceiling, 1 at the floor
    if 0.3 < up < 0.55:
        continue                                      # not joined yet: a gap between the two
    w = (7 * (1 - up / 0.3) ** 1.3 if up <= 0.3 else 9 * ((up - 0.55) / 0.45) ** 0.9) + 0.6 * math.sin(y * 0.53 + 1)
    if w < 0.6:
        continue
    for x in range(int(cx - w), int(cx + w) + 1):
        if not inside[y, x]:
            continue
        u = (x - (cx - w)) / (2 * w)
        v = u + (BAYER[y & 3, x & 3] - 0.5) * 0.25
        a[y, x] = C['r4'] if v < 0.18 else C['r3'] if v < 0.45 else C['r2'] if v < 0.8 else C['r1']
    if int(cx + w) + 1 < SW:
        a[y, int(cx + w) + 1] = C['r0']
    if rng.random() < 0.12:
        a[y, int(cx - w + 2)] = C['r2']

end, mid = a[:, :W_END], a[:, W_END:LW]
for name, img in (('end', end), ('mid', mid)):
    Image.fromarray(np.ascontiguousarray(img[:72])).save(os.path.join(PNG, 'cave_%s_top.png' % name))
    Image.fromarray(np.ascontiguousarray(img[72:])).save(os.path.join(PNG, 'cave_%s_bot.png' % name))

# the shaft from the mouth down through the ceiling
cy = int(ceil_y(W_END + SHAFT_MID))
sh = np.zeros((cy + 3 - (SURF - 1), 20, 4), np.uint8)
for y in range(sh.shape[0]):
    for x in range(20):
        r = y + SURF - 1
        if x < 2 or x > 17:
            if SURF < r < cy - 1:
                sh[y, x] = C['r3'] if (x + r) % 4 else C['r4']
            continue
        if r > cy + 1:
            continue
        v = 0.5 + 0.35 * math.sin(x * 0.7 + r * 0.3) + (BAYER[r & 3, x & 3] - 0.5) * 0.5 - (0.3 if r < SURF + 6 else 0)
        sh[y, x] = C['r0'] if v < 0.3 else C['r1'] if v < 0.8 else C['r2']
Image.fromarray(sh).save(os.path.join(PNG, 'cave_shaft.png'))
SHAFT_TOP = SURF - 1


def img(w, h):
    return np.zeros((h, w, 4), np.uint8)


def save(name, im):
    Image.fromarray(im).save(os.path.join(PNG, name + '.png'))
    return im


def mushrooms(im, mx, my):
    for dx, h, r in ((0, 4, 2), (3, 2, 1), (-3, 3, 1)):
        for j in range(h):
            put(mx + dx, my - j, 'S', im)
        for d in range(-r, r + 1):
            put(mx + dx + d, my - h, 'c1', im)
        put(mx + dx, my - h - 1, 'c2', im)
        if r == 2:
            put(mx + dx - 1, my - h - 1, 'c1', im); put(mx + dx + 1, my - h - 1, 'c1', im)


D = {}
m = img(9, 7); mushrooms(m, 4, 6); D['c_mush'] = save('c_mush', m)
m = img(15, 10)
for d in range(-7, 8):
    put(7 + d, 7, 'r3', m); put(7 + d, 8, 'r2' if abs(d) < 6 else 'r1', m)
    if abs(d) < 4:
        put(7 + d, 9, 'r1', m)
mushrooms(m, 7, 6); D['c_mush_ledge'] = save('c_mush_ledge', m)
m = img(10, 9)
for k in range(3):
    x0, ht = 1 + k * 3, 5 + (k % 2) * 3
    for j in range(ht):
        put(x0, 8 - j, 'v2' if j > ht - 3 else 'v1', m); put(x0 + 1, 8 - j + 1, 'v1', m)
D['c_crystal'] = save('c_crystal', m)
BONES = ['..W.....S...........',
         '.WSW...SWS....SWWS..',
         'SSSSSSSSWS...SWKWWS.',
         '.S...........SWWWWWS',
         '..............SSWS..']
m = img(20, 5)
for j, r in enumerate(BONES):
    for i, ch in enumerate(r):
        if ch != '.':
            put(i, j, ch, m)
D['c_bones'] = save('c_bones', m)
m = img(48, 6)
for x in range(48):
    u = x / 47
    d = int(3 + 2 * math.sin(math.pi * u))
    for y in range(1, 1 + d):
        m[y, x] = C['q'] if y > 2 else C['Q']
    put(x, 0, 'w' if (x // 3) % 3 else 'c1', m)
D['c_pool'] = save('c_pool', m)
# the bear's den: a heap of spruce boughs and dry grass, gnawed bones on it
m = img(64, 13)
for y in range(13):
    for x in range(64):
        d = ((x - 32) / 31) ** 2 + ((y - 13) / 11) ** 2
        if d <= 1:
            v = math.sin(x * 1.3 + y * 0.7) + math.sin(x * 0.45 - y * 1.1) + (BAYER[y & 3, x & 3] - 0.5)
            m[y, x] = C['g'] if v < 0.2 else C['P'] if v < 1.0 else C['G'] if v < 1.6 else C['U']
            if d > 0.86:
                m[y, x] = C['g'] if (x + y) % 3 else C['M']
for k in range(14):                       # boughs sticking out
    x0, y0 = int(rng.integers(6, 58)), int(rng.integers(4, 10))
    dx = -1 if x0 < 32 else 1
    for j in range(int(rng.integers(3, 7))):
        put(x0 + dx * j, y0 - j // 2, 'G' if j % 2 else 'g', m)
for bx, by in ((14, 5), (40, 3), (50, 7)):
    for j in range(5):
        put(bx + j, by + (j % 2) * 0, 'S', m)
    put(bx - 1, by - 1, 'W', m); put(bx - 1, by + 1, 'W', m); put(bx + 5, by - 1, 'W', m); put(bx + 5, by + 1, 'W', m)
D['c_den'] = save('c_den', m)

# silver veins in the cave's back wall (Silver, Dec 23), and the same cracks mined out. game.c places them (ORE_X).
def veins(silver):
    m = img(44, 30)
    lines = [[(1, 22), (7, 18), (12, 17), (18, 11), (25, 9), (31, 4), (36, 3)], [(12, 17), (17, 20), (23, 19), (29, 23), (35, 22), (42, 26)],
             [(25, 9), (29, 13), (35, 13), (40, 10)], [(7, 18), (9, 24), (14, 27)]]
    pts = []
    for k, ln in enumerate(lines):
        for (x0, y0), (x1, y1) in zip(ln, ln[1:]):
            n = max(abs(x1 - x0), abs(y1 - y0))
            pts += [(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), k) for i in range(n)]
    for x, y, k in pts:                       # the crack: dark rock round the vein
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (0, 2), (1, 1)):
            if 0 <= x + dx < 44 and 0 <= y + dy < 30:
                put(x + dx, y + dy, 'r0', m)
    for i, (x, y, k) in enumerate(pts):
        if silver:
            put(x, y, 'W' if i % 5 < 2 else 'S', m)
            if k < 2 or i % 2:
                put(x, y + 1, 'S' if i % 7 == 0 else 'L', m)
        else:
            put(x, y, 'r1' if i % 3 else 'r0', m)
    for x, y in ((12, 17), (25, 9), (29, 22)):   # nuggets where the veins meet; mined out, holes
        for dy, w in ((-1, 1), (0, 2), (1, 2), (2, 1)):
            for dx in range(-w, w + 1):
                put(x + dx, y + dy, ('W' if dx + dy < 0 else 'S' if dx + dy < 2 else 'L') if silver else 'r0', m)
    return m


save('c_ore', veins(1)); save('c_ore_e', veins(0))

# where game.c puts them: (sprite, cave x, bottom row in the 106-row cave picture)
F2 = FLOOR - 2
PLACE = [('c_den', 22, FLOOR), ('c_bones', 96, F2), ('c_bones', 300, F2), ('c_bones', 470, F2),
         ('c_mush', 136, F2), ('c_mush', 214, F2), ('c_mush', 336, F2), ('c_mush', 398, F2),
         ('c_mush', 452, F2), ('c_mush', 588, F2), ('c_mush', 650, F2), ('c_mush', 704, F2),
         ('c_mush_ledge', 252, 84), ('c_mush_ledge', 430, 70), ('c_mush_ledge', 540, 96),
         ('c_crystal', 120, 100), ('c_crystal', 356, 74), ('c_crystal', 590, 84), ('c_crystal', 690, 104),
         ('c_pool', 520, FLOOR + 4)]

# the whole cavern as game.c draws it, for the preview and the C tables
full = np.zeros((H, TOTAL, 4), np.uint8)
x = 0
for k, (piece, flip) in enumerate([(end, 0)] + [(mid, i & 1) for i in range(NMID)] + [(end, 1)]):
    p = piece[:, ::-1] if flip else piece
    full[:, x:x + p.shape[1]] = np.where(p[..., 3:] > 0, p, full[:, x:x + p.shape[1]])
    x += p.shape[1]


def blit(dst, im, x0, y0):
    h, w = im.shape[:2]
    for y in range(h):
        for xx in range(w):
            if im[y, xx, 3] and 0 <= y0 + y < dst.shape[0] and 0 <= x0 + xx < dst.shape[1]:
                dst[y0 + y, x0 + xx] = im[y, xx]


blit(full, sh, SHAFT - 10, SHAFT_TOP)
for y in range(SURF, FLOOR - 1):          # the rope (game.c draws it)
    put(SHAFT + 3 + round(math.sin(y * 0.25) * 0.6), y, 'T' if y % 4 else 't', full)
for name, cx, bot in PLACE:
    im = D[name]
    blit(full, im, cx, bot - im.shape[0] + 1)
Image.fromarray(full).save('/tmp/cave_full.png')


def pic_row(r):                           # cave picture row -> world picture row (the cut is rows 102..125)
    return 30 + r if r < 72 else 54 + r


print('#define CAVE_W %d  /* END_W %d, MID_W %d, SHAFT %d */' % (TOTAL, W_END, W_MID, SHAFT))
print('shaft sprite at picture row', pic_row(SHAFT_TOP))
print('deco (x, picture row of bottom):')
print(', '.join('{%s, %d, %d}' % (n.upper().replace('C_', 'DC_'), cx, pic_row(b)) for n, cx, b in PLACE))
lights = []
for n, cx, b in PLACE:
    if n == 'c_mush':
        lights.append((cx + 4, pic_row(b - 4)))
    if n == 'c_mush_ledge':
        lights.append((cx + 7, pic_row(b - 6)))
print('mushroom lights:', ', '.join('{%d, %d}' % l for l in lights))

# the mouth on the surface: rocks round a black hole, snow on top
m = np.zeros((24, 44, 4), np.uint8)


def mp(x, y, ch):
    if 0 <= x < 44 and 0 <= y < 24:
        m[y, x] = C[ch]


for y in range(24):
    for x in range(44):
        d = ((x - 22) / 21) ** 2 + ((y - 23) / 20) ** 2
        if d <= 1:
            v = 0.5 + 0.5 * math.sin(x * 0.9 + y * 0.4) + (BAYER[y & 3, x & 3] - 0.5) * 0.6
            mp(x, y, 'r4' if v > 0.9 else 'r3' if v > 0.35 else 'r2')
            if d > 0.86:
                mp(x, y, 'r1')
for y in range(24):                       # the hole
    for x in range(44):
        d = ((x - 22) / 9) ** 2 + ((y - 23) / 11) ** 2
        if d <= 1:
            mp(x, y, 'K' if d < 0.75 else 'r0')
for x in range(44):                       # snow on the rocks
    for y in range(24):
        if m[y, x, 3]:
            mp(x, y, 'W' if (x + y) % 5 else 'S')
            if y + 1 < 24 and m[y + 1, x, 3] and rng.random() < 0.7:
                mp(x, y + 1, 'S')
            break
Image.fromarray(m).save(os.path.join(PNG, 'cave_mouth.png'))
print('cave pieces, shaft, mouth and c_* written')
