#!/usr/bin/env python3
"""The bunker in 8-bit colour: a warm, lamp-lit dugout that grows to the left.

Writes into art/png/:
  world_v7.png      world_v6.png with the old bunker replaced by soil, and the core
                    (stove, ladder, bed) painted in: the bunker you start with
  room_*.png        the rooms the player digs, in order (workshop, woodshed, fish cellar,
                    smokehouse); game.c stamps each into the unpacked world picture
  room_face.png     the dig face: bare earth at the bunker's left end
  i_ps.png, i_ks.png  smoked perch and pike for the pack

Geometry (picture x and rows; world x = 640 + picture x). The core is x 344..511; room k
(0 = the first one dug) spans x 344 - 72 (k + 1) .. 344 - 72 k - 1, its left post at its
first 4 columns. Every room image is 72 x (ROOM_Y1 - ROOM_Y0), drawn at row ROOM_Y0, with
transparent soil around it. The face is 16 wide and goes 12 px left of the leftmost post.
Floor (where feet stand) is row 152. The game leaves rows 102..125 out by default
(tune.h view_cut_*), so furniture sits below row 126 and wall things above row 102.

Pictures are drawn as material + brightness, then lit by lanterns and the stove and
turned into each material's 8-colour ramp with a 4x4 ordered dither. Every ramp colour
joins the game palette (art/export.py builds it from the art).
Run: python3 art/bunker.py   (then art/export.py; build_web.sh runs the export)
"""
import os
import random

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, 'png')

CORE_X0, CORE_X1 = 344, 512
ROOM_W = 72
ROOMS = ['workshop', 'shed', 'cellar', 'smoke']
ROOM_Y0, ROOM_Y1 = 30, 160
CEIL, FLOOR = 66, 152           # ceiling beam top row, floor row (feet)
HATCH = 456
PIPE = 377                      # the stovepipe column on the surface (world_v6 art)
CUT0, CUT1 = 102, 126           # rows the default view leaves out

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def hexrgb(h):
    return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], float)


def ramp(dark, mid, light, n=8):
    """n colours from dark through mid to light; the dark end leans plum, the light end warm."""
    d, m, l = hexrgb(dark), hexrgb(mid), hexrgb(light)
    out = []
    for i in range(n):
        t = i / (n - 1)
        c = d + (m - d) * (t / 0.5) if t <= 0.5 else m + (l - m) * ((t - 0.5) / 0.5)
        out.append(tuple(int(round(v)) for v in np.clip(c, 0, 255)))
    return out


MAT = {
    'plank': ramp('#1c1018', '#6b3f24', '#e8b070'),
    'beam': ramp('#140c14', '#4a2a1c', '#b07440'),
    'brick': ramp('#1e0f14', '#8a3324', '#f49a5e'),
    'iron': ramp('#0c0c16', '#3a3e52', '#b4bccc'),
    'dirt': ramp('#120c12', '#3e2a22', '#8e6a4a'),
    'stone': ramp('#12121a', '#545062', '#c4bcc0'),
    'red': ramp('#1c0c14', '#a02e2c', '#f48a62'),
    'wool': ramp('#2a1e22', '#a8906c', '#fff4d4'),
    'straw': ramp('#2a1a10', '#a07a30', '#ffe490'),
    'green': ramp('#0e1a14', '#3e6a3a', '#c0e488'),
    'amber': ramp('#2a1408', '#b8641c', '#ffd47a'),
    'ice': ramp('#0e1a2a', '#4a8ab0', '#eefaff'),
    'fish': ramp('#14181c', '#6a7a6a', '#e4ecd4'),
    'smoked': ramp('#1c0e08', '#8a4a1c', '#f4b464'),
    'flame': ramp('#5a1408', '#f06a1c', '#fff6b8'),
    'blue': ramp('#0e1228', '#2e4a8a', '#90b4ec'),
}
MATS = list(MAT)


LIGHT_COL = {                      # light colours (linear-ish RGB multipliers)
    'lamp': (1.0, 0.74, 0.44), 'stove': (1.0, 0.56, 0.26), 'candle': (1.0, 0.8, 0.5),
    'cold': (0.55, 0.78, 1.0), 'ember': (1.0, 0.48, 0.2),
}
AMBIENT = (0.17, 0.17, 0.27)       # cool fill: shadows lean blue, lit parts warm
WALL, PROP, FRONT = 0, 1, 2        # depth layers: back wall, things in the room, posts/beams/floor edge


def view_y(y):
    """Picture row -> row as the game shows it (rows CUT0..CUT1-1 left out), so lights fall
    off over the distance the player sees."""
    return y - min(max(y - CUT0, 0), CUT1 - CUT0)


class Art:
    """A picture in picture coordinates: x0, y0 is its top-left. Pixels hold a material,
    an albedo 0..1 (along the material's ramp), a depth layer and whether they glow.
    render() lights it: coloured lights with falloff, soft shadows that things cast on
    what is behind them, rim light on edges facing a light, ambient occlusion in corners
    and a glow halo around each light."""

    def __init__(self, x0, y0, w, h, seed=1):
        self.x0, self.y0, self.w, self.h = x0, y0, w, h
        self.m = np.full((h, w), -1, int)
        self.v = np.zeros((h, w))
        self.g = np.zeros((h, w), bool)
        self.L = np.zeros((h, w), int)
        self.layer = PROP
        self.lights = []
        self.rng = random.Random(seed)

    def put(self, x, y, mat, v, glow=False):
        i, j = x - self.x0, y - self.y0
        if 0 <= i < self.w and 0 <= j < self.h:
            if mat is None:
                self.m[j, i] = -1
                return
            self.m[j, i] = MATS.index(mat)
            self.v[j, i] = v
            self.g[j, i] = glow
            self.L[j, i] = self.layer

    def rect(self, x0, y0, x1, y1, mat, v, glow=False):
        """Fill x0..x1-1, y0..y1-1."""
        for y in range(y0, y1):
            for x in range(x0, x1):
                self.put(x, y, mat, v, glow)

    def shade(self, x, y, dv):
        i, j = x - self.x0, y - self.y0
        if 0 <= i < self.w and 0 <= j < self.h and self.m[j, i] >= 0:
            self.v[j, i] = float(np.clip(self.v[j, i] + dv, 0, 1))

    def rows(self, x, y, rows, key):
        """Paint character rows; key: char -> (material, brightness[, glow]); '.' = keep."""
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch == '.':
                    continue
                k = key[ch]
                self.put(x + i, y + j, k[0], k[1], len(k) > 2 and k[2])

    def light(self, x, y, r, s, col='lamp'):
        self.lights.append((x, y, r, s, col))

    def albedo(self, j, i):
        rmp = MAT[MATS[self.m[j, i]]]
        t = float(np.clip(self.v[j, i], 0, 1)) * 7
        k = min(6, int(t))
        f = t - k
        return np.array([(rmp[k][c] * (1 - f) + rmp[k + 1][c] * f) / 255 for c in range(3)])

    def lay(self, j, i):
        if 0 <= i < self.w and 0 <= j < self.h and self.m[j, i] >= 0 and not self.g[j, i]:
            return self.L[j, i]
        return -1

    def occluded(self, j, i, lx, ly):
        """0..1: how much of light (lx, ly) things in front of pixel (j, i) block (3 samples, soft)."""
        me = self.L[j, i]
        hit = 0.0
        for ox, oy in ((0, 0), (-3, 1), (3, -1)):
            dx, dy = lx + ox - (i + self.x0), ly + oy - (j + self.y0)
            d = max(1e-6, (dx * dx + dy * dy) ** 0.5)
            ux, uy = dx / d, dy / d
            reach = 9 if me == WALL else 4
            for st in range(1, min(reach, int(d)) + 1):
                l2 = self.lay(int(round(j + uy * st)), int(round(i + ux * st)))
                if l2 > me:
                    hit += 1.0 - (st - 1) / (reach + 2)       # nearer occluders: darker shadow
                    break
        return hit / 3

    def render(self, ambient=1.0):
        h, w = self.m.shape
        occ = (self.m >= 0) & ~self.g
        out = np.zeros((h, w, 3))
        alpha = self.m >= 0
        amb = np.array(AMBIENT) * ambient
        # ambient occlusion: count nearer-layer pixels around each pixel (7x7)
        near = np.zeros((h, w))
        for dj in range(-3, 4):
            for di in range(-3, 4):
                sh = np.zeros((h, w), int) - 1
                ys = slice(max(0, dj), h + min(0, dj))
                yd = slice(max(0, -dj), h + min(0, -dj))
                xs = slice(max(0, di), w + min(0, di))
                xd = slice(max(0, -di), w + min(0, -di))
                sh[yd, xd] = np.where(occ[ys, xs], self.L[ys, xs], -1)
                near += sh > self.L
        ao = 1 - np.clip(near / 49 * 1.3, 0, 0.6)
        for j in range(h):
            for i in range(w):
                if not alpha[j, i]:
                    continue
                px, py = i + self.x0, j + self.y0
                c = self.albedo(j, i)
                if self.g[j, i]:
                    col = c * 1.05
                else:
                    e = amb * ao[j, i]
                    me = self.L[j, i]
                    for lx, ly, r, s, lc in self.lights:
                        dx, dy = lx - px, (view_y(ly) - view_y(py)) * 1.1
                        d = (dx * dx + dy * dy) ** 0.5
                        f = max(0.0, 1 - d / r) ** 1.5 * s
                        if f <= 0.002:
                            continue
                        f *= 1 - 0.75 * self.occluded(j, i, lx, ly)
                        if me > WALL and d > 1:                   # rim light / form shadow
                            ux, uy = dx / d, dy / d
                            toward = self.lay(int(round(j + uy)), int(round(i + ux)))
                            away = self.lay(int(round(j - uy)), int(round(i - ux)))
                            if toward < me:
                                f *= 1.55
                            elif away < me:
                                f *= 0.6
                        e = e + np.array(LIGHT_COL[lc]) * f
                    if me == WALL:
                        e = e * 0.85                              # the back wall sits further away
                    col = c * e * 1.8
                for lx, ly, r, s, lc in self.lights:              # glow in the air
                    d = ((lx - px) ** 2 + ((view_y(ly) - view_y(py)) * 1.1) ** 2) ** 0.5
                    g = max(0.0, 1 - d / (r * 0.38)) ** 2 * s * 0.16
                    col = col + np.array(LIGHT_COL[lc]) * g
                out[j, i] = np.clip(col, 0, 1)
        rgba = np.zeros((h, w, 4))
        rgba[..., :3] = out
        rgba[..., 3] = alpha
        return rgba


def quantize(images, n):
    """Float RGBA pictures -> one shared palette of n colours (k-means), mapped with a 4x4
    ordered dither so gradients stay smooth. Returns uint8 RGBA pictures."""
    px = np.concatenate([im[..., :3][im[..., 3] > 0] for im in images])
    sample = Image.fromarray((px[None] * 255).astype(np.uint8))
    pal = sample.quantize(colors=n, method=Image.Quantize.MEDIANCUT, kmeans=8)
    pal = np.array(pal.getpalette()[:n * 3], float).reshape(n, 3) / 255
    out = []
    for im in images:
        h, w = im.shape[:2]
        ys, xs = np.mgrid[0:h, 0:w]
        d = (BAYER[ys & 3, xs & 3] - 0.47)[..., None] * 0.07
        rgb = np.clip(im[..., :3] + d, 0, 1).reshape(-1, 3)
        best = np.argmin(((rgb[:, None, :] - pal[None]) ** 2).sum(2), axis=1)
        q = np.zeros((h, w, 4), np.uint8)
        q[..., :3] = (pal[best].reshape(h, w, 3) * 255).round().astype(np.uint8)
        q[..., 3] = (im[..., 3] > 0) * 255
        out.append(q)
    return out


# ------------------------------------------------------------------ building blocks
def plank_wall(a, x0, x1, mat='plank', base=0.55):
    """Horizontal boards from the ceiling beam to the floor, 7 rows each, staggered joints."""
    a.layer = WALL
    rng = a.rng
    y = CEIL + 8
    row = 0
    while y < FLOOR:
        tone = base + rng.uniform(-0.07, 0.07)
        off = rng.randint(0, 30)
        for yy in range(y, min(y + 7, FLOOR)):
            k = yy - y
            v = tone + (0.14 if k == 0 else -0.16 if k == 6 else 0)
            for x in range(x0, x1):
                a.put(x, yy, mat, v + (rng.random() - 0.5) * 0.05)
        for x in range(x0 + off % 34, x1, 34):          # board joints
            for yy in range(y, min(y + 6, FLOOR)):
                a.put(x, yy, mat, 0.12)
            a.put(x + 1, y + 1, 'iron', 0.5)             # nail heads
            a.put(x + 1, y + 4, 'iron', 0.5)
        for _ in range((x1 - x0) // 9):                 # grain
            gx, gy, gl = rng.randrange(x0, x1), y + rng.randint(1, 5), rng.randint(3, 8)
            for x in range(gx, min(x1, gx + gl)):
                a.shade(x, gy, -0.1)
        y += 7
        row += 1
    a.layer = PROP


def stone_wall(a, x0, x1):
    """Fieldstone and frost for the fish cellar."""
    rng = a.rng
    a.layer = WALL
    a.rect(x0, CEIL + 8, x1, FLOOR, 'stone', 0.18)
    y = CEIL + 8
    while y < FLOOR:
        hgt = rng.randint(6, 9)
        x = x0 - rng.randint(0, 8)
        while x < x1:
            wdt = rng.randint(9, 16)
            tone = 0.5 + rng.uniform(-0.1, 0.1)
            for yy in range(y + 1, min(y + hgt, FLOOR)):
                for xx in range(max(x + 1, x0), min(x + wdt, x1)):
                    edge = yy == y + 1 or xx == x + 1
                    a.put(xx, yy, 'stone', tone + (0.15 if edge else 0) - 0.1 * ((yy - y) / hgt))
            if rng.random() < 0.45:                       # frost on the top edge
                for xx in range(max(x + 2, x0), min(x + wdt - 1, x1)):
                    if rng.random() < 0.7:
                        a.put(xx, y + 1, 'ice', 0.85)
            x += wdt
        y += hgt
    a.layer = PROP


def ceiling(a, x0, x1, mat='beam'):
    """The beam across the front (FRONT layer) and the underside of the roof going back,
    its boards converging on the room's middle."""
    a.layer = WALL
    cx = (x0 + x1) / 2
    for y in range(CEIL + 8, CEIL + 12):
        k = y - CEIL - 8
        for x in range(x0, x1):
            a.put(x, y, mat, 0.3 - k * 0.04)
    for xf in range(x0 + 3, x1, 9):
        for k in range(4):
            a.put(int(round(cx + (xf - cx) * (1 - 0.05 * k))), CEIL + 8 + k, mat, 0.1)
    a.layer = FRONT
    for y in range(CEIL, CEIL + 8):
        k = y - CEIL
        v = 0.5 if k < 2 else 0.42 if k < 6 else 0.22
        for x in range(x0, x1):
            a.put(x, y, mat, v + (0.06 if k == 2 else 0))
    for x in range(x0 + 6, x1, 18):                     # beam bolts
        a.put(x, CEIL + 3, 'iron', 0.6)
        a.put(x, CEIL + 4, 'iron', 0.3)
    a.layer = PROP


def floor(a, x0, x1):
    """The floor going back (rows FLOOR-6..FLOOR-1, boards converging on the middle, a
    baseboard where it meets the wall) and its front edge (FRONT layer) under the feet."""
    a.layer = WALL
    cx = (x0 + x1) / 2
    for x in range(x0, x1):
        a.put(x, FLOOR - 8, 'beam', 0.45)
        a.put(x, FLOOR - 7, 'beam', 0.2)
    for y in range(FLOOR - 6, FLOOR):
        k = FLOOR - 1 - y                                  # 0 = nearest row
        for x in range(x0, x1):
            a.put(x, y, 'plank', 0.62 - k * 0.06)
    for xf in range(x0 + 2, x1, 7):
        for k in range(6):
            a.put(int(round(cx + (xf - cx) * (1 - 0.035 * k))), FLOOR - 1 - k, 'plank', 0.28)
    a.layer = FRONT
    for y in range(FLOOR, FLOOR + 6):
        k = y - FLOOR
        v = 0.6 if k == 0 else 0.45 if k < 3 else 0.28 if k < 5 else 0.12
        for x in range(x0, x1):
            a.put(x, y, 'plank', v)
    rng = a.rng
    for x in range(x0 + rng.randint(0, 9), x1, 23):
        for y in range(FLOOR, FLOOR + 5):
            a.put(x, y, 'plank', 0.12)
    a.layer = PROP


def post(a, x, y0=CEIL, y1=FLOOR + 6):
    """A 4-wide timber post: lit side, body, shadow."""
    a.layer = FRONT
    for y in range(y0, y1):
        for i, v in enumerate((0.62, 0.5, 0.42, 0.2)):
            a.put(x + i, y, 'beam', v)
    for y in (CEIL + 12, FLOOR - 10):
        a.put(x + 1, y, 'iron', 0.6)
    a.layer = PROP


def lantern(a, x, y_top, chain=8):
    """A hanging lantern; x is its centre. Lights the room around it."""
    for y in range(CEIL + 8, CEIL + 8 + chain):
        a.put(x, y, 'iron', 0.5 if y % 2 else 0.3)
    y = CEIL + 8 + chain
    a.rows(x - 3, y, ['..III..',
                      '.IiiiI.',
                      'IAGFGAI',
                      'IGFfFGI',
                      'IGFfFGI',
                      'IAGFGAI',
                      '.IiiiI.',
                      '..III..'],
           {'I': ('iron', 0.3), 'i': ('iron', 0.55), 'A': ('amber', 0.55, 1), 'G': ('amber', 0.85, 1),
            'F': ('flame', 0.8, 1), 'f': ('flame', 1.0, 1)})
    a.light(x, y + 4, 60, 0.85, 'lamp')


def round_log(a, x, y, mat='beam'):
    """A log end, 6x6, for piles drawn into the art."""
    a.rows(x, y, ['.KKKK.', 'KbsbsK', 'KsSSsK', 'KsSSsK', 'KbsbsK', '.KKKK.'],
           {'K': ('beam', 0.15), 'b': ('straw', 0.45), 's': ('straw', 0.6), 'S': ('straw', 0.78)})


# ------------------------------------------------------------------ the core
def draw_core(a):
    x0, x1 = CORE_X0, CORE_X1
    plank_wall(a, x0 + 4, x1 - 4)
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x0)
    post(a, x1 - 4)
    post(a, 444)                                          # between the stove side and the ladder

    # stovepipe: from the stove top up through the beam and the soil to the surface pipe
    for y in range(56, 127):
        for i, v in enumerate((0.25, 0.6, 0.45, 0.2)):
            a.put(PIPE - 1 + i, y, 'iron', v)
    for y in (90, 76):
        for i in range(-2, 4):
            a.put(PIPE + i - 1 + 1, y, 'iron', 0.55)

    # brick stove, rows 126..151; firebox where SPR_a_fire draws (367..386, 134..145)
    sx0, sx1 = 354, 401
    a.rect(sx0, 126, sx1, 129, 'iron', 0.5)
    for x in range(sx0, sx1):
        a.put(x, 126, 'iron', 0.75)
        a.put(x, 128, 'iron', 0.25)
    for y in range(129, FLOOR):
        course = (y - 129) // 4
        for x in range(sx0 + 1, sx1 - 1):
            joint = (y - 129) % 4 == 3 or (x + (course % 2) * 4) % 8 == 0
            a.put(x, y, 'brick', 0.18 if joint else 0.55 + ((x * 7 + course * 13) % 5) * 0.03)
        a.put(sx0, y, 'brick', 0.2)
        a.put(sx1 - 1, y, 'brick', 0.2)
    a.rect(364, 131, 390, 149, 'iron', 0.3)               # firebox frame
    a.rect(365, 132, 389, 148, 'iron', 0.55)
    for y in range(133, 148):                              # glowing inside (the fire sprite covers most)
        for x in range(366, 388):
            a.put(x, y, 'flame', 0.05 + 0.25 * (y - 133) / 15, True)
    a.rect(366, 147, 388, 148, 'flame', 0.55, True)        # embers
    a.light(377, 140, 84, 0.85, 'stove')

    # log box by the stove
    bx = 405
    a.rect(bx, 141, bx + 26, FLOOR, 'beam', 0.45)
    for x in range(bx, bx + 26):
        a.put(x, 141, 'beam', 0.7)
        a.put(x, 146, 'beam', 0.3)
    for y in range(141, FLOOR):
        a.put(bx, y, 'beam', 0.2)
        a.put(bx + 25, y, 'beam', 0.2)
    for i, (lx, ly) in enumerate(((bx + 2, 135), (bx + 8, 135), (bx + 14, 135), (bx + 5, 129), (bx + 11, 129))):
        round_log(a, lx, ly)

    # dried fish on a string over the stove, jars on a shelf, a lantern
    for x in range(352, 404):
        a.put(x, 79 + (abs(x - 378) // 9 == 0), 'straw', 0.6)
    for i, fx in enumerate(range(356, 402, 9)):
        a.rows(fx, 80, ['.s.', 'FFF', 'FfF', 'FfF', 'FFF', '.F.', 'FFF', 'F.F'],
               {'s': ('straw', 0.6), 'F': ('smoked', 0.45), 'f': ('smoked', 0.7)})
    a.rect(404, 96, 442, 98, 'beam', 0.55)
    a.rect(404, 98, 442, 99, 'beam', 0.2)
    for i, (jx, mat) in enumerate(((406, 'amber'), (413, 'green'), (420, 'red'), (427, 'amber'), (434, 'green'))):
        a.rows(jx, 87, ['.II.', 'GggG', 'GhgG', 'GggG', 'GhgG', 'GggG', 'GggG', 'GGGG', '.GG.'],
               {'I': ('iron', 0.55), 'G': (mat, 0.4), 'g': (mat, 0.62), 'h': (mat, 0.9)})
    lantern(a, 424, 74, chain=4)

    # ladder shaft: a gap in the beam, plank-lined shaft through the soil, the ladder
    a.rect(447, 56, 466, CEIL + 8, 'beam', 0.18)
    for y in range(56, CEIL + 8):
        a.put(447, y, 'beam', 0.5)
        a.put(465, y, 'beam', 0.35)
    for y in range(50, FLOOR):
        for x, v in ((449, 0.65), (450, 0.45), (462, 0.6), (463, 0.4)):
            a.put(x, y, 'beam', v)
        if y % 6 == 0:
            for x in range(451, 462):
                a.put(x, y, 'beam', 0.6)
                a.put(x, y + 1, 'beam', 0.3)

    # bed: SPR_a_sleep (40x20) lies at 465..504, rows 122..141, on the mattress top (row 142)
    a.rect(465, 132, 469, FLOOR, 'beam', 0.5)              # headboard
    a.rect(465, 132, 469, 133, 'beam', 0.75)
    a.rect(503, 138, 507, FLOOR, 'beam', 0.5)              # footboard
    a.rect(503, 138, 507, 139, 'beam', 0.75)
    a.rect(469, 142, 503, 146, 'wool', 0.6)                # mattress
    a.rect(469, 142, 503, 143, 'wool', 0.8)
    a.rect(469, 146, 503, 149, 'beam', 0.45)               # frame
    a.rect(469, 146, 503, 147, 'beam', 0.65)
    a.rect(470, 149, 472, FLOOR, 'beam', 0.3)
    a.rect(500, 149, 502, FLOOR, 'beam', 0.3)
    a.rows(470, 137, ['.WWWWWWWW.', 'WWwwwwwwWW', 'WwwwwwwwwW', 'WWWWWWWWWW', '.wwwwwwww.'],
           {'W': ('wool', 0.62), 'w': ('wool', 0.85)})     # pillow
    for y in range(139, 146):                              # folded check quilt
        for x in range(481, 503):
            chk = ((x // 3) + (y // 3)) % 2
            a.put(x, y, 'red', 0.62 if chk else 0.35)
    for x in range(481, 503):
        a.put(x, 139, 'red', 0.8)
    a.rect(470, FLOOR - 1, 500, FLOOR, 'blue', 0.45)       # rag rug
    for x in range(470, 500, 3):
        a.put(x, FLOOR - 1, 'red', 0.5)

    # over the bed: a framed picture of a big pike, and a candle on a shelf
    a.rect(472, 78, 500, 98, 'beam', 0.6)
    a.rect(474, 80, 498, 96, 'wool', 0.7)
    a.rows(477, 85, ['..GGGGGGGGGGGG..', 'GGgGgGgGgGgGgGGG.', '.GGGGGGGGGGGGGGgG', '...G.....G.......'],
           {'G': ('green', 0.4), 'g': ('green', 0.7)})
    a.rect(486, 92, 490, 94, 'red', 0.5)                   # little title tag
    candle_x = 502
    a.rect(candle_x - 4, 99, candle_x + 3, 101, 'beam', 0.5)
    a.rows(candle_x - 1, 93, ['.f.', '.F.', 'WWW', 'Www', 'Www', 'WWW'],
           {'f': ('flame', 1.0, 1), 'F': ('flame', 0.7, 1), 'W': ('wool', 0.65), 'w': ('wool', 0.85)})
    a.light(candle_x, 94, 46, 0.6, 'candle')


# ------------------------------------------------------------------ rooms
def room_frame(a, x0, cellar=False):
    if cellar:
        stone_wall(a, x0 + 4, x0 + ROOM_W)
    else:
        plank_wall(a, x0 + 4, x0 + ROOM_W)
    ceiling(a, x0, x0 + ROOM_W)
    floor(a, x0, x0 + ROOM_W)
    post(a, x0)


def draw_workshop(a, x0):
    room_frame(a, x0)
    # pegboard with tools
    a.rect(x0 + 8, 76, x0 + 68, 100, 'beam', 0.35)
    a.rect(x0 + 8, 76, x0 + 68, 77, 'beam', 0.6)
    for y in range(79, 99, 4):
        for x in range(x0 + 10, x0 + 67, 4):
            a.put(x, y, 'beam', 0.15)
    I = {'K': ('iron', 0.25), 'i': ('iron', 0.55), 'S': ('iron', 0.8), 'W': ('beam', 0.6), 'w': ('beam', 0.4),
         'R': ('red', 0.6), 'Y': ('straw', 0.7)}
    a.rows(x0 + 11, 79, ['iSSi', 'iSSi', '.W..', '.W..', '.W..', '.W..', '.w..', '.w..', '.w..'], I)   # hammer
    a.rows(x0 + 18, 79, ['WWw..............', 'WRWiSSSSSSSSSSSSi', 'WWwiSSSSSSSSSSSi.', '...iKiKiKiKiKiK..'], I)  # saw
    a.rows(x0 + 38, 79, ['.KSSi', 'KSSSi', 'KSSi.', '..W..', '..W..', '..W..', '..W..', '..w..', '..w..', '..w..'], I)   # axe
    a.rows(x0 + 46, 79, ['.ii.', 'iSSi', 'iSi.', '.iSi', 'iSi.', '.iSi', 'iSi.', '.iSi', 'iSi.', '.ii.'], I)   # auger bit
    a.rows(x0 + 54, 79, ['RRRRRR', 'RYYYYR', 'RRRRRR', '..ii..', '..ii..', '.KKKK.', '.KiiK.', '.KKKK.'], I)  # lure tin + pliers
    a.rows(x0 + 61, 79, ['WWWW', 'WiiW', 'WiiW', 'WWWW', '.ww.', '.ww.', '.ww.'], I)   # plane
    # workbench: top at 130, legs, lower shelf, vise
    a.rect(x0 + 8, 130, x0 + 68, 134, 'beam', 0.55)
    a.rect(x0 + 8, 130, x0 + 68, 131, 'straw', 0.6)
    a.rect(x0 + 8, 133, x0 + 68, 134, 'beam', 0.25)
    for lx in (x0 + 11, x0 + 62):
        a.rect(lx, 134, lx + 3, FLOOR, 'beam', 0.45)
        a.rect(lx, 134, lx + 1, FLOOR, 'beam', 0.6)
    a.rect(x0 + 11, 144, x0 + 65, 146, 'beam', 0.45)
    a.rect(x0 + 11, 144, x0 + 65, 145, 'beam', 0.6)
    a.rows(x0 + 12, 126, ['.KKKK.', 'KiSSiK', 'KiiiiK', 'KKKKKK'], I)   # vise jaws on the bench
    a.rows(x0 + 20, 128, ['YYYYYYYYYYYYYY', 'WwWwWwWwWwWwWw'], I)          # plank in work
    a.rows(x0 + 40, 128, ['.Y.Y..Y', 'Y..Y.Y.'], I)                       # shavings
    a.rows(x0 + 52, 127, ['.RRR.', 'RYRYR', '.RRR.'], I)                  # half-painted lure
    for i, lx in enumerate((x0 + 18, x0 + 26, x0 + 34, x0 + 42)):
        round_log(a, lx, 138)
    lantern(a, x0 + 38, 74, chain=3)


def draw_shed(a, x0):
    room_frame(a, x0)
    # racks: logs are drawn by the game (SPR_log grid), the art gives the frame
    for rx in (x0 + 6, x0 + 65):
        a.rect(rx, 126, rx + 3, FLOOR, 'beam', 0.45)
        a.rect(rx, 126, rx + 1, FLOOR, 'beam', 0.65)
    a.rect(x0 + 6, FLOOR - 2, x0 + 68, FLOOR, 'beam', 0.5)
    a.rect(x0 + 6, 126, x0 + 68, 127, 'beam', 0.5)
    # on the wall: a bucksaw, a hatchet, a coil of rope
    I = {'K': ('iron', 0.25), 'i': ('iron', 0.55), 'S': ('iron', 0.8), 'W': ('beam', 0.65), 'w': ('beam', 0.42),
         'Y': ('straw', 0.55), 'y': ('straw', 0.8)}
    a.rows(x0 + 8, 78, ['WWWWWWWWWWWWWWWWWWWWWW',
                        'W....................W',
                        'W.........ww.........W',
                        'W.........ww.........W',
                        'W....................W',
                        'iSSSSSSSSSSSSSSSSSSSSi',
                        '.KiKiKiKiKiKiKiKiKiKi.'], I)
    a.rows(x0 + 36, 80, ['.KSS', 'KSSS', 'KSS.', '.W..', '.W..', '.W..', '.w..', '.w..'], I)
    a.rows(x0 + 46, 78, ['..yYYy..', '.Y....Y.', 'y..YY..y', 'Y.Y..Y.Y', 'Y.Y..Y.Y', 'y..YY..y', '.Y....Y.', '..yYYy..',
                         '...YY...', '...Y....'], I)
    a.rows(x0 + 58, 78, ['.WW.', 'WwwW', 'WwwW', 'WwwW', 'WwwW', 'WwwW', '.WW.'], I)   # snowshoe
    lantern(a, x0 + 36, 74, chain=2)


def draw_cellar(a, x0):
    room_frame(a, x0, cellar=True)
    # ice blocks and two shelves; the game lays the stored fish on them (rows 130 and 141)
    I = {'I': ('ice', 0.45), 'i': ('ice', 0.7), 'h': ('ice', 0.95), 'W': ('beam', 0.6), 'w': ('beam', 0.35)}
    for bx in (x0 + 6, x0 + 26, x0 + 46):
        for y in range(142, FLOOR):
            for x in range(bx, bx + 19):
                edge = y == 142 or x == bx
                a.put(x, y, 'ice', 0.85 if edge else 0.5 + 0.12 * ((x + y) % 5 == 0))
        a.put(bx + 4, 145, 'ice', 1.0)
        a.put(bx + 5, 146, 'ice', 1.0)
    a.rect(x0 + 6, 131, x0 + 68, 133, 'beam', 0.6)
    a.rect(x0 + 6, 133, x0 + 68, 134, 'beam', 0.25)
    for lx in (x0 + 7, x0 + 66):
        a.rect(lx, 134, lx + 2, 142, 'beam', 0.4)
    # icicles from the beam, a frosty lamp with a cold glass, salt barrel up top
    for x in range(x0 + 6, x0 + 70, 5):
        for k in range(a.rng.randint(1, 4)):
            a.put(x, CEIL + 8 + k, 'ice', 0.9 - k * 0.15)
    a.rows(x0 + 10, 84, ['.wWWWWWw.', 'wWWWWWWWw', 'iiiiiiiii', 'wWWWWWWWw', 'wWWWWWWWw', 'iiiiiiiii', 'wWWWWWWWw',
                         '.wWWWWWw.'], I)
    a.rows(x0 + 52, 86, ['.hh.', 'hiih', 'hIIh', 'hiih', 'hIIh', '.hh.'], I)    # ice-saw handle? a jar of roe
    for y in range(CEIL + 8, CEIL + 14):
        a.put(x0 + 38, y, 'iron', 0.45)
    a.rows(x0 + 35, CEIL + 14, ['..I..', '.IiI.', 'IihiI', 'IihiI', '.III.'],
           {'I': ('iron', 0.4), 'i': ('ice', 0.8, 1), 'h': ('ice', 1.0, 1)})
    a.light(x0 + 38, CEIL + 17, 56, 0.7, 'cold')


def draw_smoke(a, x0):
    room_frame(a, x0)
    # smoke cabinet: stone fire box under a plank box, a chimney up to the surface
    a.rect(x0 + 8, 138, x0 + 34, FLOOR, 'stone', 0.45)
    for y in range(138, FLOOR):
        for x in range(x0 + 8, x0 + 34):
            if (y - 138) % 4 == 3 or (x + ((y - 138) // 4) * 3) % 7 == 0:
                a.put(x, y, 'stone', 0.2)
    a.rect(x0 + 14, 143, x0 + 28, FLOOR, 'iron', 0.2)
    for x in range(x0 + 15, x0 + 27):
        for y in range(146, FLOOR):
            a.put(x, y, 'flame', 0.25 + 0.4 * ((x * 5 + y * 3) % 7 == 0), True)
    a.light(x0 + 21, 148, 50, 0.8, 'ember')
    a.rect(x0 + 8, 126, x0 + 34, 138, 'beam', 0.4)
    for x in range(x0 + 8, x0 + 34, 4):
        a.rect(x, 126, x + 1, 138, 'beam', 0.22)
    a.rect(x0 + 8, 126, x0 + 34, 127, 'beam', 0.65)
    for y in range(36, 126):                               # chimney
        for i, v in enumerate((0.25, 0.6, 0.45, 0.2)):
            a.put(x0 + 19 + i, y, 'iron', v)
    a.rows(x0 + 16, 34, ['KKKKKKKKKK', '.iiiiiiii.'], {'K': ('iron', 0.3), 'i': ('iron', 0.6)})
    # racks of fish hanging in the smoke, haze near the ceiling
    for ry in (78, 92):
        a.rect(x0 + 8, ry, x0 + 68, ry + 1, 'beam', 0.55)
        for fx in range(x0 + 10, x0 + 66, 6):
            a.rows(fx, ry + 1, ['.s.', 'FfF', 'FfF', 'FFF', '.F.', 'F.F'],
                   {'s': ('straw', 0.5), 'F': ('smoked', 0.5), 'f': ('smoked', 0.78)})
    for y in range(CEIL + 8, CEIL + 13):
        for x in range(x0 + 4, x0 + ROOM_W):
            if (x + y * 3) % 5 == 0 and a.rng.random() < 0.6:
                a.put(x, y, 'stone', 0.75)
    # cleaning table with a board, a knife and a fish
    a.rect(x0 + 40, 136, x0 + 68, 139, 'beam', 0.55)
    a.rect(x0 + 40, 136, x0 + 68, 137, 'beam', 0.72)
    for lx in (x0 + 42, x0 + 64):
        a.rect(lx, 139, lx + 2, FLOOR, 'beam', 0.4)
    a.rows(x0 + 44, 131, ['......FFFFFFF..', '.F.FFffffffffF.', 'FFFFfffffffFFF.', '.F..FFFFFFFF...', 'WWWWWWWWWWWWWWW'],
           {'F': ('fish', 0.45), 'f': ('fish', 0.75), 'W': ('straw', 0.6)})
    a.rows(x0 + 60, 133, ['iSSSSww'], {'i': ('iron', 0.4), 'S': ('iron', 0.85), 'w': ('beam', 0.4)})
    lantern(a, x0 + 54, 74, chain=2)


def draw_face(a, x0):
    """Bare earth, roots and stones, a shovel; the post at the right edge is the leftmost
    room's own (drawn over by it again)."""
    rng = a.rng
    for y in range(CEIL - 2, FLOOR + 7):
        edge = x0 + 4 + int(3 * np.sin(y * 0.4) + rng.random() * 2)
        for x in range(edge, x0 + 13):
            a.put(x, y, 'dirt', 0.35 + 0.25 * ((x - edge) < 1) + (rng.random() - 0.5) * 0.15)
    for _ in range(10):
        sx, sy = rng.randint(x0 + 6, x0 + 11), rng.randint(CEIL, FLOOR)
        a.put(sx, sy, 'stone', 0.55)
        a.put(sx + 1, sy, 'stone', 0.4)
    for y in range(CEIL + 4, CEIL + 30, 3):                  # roots
        a.put(x0 + 9 + (y % 4), y, 'straw', 0.35)
    for y in range(FLOOR - 4, FLOOR):                        # dirt heap
        for x in range(x0 + 6 - (FLOOR - y), x0 + 13):
            a.put(x, y, 'dirt', 0.5)
    a.rows(x0 + 7, 127, ['.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.', '.w.',
                         '.w.', '.w.', '.w.', 'iii', 'iSi', 'iSi', 'iSi', '.i.'],
           {'w': ('beam', 0.6), 'i': ('iron', 0.4), 'S': ('iron', 0.75)})
    post(a, x0 + 12)


# ------------------------------------------------------------------ output
def soil_world():
    """world_v6 with the old bunker's rows replaced by the soil texture (period 252; the
    76 px the bunker was widened by shift it to 328 on the right)."""
    w = np.array(Image.open(os.path.join(PNG, 'world_v6.png')).convert('RGBA'))
    out = w.copy()
    for x in range(CORE_X0 - 16, 590):
        sx = x - 252 if x < 505 else x - 328
        out[56:172, x] = w[56:172, sx]
    return out


def stamp(dst, art, rgba):
    m = rgba[..., 3] > 0
    sub = dst[art.y0:art.y0 + art.h, art.x0:art.x0 + art.w]
    sub[m] = rgba[m]


def smoked_icon(src, dst):
    """Cooked fish icon -> smoked: browner, warm amber flesh."""
    a = np.array(Image.open(os.path.join(PNG, src)).convert('RGBA')).astype(float)
    m = a[..., 3] > 0
    lum = (0.3 * a[..., 0] + 0.55 * a[..., 1] + 0.15 * a[..., 2]) / 255
    rmp = MAT['smoked']
    out = np.zeros(a.shape, np.uint8)
    for y, x in zip(*np.nonzero(m)):
        if lum[y, x] < 0.12:                                 # keep the dark outline
            out[y, x] = a[y, x]
        else:
            out[y, x, :3] = rmp[min(7, 1 + int(lum[y, x] * 7))]
            out[y, x, 3] = 255
    Image.fromarray(out).save(os.path.join(PNG, dst))


# Lights, as game.c's LIGHTS table needs them for the flicker (picture x, row, radius):
# core stove 377,140 r84 / lantern 424,82 r60 / candle 502,94 r36; workshop lantern 310,81;
# woodshed lantern 236,80; cellar lamp 166,83 (cold, steady); smokehouse lantern 110,80, fire 77,148 r50.
N_COLOURS = 140                     # the bunker's share of the 255-colour palette


def main():
    world = soil_world()
    core = Art(CORE_X0 - 2, 46, CORE_X1 - CORE_X0 + 4, ROOM_Y1 - 46, seed=7)
    draw_core(core)
    arts, pics = [core], [core.render()]
    draw = dict(workshop=draw_workshop, shed=draw_shed, cellar=draw_cellar, smoke=draw_smoke)
    for k, name in enumerate(ROOMS):
        x0 = CORE_X0 - ROOM_W * (k + 1)
        a = Art(x0, ROOM_Y0, ROOM_W, ROOM_Y1 - ROOM_Y0, seed=11 + k)
        draw[name](a, x0)
        arts.append(a)
        pics.append(a.render(1.2 if name == 'cellar' else 1.0))
    a = Art(0, ROOM_Y0, 16, ROOM_Y1 - ROOM_Y0, seed=5)
    draw_face(a, 0)
    a.light(26, 112, 60, 0.6, 'lamp')                        # light from the room beside it
    arts.append(a)
    pics.append(a.render())
    pics = quantize(pics, N_COLOURS)
    stamp(world, core, pics[0])
    Image.fromarray(world).save(os.path.join(PNG, 'world_v7.png'))
    print('world_v7.png', world.shape[1], 'x', world.shape[0])
    for k, name in enumerate(ROOMS):
        Image.fromarray(pics[1 + k]).save(os.path.join(PNG, 'room_%s.png' % name))
    Image.fromarray(pics[-1]).save(os.path.join(PNG, 'room_face.png'))
    smoked_icon('i_pc.png', 'i_ps.png')
    smoked_icon('i_kc.png', 'i_ks.png')
    print('rooms:', ', '.join(ROOMS), '+ face, smoked icons; %d colours' % N_COLOURS)


if __name__ == '__main__':
    main()
