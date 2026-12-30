#!/usr/bin/env python3
"""The bunker in 8-bit colour: a warm, lamp-lit dugout that grows to the left.

Writes into art/png/:
  world_v7.png      world_v6.png with the old bunker replaced by soil, and the core
                    (stove, ladder, clothes) painted in: the bunker you start with
  room_*.png        the rooms the player digs, in order (workshop, woodshed, fish cellar,
                    smoke sauna); game.c stamps each into the unpacked world picture
  room_bed.png      the lower floor's sleeping room (python3 art/bunker.py bed)
  room_aqua.png, room_altar.png, room_worms.png, room_smithy.png   its aquarium, bone altar, worm room and smithy,
                    legend.png the fish (python3 art/bunker.py aqua)
  (python3 art/bunker.py woodbox: only the log rack, jar shelf and calendar, into world_v7 and v8)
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
import sys
import random

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, 'png')

CORE_X0, CORE_X1 = 344, 512
ROOM_W = 72
ROOMS = ['workshop', 'shed', 'cellar', 'still']   # dig order (Silver, Dec 21: the woodshed before the fish cellar)
SEED = dict(workshop=11, shed=12, cellar=13)       # kept from the first order so redraws match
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
    'copper': ramp('#1e0c0a', '#a4562a', '#ffd0a0'),
    'glass': ramp('#101a24', '#6c8ca0', '#f4fcff'),
}
MATS = list(MAT)


LIGHT_COL = {                      # light colours (linear-ish RGB multipliers)
    'lamp': (1.0, 0.74, 0.44), 'stove': (1.0, 0.56, 0.26), 'candle': (1.0, 0.8, 0.5),
    'cold': (0.55, 0.78, 1.0), 'ember': (1.0, 0.48, 0.2),
}
HAZE_COL = (0.46, 0.38, 0.32)       # smoke in the smoke room, lit warm by the hearth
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
        haze = getattr(self, 'haze', 0)
        if haze:                                              # smoke hanging in the air: thick under the ceiling
            ys = np.arange(h)[:, None] + self.y0
            k = np.clip(1 - (ys - CEIL - 8) / (FLOOR - CEIL - 8), 0, 1) ** 1.3 * 0.8 + 0.2
            xs = np.arange(w)[None, :] + self.x0
            k = k * (0.8 + 0.2 * np.sin(xs * 0.31 + ys * 0.17) * np.sin(xs * 0.13 - ys * 0.29))
            k = k * (ys >= CEIL + 8) * (self.L != FRONT)
            k = (k * haze)[..., None] * alpha[..., None]
            out = out * (1 - k) + np.array(HAZE_COL) * k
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


def log_wall(a, x0, x1, seed=5):
    """A wall of round logs, 7 rows each with moss in the seams (Silver, Dec 24: "make some of the walls log wall"): the
    woodshed and the sleeping room; the smoke sauna has its own sooty ones. Its own random numbers, so whatever is
    drawn after it stays as it was."""
    a.layer = WALL
    rng = random.Random(seed)
    for n, y in enumerate(range(CEIL + 8, FLOOR, 7)):
        tone = rng.uniform(-0.05, 0.05)
        for k, v in enumerate((0.5, 0.78, 0.68, 0.55, 0.4, 0.24)):     # lit from above, dark underneath
            for x in range(x0, x1):
                if y + k < FLOOR:
                    a.put(x, y + k, 'plank', v + tone + (rng.random() - 0.5) * 0.05)
        for x in range(x0, x1):
            if y + 6 < FLOOR:
                a.put(x, y + 6, 'green' if rng.random() < 0.35 else 'dirt', 0.22)
        for _ in range((x1 - x0) // 10):                                # cracks along the log
            gx, gy = rng.randrange(x0, x1), y + rng.randint(2, 4)
            for x in range(gx, min(x1, gx + rng.randint(4, 10))):
                if gy < FLOOR:
                    a.shade(x, gy, -0.14)
        if n % 2 == 0 and x1 - x0 > 20:                                 # a knot
            kx = rng.randrange(x0 + 6, x1 - 6)
            for dx, dy, v in ((0, 2, 0.2), (1, 2, 0.28), (0, 3, 0.28), (1, 3, 0.2), (-1, 2, 0.45), (2, 3, 0.45)):
                if y + dy < FLOOR:
                    a.put(kx + dx, y + dy, 'plank', v)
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


def post(a, x, y0=CEIL, y1=FLOOR + 6, lift=0.0):
    """A 4-wide timber post: lit side, body, shadow."""
    a.layer = FRONT
    for y in range(y0, y1):
        for i, v in enumerate((0.62, 0.5, 0.42, 0.2)):
            a.put(x + i, y, 'beam', min(1, v + (lift if i < 3 else 0)))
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


def hang_fish(a, x, y, tone=0.0, flip=False):
    """A smoked fish hung sideways from a hook (9x5; Silver: the old upright ones looked like
    chickens): string, golden body with a darker back, eye, forked tail."""
    rows = ['..s......', '..s......', '.KFFFFF.F', 'EfhfffFFF', '.FffffF.F']
    if flip:
        rows = [r[::-1] for r in rows]
    a.rows(x, y, rows, {'s': ('straw', 0.55), 'K': ('smoked', 0.3 + tone), 'F': ('smoked', 0.45 + tone),
                        'f': ('smoked', 0.7 + tone), 'h': ('amber', 0.92), 'E': ('beam', 0.05)})


def clothes_line(a, x0, x1, y, sag):
    """Twine strung from nail to nail, sagging in the middle."""
    for x in range(x0, x1 + 1):
        t = (x - x0) / max(1, x1 - x0)
        a.put(x, y + int(round(sag * (1 - (2 * t - 1) ** 2))), 'straw', 0.38 + 0.08 * (x % 3 == 0))
    a.put(x0, y, 'iron', 0.6)
    a.put(x1, y, 'iron', 0.6)


def rag_rug(a, x0, x1, cols=('red', 'blue', 'straw', 'green')):
    """A woven rag rug on the floor (Estonian kaltsuvaip): stripes across, fringe at the ends.
    Every room has one in its own colours, so they belong together."""
    for x in range(x0, x1):
        c = cols[((x - x0) // 3) % len(cols)]
        for y in range(FLOOR - 4, FLOOR):
            a.put(x, y, c, 0.38 + 0.18 * ((x + y) % 2) + (0.12 if y == FLOOR - 4 else 0))
    for y in range(FLOOR - 4, FLOOR):
        if y % 2:
            a.put(x0 - 1, y, 'wool', 0.6)
            a.put(x1, y, 'wool', 0.6)


def herbs(a, x, y, mat='green', n=7):
    """A bundle of dried herbs hung upside down from the beam."""
    for k in range(y, y + 3):
        a.put(x + 1, k, 'straw', 0.5)
    a.rect(x, y + 3, x + 3, y + 4, 'red', 0.5)
    for k in range(n):
        w = 1 + k // 2
        for i in range(-w + 1, w + 2):
            if (i + k) % 2 == 0 or abs(i) < w - 1:
                a.put(x + 1 + i, y + 4 + k, mat, 0.35 + 0.35 * ((i + k) % 3 == 0))


# ------------------------------------------------------------------ the core
def draw_clothes(a):
    """The changing room's things, at the stove room's right end (Silver, Dec 27: they changed places with the bed, then "one single room")."""
    # coat pegs: a fur hat, a scarf and a coat; felt boots under them
    a.rect(470, 83, 508, 85, 'beam', 0.55)
    a.rect(470, 85, 508, 86, 'beam', 0.25)
    for px_ in (474, 486, 500):
        a.put(px_, 86, 'beam', 0.6)
        a.put(px_, 87, 'beam', 0.4)
    a.rows(470, 87, ['.FFFFFFF.', 'FfFfFfFfF', 'FFfFfFfFF', '.RRRRRRR.'],
           {'F': ('smoked', 0.3), 'f': ('smoked', 0.55), 'R': ('red', 0.5)})          # fur hat
    a.rows(483, 87, ['.rr.', 'rRrR', 'RrRr', 'rRrR', 'RrRr', 'rRrR', 'RrRr', 'rR..', 'Rr..', 'w.w.'],
           {'r': ('red', 0.45), 'R': ('red', 0.72), 'w': ('wool', 0.8)})              # scarf
    a.rows(494, 87, ['..BBBB..', '.BbbbbB.', 'BBbbbbBB', 'BbbbbbbB', 'BbbIbbbB', 'BbbbbbbB',
                      'BbbIbbbB', 'BbbbbbbB', 'BbbbbbbB', 'BbbbbbbB', 'BbbbbbbB', '.BBBBBB.'],
           {'B': ('blue', 0.3), 'b': ('blue', 0.52), 'I': ('iron', 0.7)})               # coat
    for bx in (474, 482):                                                              # felt boots
        a.rows(bx, FLOOR - 9, ['WWWW.', 'WwwW.', 'WwwW.', 'WwwW.', 'WwwW.', 'WwwWW', 'WwwwW', 'WWWWW'],
               {'W': ('wool', 0.42), 'w': ('wool', 0.62)})
    rag_rug(a, 470, 504, ('red', 'wool', 'green', 'wool'))
    lantern(a, 491, 0, chain=1)


def draw_bed(a):
    """The sleeping room's things, on the lower floor left of the ladder."""
    # bed: SPR_a_sleep (40x20) lies at 401..440, rows 180..199, on the mattress top (row 200)
    a.rect(439, 196, 443, FLOOR, 'beam', 0.5)              # footboard
    a.rect(439, 196, 443, 197, 'beam', 0.75)
    a.rect(405, 200, 439, 204, 'wool', 0.6)                # mattress
    a.rect(405, 200, 439, 201, 'wool', 0.8)
    a.rect(405, 204, 439, 207, 'beam', 0.45)               # frame
    a.rect(405, 204, 439, 205, 'beam', 0.65)
    a.rect(406, 207, 408, FLOOR, 'beam', 0.3)
    a.rect(436, 207, 438, FLOOR, 'beam', 0.3)
    a.rows(406, 195, ['.WWWWWWWW.', 'WWwwwwwwWW', 'WwwwwwwwwW', 'WWWWWWWWWW', '.wwwwwwww.'],
           {'W': ('wool', 0.62), 'w': ('wool', 0.85)})     # pillow
    for y in range(197, 204):                              # folded check quilt
        for x in range(417, 439):
            chk = ((x // 3) + (y // 3)) % 2
            a.put(x, y, 'red', 0.62 if chk else 0.35)
    for x in range(417, 439):
        a.put(x, 197, 'red', 0.8)
    a.rect(406, FLOOR - 1, 436, FLOOR, 'blue', 0.45)       # rag rug
    for x in range(406, 436, 3):
        a.put(x, FLOOR - 1, 'red', 0.5)

    # over the bed: a framed picture of a big pike, and a candle on a shelf
    a.rect(408, 170, 436, 190, 'beam', 0.6)
    a.rect(410, 172, 434, 188, 'wool', 0.7)
    a.rows(413, 177, ['..GGGGGGGGGGGG..', 'GGgGgGgGgGgGgGGG.', '.GGGGGGGGGGGGGGgG', '...G.....G.......'],
           {'G': ('green', 0.4), 'g': ('green', 0.7)})
    a.rect(422, 184, 426, 186, 'red', 0.5)                   # little title tag
    candle_x = 438
    a.rect(candle_x - 4, 189, candle_x + 3, 191, 'beam', 0.5)
    a.rows(candle_x - 1, 183, ['.f.', '.F.', 'WWW', 'Www', 'Www', 'WWW'],
           {'f': ('flame', 1.0, 1), 'F': ('flame', 0.7, 1), 'W': ('wool', 0.65), 'w': ('wool', 0.85)})
    a.light(candle_x, 184, 46, 0.6, 'candle')


def draw_core(a):
    x0, x1 = CORE_X0, CORE_X1
    plank_wall(a, x0 + 4, x1 - 4)
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x0)
    post(a, x1 - 4)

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

    # log rack by the stove: empty here, the game stacks the logs that are really there (Silver, Dec 22)
    bx = 404
    a.rect(bx, 129, bx + 38, FLOOR, 'beam', 0.2)           # its shadowed back
    for px in (bx, bx + 37):
        a.rect(px, 128, px + 1, FLOOR, 'beam', 0.62)
    a.rect(bx, FLOOR - 1, bx + 38, FLOOR, 'beam', 0.5)
    a.rect(bx, 128, bx + 38, 129, 'beam', 0.6)

    # jars on a shelf, a lantern (the fish lines over the stove are the game's, draw_dry_lines; Silver, Dec 24)
    a.rect(404, 96, 427, 98, 'beam', 0.55)
    a.rect(404, 98, 427, 99, 'beam', 0.2)
    for i, (jx, mat) in enumerate(((406, 'amber'), (413, 'green'), (420, 'red'))):
        a.rows(jx, 87, ['.II.', 'GggG', 'GhgG', 'GggG', 'GhgG', 'GggG', 'GggG', 'GGGG', '.GG.'],
               {'I': ('iron', 0.55), 'G': (mat, 0.4), 'g': (mat, 0.62), 'h': (mat, 0.9)})
    lantern(a, 424, 74, chain=4)

    # a paper calendar between the jar shelf and the ladder, over the log rack (Silver liked the old cabin's):
    # red top with rings, blank paper; game.c writes the day on it at run time
    a.rect(429, 85, 444, 101, 'wool', 0.82)
    a.rect(429, 85, 444, 89, 'red', 0.55)
    a.rect(429, 85, 444, 86, 'red', 0.75)
    for x in (432, 436, 440):
        a.put(x, 84, 'iron', 0.6)
        a.put(x, 85, 'iron', 0.35)
    for x in range(429, 444):
        a.put(x, 100, 'wool', 0.55)
    a.put(443, 99, 'wool', 0.6)                           # dog-eared corner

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

    draw_clothes(a)


# ------------------------------------------------------------------ rooms
def room_frame(a, x0, w=ROOM_W):
    plank_wall(a, x0 + 4, x0 + w)                         # every room has wooden walls (Silver, Dec 23)
    ceiling(a, x0, x0 + w)
    floor(a, x0, x0 + w)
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
    # the winter's biggest catch, mounted on a plaque: a rubber boot
    a.rows(x0 + 52, 77, ['.WWWWWWWWWWWW.', 'WwwwwwwwwwwwwW', 'WwwccccwwwwwwW', 'WwwGggGwwwwwwW', 'WwwGggGwwwwwwW',
                         'WwwGggGwwwwwwW', 'WwwGgggGGGwwwW', 'WwwGgggggggGwW', 'WwwKKKKKKKKKwW', 'WwwwwwwwwwwwwW',
                         '.WWWWWWWWWWWW.', '.....YYYY.....'],
           {'W': ('beam', 0.66), 'w': ('beam', 0.45), 'G': ('green', 0.45), 'g': ('green', 0.78), 'c': ('wool', 0.85),
            'K': ('beam', 0.08), 'Y': ('straw', 0.9)})
    # workbench: top at 136 (Silver, Dec 24: lower, it was 130, up to the angler's face), legs, lower shelf, vise
    a.rect(x0 + 8, 136, x0 + 68, 140, 'beam', 0.55)
    a.rect(x0 + 8, 136, x0 + 68, 137, 'straw', 0.6)
    a.rect(x0 + 8, 139, x0 + 68, 140, 'beam', 0.25)
    for lx in (x0 + 11, x0 + 62):
        a.rect(lx, 140, lx + 3, FLOOR, 'beam', 0.45)
        a.rect(lx, 140, lx + 1, FLOOR, 'beam', 0.6)
    a.rect(x0 + 11, 147, x0 + 65, 149, 'beam', 0.45)
    a.rect(x0 + 11, 147, x0 + 65, 148, 'beam', 0.6)
    a.rows(x0 + 12, 132, ['.KKKK.', 'KiSSiK', 'KiiiiK', 'KKKKKK'], I)   # vise jaws on the bench
    a.rows(x0 + 20, 134, ['YYYYYYYYYYYYYY', 'WwWwWwWwWwWwWw'], I)          # plank in work
    a.rows(x0 + 40, 134, ['.Y.Y..Y', 'Y..Y.Y.'], I)                       # shavings
    a.rows(x0 + 48, 133, ['.RRR.', 'RYRYR', '.RRR.'], I)                  # half-painted lure
    for i, lx in enumerate((x0 + 18, x0 + 26, x0 + 34, x0 + 42)):
        round_log(a, lx, 141)
    rag_rug(a, x0 + 16, x0 + 60, ('blue', 'wool', 'red', 'wool'))
    # a string for the lures you carve (game.c draw_lures hangs them), a mug of tea with steam on the bench
    for l, y, n in ((11, 92, 41),):
        for x in range(x0 + l, x0 + l + n):
            a.put(x, y + ((x - x0 - l) % 10 not in (0, 1, 9)), 'straw', 0.45)
        for x in range(x0 + l, x0 + l + n, 10):
            a.put(x, y, 'iron', 0.7)
    a.rows(x0 + 56, 127, ['.w..', '..w.', '.w..'], {'w': ('wool', 0.75)})
    a.rows(x0 + 55, 132, ['RRRR.', 'RrrRR', 'RrrR.', '.RR..'], {'R': ('red', 0.45), 'r': ('red', 0.72)})
    lantern(a, x0 + 38, 74, chain=3)
    # a desk lamp on the bench's right end (Silver, Dec 21): weighted base, a jointed arm, a green
    # shade bent over the work. The game leaves rows 102..125 out, so the arm's upper half and
    # the shade sit at rows 96..101, right above row 126 on screen
    L = {'G': ('green', 0.3), 'g': ('green', 0.55), 'h': ('green', 0.8), 'I': ('iron', 0.3), 'i': ('iron', 0.6),
         'Y': ('straw', 0.95, 1), 'y': ('amber', 0.85, 1)}
    a.layer = FRONT
    a.rows(x0 + 53, 96, ['....GGG...',
                         '...GhggG..',
                         '..GhgggGi.',
                         '.GgggggG.i',
                         'GGGGGGGG..',
                         '.yYYYy....'], L)
    a.rows(x0 + 63, 100, ['i', 'i'], L)
    a.rows(x0 + 60, 126, ['...i...'] * 8 + ['.IiiiI.', 'IIIIIII'], L)
    a.layer = PROP
    a.light(x0 + 57, 101, 44, 0.9, 'lamp')


def draw_shed(a, x0):
    room_frame(a, x0)
    log_wall(a, x0 + 4, x0 + ROOM_W, 8)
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
    # red mittens drying on a string, felt boots hung by their laces, a birch sauna whisk
    for x in range(x0 + 8, x0 + 36):
        a.put(x, 89 + ((x - x0) % 14 == 7), 'straw', 0.45)
    M = {'R': ('red', 0.45), 'r': ('red', 0.72), 'W': ('wool', 0.85)}
    for mx in (x0 + 11, x0 + 17, x0 + 26):
        a.rows(mx, 90, ['WWWW.', 'rrrrR', 'rRrrR', 'rrrrR', 'RrrR.', '.RR..'], M)
    a.rows(x0 + 40, 88, ['.s...s.', '.s...s.', 'GGG.GGG', 'GgG.GgG', 'GgG.GgG', 'GgG.GgG', 'GgGGGgGG', 'GGGGGGGG'],
           {'s': ('straw', 0.5), 'G': ('stone', 0.35), 'g': ('stone', 0.5)})
    herbs(a, x0 + 56, CEIL + 8, 'green', 9)
    a.rows(x0 + 4, 147, ['..SS.', '.SSsS', 'ESSSS', 'SSSSS', 'pSSS.', '....s'],
           {'S': ('stone', 0.78), 's': ('stone', 0.6), 'E': ('beam', 0.05), 'p': ('red', 0.85)})   # a mouse
    for k in range(14):                                     # chips on the floor's edge
        a.put(x0 + 8 + a.rng.randrange(58), FLOOR + a.rng.randrange(2), 'straw', 0.7)
    lantern(a, x0 + 36, 74, chain=2)


def draw_cellar(a, x0):
    room_frame(a, x0)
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
    # preserves on a shelf: lingonberries, pickles, mushrooms, honey; a garlic braid
    a.rect(x0 + 24, 98, x0 + 60, 100, 'beam', 0.55)
    a.rect(x0 + 24, 98, x0 + 60, 99, 'beam', 0.72)
    for jx, mat in ((x0 + 25, 'red'), (x0 + 32, 'green'), (x0 + 39, 'straw'), (x0 + 46, 'amber'), (x0 + 53, 'red')):
        a.rows(jx, 89, ['.WW.', 'IIII', 'GggG', 'GhgG', 'GggG', 'GhgG', 'GggG', 'GGGG', '.GG.'],
               {'W': ('wool', 0.7), 'I': ('iron', 0.55), 'G': (mat, 0.4), 'g': (mat, 0.62), 'h': ('ice', 0.95)})
    a.rows(x0 + 9, 93, ['hhhhhhhhhhh', 'hIIIIIIIIIh', 'hIIFFFFIIIh', 'hIFEfffFIFh', 'hIFfffffFFh', 'hIIFFFFIIFh',
                         'hIIIIIIIIIh', 'hhhhhhhhhhh'],
           {'h': ('ice', 0.92), 'I': ('ice', 0.6), 'F': ('fish', 0.45), 'f': ('fish', 0.7), 'E': ('beam', 0.05)})
    for k in range(7):
        a.put(x0 + 64, CEIL + 8 + k, 'straw', 0.5)
    for k in range(5):
        a.rows(x0 + 62 + (k % 2), CEIL + 15 + k * 4, ['.w.', 'wWw', 'wWw', '.w.'], {'w': ('wool', 0.85), 'W': ('wool', 0.6)})
    for y in range(CEIL + 8, CEIL + 14):
        a.put(x0 + 38, y, 'iron', 0.45)
    a.rows(x0 + 35, CEIL + 14, ['..I..', '.IiI.', 'IihiI', 'IihiI', '.III.'],
           {'I': ('iron', 0.4), 'i': ('ice', 0.8, 1), 'h': ('ice', 1.0, 1)})
    a.light(x0 + 38, CEIL + 17, 56, 0.7, 'cold')


def draw_smoke(a, x0):
    """The smoke sauna (suitsusaun), the smokehouse and the sauna in one room (Silver, Dec 27), on the lower floor since Dec 28: sooty round logs, two lines
    for the fish, a stone stove with no chimney, a pail, birch whisks and two benches. The game
    hangs the fish (draw_smoke_lines), lights the stove (draw_sauna_fire) and draws the moving smoke over it all
    (smoke_room); the picture only bakes in a soft haze under the ceiling (Art.haze). He sits at x0 + 62, seat row 198."""
    x1 = x0 + SAUNA_W
    rng = a.rng
    a.layer = WALL
    y = CEIL + 8
    while y < FLOOR:                                                     # round logs with moss between, black with soot at the top
        soot = 0.24 * (1 - (y - CEIL - 8) / (FLOOR - CEIL - 8))
        for k, v in enumerate((0.44, 0.62, 0.56, 0.48, 0.36, 0.22)):
            for x in range(x0 + 4, x1):
                if y + k < FLOOR:
                    a.put(x, y + k, 'plank', v - soot + (rng.random() - 0.5) * 0.06)
        for x in range(x0 + 4, x1):
            if y + 6 < FLOOR:
                a.put(x, y + 6, 'green' if rng.random() < 0.3 else 'dirt', 0.2)
        for _ in range(5):
            gx, gl = rng.randrange(x0 + 4, x1 - 8), rng.randint(3, 8)
            for x in range(gx, gx + gl):
                a.shade(x, y + rng.randint(2, 4), -0.09)
        y += 7
    a.layer = PROP
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x0, CEIL, FLOOR + 6)
    a.layer = PROP
    clothes_line(a, x0 + 6, x0 + 64, 167, 3)
    clothes_line(a, x0 + 6, x0 + 47, 176, 2)
    # the stove: fieldstones round a fire mouth, loose stones heaped on top
    sx0, sx1 = x0 + 6, x0 + 29
    a.rect(sx0, 193, sx1, FLOOR - 1, 'stone', 0.14)
    yy, row = 193, 0
    while yy < FLOOR - 1:
        x = sx0 - (row % 2) * 3
        while x < sx1:
            w = rng.randint(5, 7)
            tone = 0.5 + rng.uniform(-0.08, 0.1)
            for j in range(yy, min(yy + 3, FLOOR - 1)):
                for i in range(max(x, sx0), min(x + w - 1, sx1)):
                    a.put(i, j, 'stone', tone + (0.16 if j == yy else 0))
            x += w
        yy += 4
        row += 1
    mx = x0 + 17
    for j, hw in ((199, 3), (200, 5), (201, 6), (202, 6), (203, 6), (204, 6), (205, 6), (206, 6), (207, 6)):
        a.rect(mx - hw - 1, j, mx + hw + 1, j + 1, 'stone', 0.1)
        for i in range(mx - hw, mx + hw):
            a.put(i, j, 'flame', 0.05 + 0.03 * (j > 203), True)
    a.rows(mx - 5, 206, ['KbbKbbbKbK', '.KbbKbbK..'], {'K': ('beam', 0.1), 'b': ('beam', 0.3)})        # logs; the game draws the fire on them
    for cx_, cy_, rw in ((x0 + 10, 191, 4), (x0 + 17, 191, 4), (x0 + 24, 191, 4), (x0 + 13, 189, 4), (x0 + 21, 189, 4)):
        for j in range(-2, 3):
            hw = rw - (2 if abs(j) == 2 else 0)
            for i in range(-hw, hw):
                a.put(cx_ + i, cy_ + j, 'stone', 0.46 - j * 0.1 - (0.28 if i in (-hw, hw - 1) else 0))
    # two benches, the angler sits on the upper with his feet on the lower
    bx0, bx1 = x0 + 45, x1 - 2
    a.rect(bx0 + 2, 200, bx1, FLOOR - 1, 'beam', 0.14)
    for lx in (bx0 + 2, bx1 - 4):
        a.rect(lx, 200, lx + 3, FLOOR - 1, 'beam', 0.5)
    for bx, by in ((bx0, 198), (bx0 - 4, 205)):
        a.rect(bx, by, bx1, by + 1, 'straw', 0.72)
        a.rect(bx, by + 1, bx1, by + 3, 'straw', 0.42)
    a.rect(bx0 - 3, 208, bx0 - 1, FLOOR - 1, 'beam', 0.55)
    a.rows(bx1 - 10, 195, ['.wwwwwwww.', 'wvvwvvwvvw', 'rrrrrrrrrr'], {'w': ('wool', 0.9), 'v': ('wool', 0.7), 'r': ('red', 0.6)})   # a folded towel
    # pail and ladle between stove and bench
    a.rows(x0 + 31, 200, ['.......l', '......l.', '.c...cl.', 'cPPPPPPc', 'PpPpPpPp', 'IIIIIIII', 'PpPpPpPp', 'PpPpPpPp', '.PpPpPp.'],
           {'l': ('straw', 0.85), 'c': ('iron', 0.7), 'P': ('straw', 0.55), 'p': ('straw', 0.38), 'I': ('iron', 0.55)})
    for hx_ in (x0 + 52, x0 + 62):                                       # birch whisks (viht) on pegs
        a.rows(hx_ - 4, 180, ['....s....', '...sss...', '...rrr...', '..gGgGg..', '.gGgggGg.', 'gGgGgGgGg', 'GgGgggGgG', 'gGgGgGgGg', '.gGg.gGg.', '..g...g..'],
               {'s': ('straw', 0.6), 'r': ('red', 0.6), 'g': ('green', 0.45), 'G': ('green', 0.75)})
    lantern(a, x1 - 12, 0, chain=1)
    a.light(mx, 203, 58, 0.75, 'ember')
    a.haze = 0.3                                            # baked haze under the ceiling (Art.render)


STILL_W = 56                        # the last room: only picture x 0..55 is left west of the smoke sauna


def draw_still(a, x0):
    """Puskar room (Silver): a small brick stove with its own chimney up to the surface, a
    copper pot still on it, the pipe into a cooling barrel, drips into a bottle; bottles on a
    shelf, a sack of potatoes. Rows 102..125 are not shown, so the still sits low."""
    room_frame(a, x0, w=STILL_W)
    rng = a.rng
    for y in range(36, 138):                               # chimney from the stove's back to the surface
        for i, v in enumerate((0.25, 0.6, 0.45, 0.2)):
            a.put(x0 + 13 + i, y, 'iron', v)
    for y in (60, 100, 128):
        a.rect(x0 + 12, y, x0 + 18, y + 1, 'iron', 0.5)
    a.rows(x0 + 10, 34, ['KKKKKKKKKK', '.iiiiiiii.'], {'K': ('iron', 0.3), 'i': ('iron', 0.6)})
    # brick stove
    for y in range(136, FLOOR):
        for x in range(x0 + 6, x0 + 25):
            row = (y - 136) // 3
            joint = (y - 136) % 3 == 2 or (x - x0 + (row % 2) * 3) % 6 == 0
            a.put(x, y, 'brick', 0.18 if joint else 0.45 + rng.uniform(-0.06, 0.06) + (0.12 if y == 136 else 0))
    a.rect(x0 + 5, 135, x0 + 26, 137, 'iron', 0.45)
    a.rect(x0 + 5, 135, x0 + 26, 136, 'iron', 0.7)
    a.rect(x0 + 10, 141, x0 + 21, 150, 'iron', 0.3)          # fire door, embers inside
    for x in range(x0 + 11, x0 + 20):
        for y in range(143, 149):
            a.put(x, y, 'flame', 0.12 + 0.3 * ((x * 5 + y * 3) % 7 == 0), True)
    a.rect(x0 + 10, 141, x0 + 21, 142, 'iron', 0.6)
    a.put(x0 + 20, 145, 'iron', 0.85)
    a.light(x0 + 15, 146, 44, 0.45, 'ember')
    # copper pot still on the stove: a dome with a cap, rivets, the pipe out to the right
    for y in range(126, 135):
        half = [4, 6, 7, 8, 8, 8, 8, 8, 7][y - 126]
        for x in range(x0 + 15 - half, x0 + 16 + half):
            t = (x - (x0 + 15 - half)) / (2 * half + 1)
            v = 0.35 + 0.45 * (1 - abs(t - 0.32) * 2.2) + (0.1 if y == 127 else 0)
            a.put(x, y, 'copper', min(0.95, max(0.12, v)))
    for x in range(x0 + 8, x0 + 24, 3):
        a.put(x, 131, 'copper', 0.95)
    a.rect(x0 + 7, 134, x0 + 24, 135, 'copper', 0.2)
    for x in range(x0 + 22, x0 + 32):                        # the pipe, sloping down into the barrel
        y = 127 + (x - x0 - 22) // 4
        a.put(x, y, 'copper', 0.85)
        a.put(x, y + 1, 'copper', 0.45)
    # cooling barrel: staves, iron hoops, cold water on top, the drip spout
    for y in range(130, FLOOR):
        for x in range(x0 + 29, x0 + 43):
            bulge = 1 if 136 <= y <= 146 else 0
            if x == x0 + 29 - bulge or x == x0 + 42 + bulge:
                continue
            v = 0.3 + 0.35 * (1 - abs((x - x0 - 35.5) / 7)) + (0.1 if (x - x0) % 4 == 1 else 0)
            a.put(x, y, 'plank', v - (0.12 if (x - x0) % 4 == 0 else 0))
        if 136 <= y <= 146:
            a.put(x0 + 28, y, 'plank', 0.25)
            a.put(x0 + 43, y, 'plank', 0.4)
    for hy in (132, 141, 149):
        a.rect(x0 + 28, hy, x0 + 44, hy + 1, 'iron', 0.55)
    a.rect(x0 + 30, 130, x0 + 42, 131, 'ice', 0.7)
    a.put(x0 + 33, 130, 'ice', 1.0)
    a.rows(x0 + 43, 143, ['cc.', 'Cc.', '..c'], {'c': ('copper', 0.85), 'C': ('copper', 0.5)})
    # the bottle under the spout
    a.rows(x0 + 44, 146, ['.G.', '.G.', 'GgG', 'GhG', 'GwG', 'GwG'],
           {'G': ('glass', 0.45), 'g': ('glass', 0.7), 'h': ('glass', 0.95), 'w': ('glass', 0.8)})
    # sack of potatoes
    a.rows(x0 + 48, 139, ['..pqp..', '.qpPpq.', 'SsSsSsS', 'SsssssS', 'sSsssSs', 'SsssssS', 'SsssSsS',
                          'SssssSS', 'SsSsssS', 'SssssSS', 'sSSsSSs', 'SSSSSSS', '.SSSSS.'],
           {'S': ('straw', 0.42), 's': ('straw', 0.55), 'p': ('smoked', 0.55), 'P': ('smoked', 0.75),
            'q': ('smoked', 0.35)})
    # shelf of bottles, a lantern, a ladle and a funnel on nails
    a.rect(x0 + 22, 96, x0 + 55, 98, 'beam', 0.55)
    a.rect(x0 + 22, 96, x0 + 55, 97, 'beam', 0.72)
    a.rows(x0 + 42, 85, ['.....kk......', '....CCCC.....', '..CCccccCC...', '.CccccccccCC.', 'CwwwwwwwwwwwC',
                         'CKwKwKwKwKwKC', 'CwKwwwKwwwKwC', 'CKwKwKwKwKwKC', 'CwwwwwwwwwwwC', 'CcccccccccccC', '.CCCCCCCCCCC.'],
           {'k': ('beam', 0.4), 'C': ('smoked', 0.4), 'c': ('smoked', 0.62), 'w': ('wool', 0.85), 'K': ('beam', 0.05)})  # XXX
    for bx in (x0 + 24, x0 + 30, x0 + 36):
        a.rows(bx, 87, ['.k.', '.G.', '.G.', 'GgG', 'GhG', 'GwG', 'GwG', 'GwG', 'GGG'],
               {'k': ('beam', 0.4), 'G': ('glass', 0.45), 'g': ('glass', 0.7), 'h': ('glass', 0.95),
                'w': ('glass', 0.78 if bx % 2 else 0.6)})
    lantern(a, x0 + 40, 74, chain=1)
    a.rows(x0 + 5, 78, ['.i.', 'cCc', '.c.', '.c.', '.c.', '.c.', '.c.', 'cCc', 'CcC', '.C.'],
           {'i': ('iron', 0.6), 'c': ('copper', 0.75), 'C': ('copper', 0.45)})
    a.rows(x0 + 4, 90, ['..i..', 'ccccc', 'CcccC', '.CcC.', '..c..', '..C..'],
           {'i': ('iron', 0.6), 'c': ('copper', 0.7), 'C': ('copper', 0.4)})
    herbs(a, x0 + 25, CEIL + 8, 'straw', 6)                 # caraway for flavour
    for k, tx in enumerate(range(x0 + 46, x0 + 54, 2)):     # chalk tally of the bottles made
        for y in range(79, 85):
            a.put(tx, y, 'wool', 0.85 if y % 3 else 0.6)
    for x in range(x0 + 45, x0 + 54):
        a.put(x, 84 - (x - x0 - 45) // 2, 'wool', 0.8)
    rag_rug(a, x0 + 24, x0 + 29, ('blue', 'red'))


RADIO_X0, RADIO_W = CORE_X1, 56      # the radio room (Silver, Dec 18): right of the bed, dug from the core's right wall


def draw_radio(a, x0):
    """Radio room (Silver): an old valve radio on a little table, its aerial wire up the wall
    and through the soil to a mast on the surface (Silver: "put an aerial on it"), a barometer,
    a lake map with the good spots pinned, a stool, newspapers and a mug of tea."""
    w = RADIO_W
    plank_wall(a, x0, x0 + w - 4)
    ceiling(a, x0, x0 + w)
    floor(a, x0, x0 + w)
    post(a, x0 + w - 4)
    # the mast itself stands on the surface and reaches up into the sky: game.c draws it
    # (draw_mast; Silver: taller, out into the sky, bright), so only its wire is in the picture
    mx = x0 + 44
    # the aerial wire: from the mast foot down through the soil and the ceiling, along the wall to the radio
    a.layer = PROP
    for y in range(57, CEIL + 9):
        a.put(mx, y, 'copper', 0.55 if y % 2 else 0.35)
    for y in range(CEIL + 9, 129):
        a.put(mx, y, 'copper', 0.6)
        if y % 12 == 0:
            a.put(mx - 1, y, 'iron', 0.7)                     # little staples
    for x in range(x0 + 41, mx):
        a.put(x, 128, 'copper', 0.6)
    # table: top 138, legs to the floor
    a.rect(x0 + 10, 138, x0 + 44, 141, 'beam', 0.55)
    a.rect(x0 + 10, 138, x0 + 44, 139, 'straw', 0.55)
    for lx in (x0 + 12, x0 + 40):
        a.rect(lx, 141, lx + 2, FLOOR, 'beam', 0.42)
    a.rect(x0 + 12, 146, x0 + 42, 147, 'beam', 0.35)
    # the radio: walnut case, cloth over the speaker, a glowing dial window, two knobs
    rx = x0 + 18
    a.rows(rx, 125, ['..CCCCCCCCCCCCCCCCCCC..',
                     '.CcccccccccccccccccccC.',
                     'CcSsSsSsSsCCDDDDDDDDDcC',
                     'CcsSsSsSsSCCDdddNdddDcC',
                     'CcSsSsSsSsCCDdddNdddDcC',
                     'CcsSsSsSsSCCDDDDDDDDDcC',
                     'CcSsSsSsSsCcccccccccccC',
                     'CcsSsSsSsSCcKkcccccKkcC',
                     'CcSsSsSsSsCcKKcccccKKcC',
                     'CcccccccccccccccccccccC',
                     'CCCCCCCCCCCCCCCCCCCCCCC',
                     '.bb.................bb.'],
           {'C': ('plank', 0.3), 'c': ('plank', 0.55), 'S': ('straw', 0.42), 's': ('straw', 0.6),
            'D': ('amber', 0.45, 1), 'd': ('amber', 0.85, 1), 'N': ('red', 0.6, 1),
            'K': ('iron', 0.35), 'k': ('iron', 0.8), 'b': ('beam', 0.2)})
    a.light(rx + 16, 129, 30, 0.45, 'candle')
    # a mug of tea with steam, a pencil and a notebook of forecasts
    a.rows(x0 + 11, 133, ['RRR.', 'RrRR', 'RrR.', 'RRR.', '.R..'][:4] + ['RRR.'],
           {'R': ('blue', 0.45), 'r': ('blue', 0.75)})
    a.rows(x0 + 11, 129, ['.w.', 'w..', '.w.'], {'w': ('wool', 0.7)})
    a.rows(x0 + 34 + 8, 136, ['WWWw', 'wwww'], {'W': ('wool', 0.85), 'w': ('wool', 0.6)})
    # (the stool became a chair that game.c draws: art/scripts/chair.py)
    # a pile of old newspapers under the table
    for k, y in enumerate(range(146, FLOOR, 2)):
        a.rect(x0 + 18 + k, y, x0 + 34 - k % 2, y + 1, 'wool', 0.72 - 0.06 * (k % 2))
        a.put(x0 + 20 + 3 * k, y, 'beam', 0.2)
    # barometer: brass rim, white face, a needle pointing at "fish"
    a.rows(x0 + 5, 87, ['...KKKKK...', '..KcwwwcK..', '.KcwwwwwcK.', 'KcwwwwwwwcK', 'KcwwwRwwwcK',
                        'KcwwRwwwwcK', 'KcwRwwwwwcK', '.KcwwwwwcK.', '..KcwwwcK..', '...KKKKK...'],
           {'K': ('copper', 0.3), 'c': ('copper', 0.75), 'w': ('wool', 0.85), 'R': ('red', 0.55)})
    # lake map with pins where the good fish are
    a.rect(x0 + 18, 76, x0 + 41, 96, 'wool', 0.62)
    a.rect(x0 + 18, 76, x0 + 41, 77, 'wool', 0.8)
    for y in range(80, 93):
        for x in range(x0 + 21, x0 + 38):
            dx, dy = (x - x0 - 29.5) / 8.5, (y - 86) / 6.5
            if dx * dx + dy * dy < 1 - 0.12 * ((x * 3 + y) % 3 == 0):
                a.put(x, y, 'ice', 0.55 + 0.15 * ((x + y) % 2))
    for px_, py_, c in ((x0 + 25, 84, 'red'), (x0 + 32, 89, 'red'), (x0 + 35, 83, 'straw')):
        a.put(px_, py_, c, 0.85)
        a.put(px_, py_ + 1, 'iron', 0.3)
    # rag rug, a lantern
    rag_rug(a, x0 + 8, x0 + 44, ('green', 'wool', 'blue', 'wool'))
    lantern(a, x0 + 10, 92, chain=1)


def radio_only():
    """Draw room_radio.png alone, its colours snapped to those the bunker already uses where
    one is close (so the palette barely grows)."""
    keep_src = [np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGBA'))[46:ROOM_Y1, CORE_X0 - 2:CORE_X1 + 2]]
    for name in ROOMS:
        keep_src.append(np.array(Image.open(os.path.join(PNG, 'room_%s.png' % name)).convert('RGBA')))
    old = np.unique(np.concatenate([k[k[..., 3] > 0][:, :3] for k in keep_src]), axis=0).astype(float) / 255
    a = Art(RADIO_X0, ROOM_Y0, RADIO_W, ROOM_Y1 - ROOM_Y0, seed=21)
    draw_radio(a, RADIO_X0)
    im = a.render()
    q = quantize([im], 48)[0]
    cols = np.unique(q[q[..., 3] > 0][:, :3], axis=0).astype(float) / 255
    keep = []
    for c in cols:
        d = ((old - c) ** 2).sum(1)
        keep.append(old[d.argmin()] if d.min() < 0.004 else c)
    keep = np.unique(np.array(keep), axis=0)
    Image.fromarray(snap_map(im, keep)).save(os.path.join(PNG, 'room_radio.png'))
    nnew = len({tuple(k) for k in (keep * 255).round().astype(int)} - {tuple(k) for k in (old * 255).round().astype(int)})
    print('room_radio.png: %d colours, %d new' % (len(keep), nnew))


# ------------------------------------------------------------------ the lower floor
LOW_X0, LOW_W = 400, 72              # the sleeping room (Silver, Dec 20; until Dec 27 the ladder room): under the core, round the ladder; its right post is just right of the ladder
LOW_Y0, LOW_Y1 = 140, 218            # picture rows of room_bed.png: from the hatch in the core floor down
LOW_CEIL, LOW_FLOOR = 158, 210       # its ceiling beam top row and floor row (feet)


def draw_bed_room(a, x0):
    """The first room of the lower floor (Silver): the ladder comes down through a hatch in the
    core's floor, the bed left of it. The aquarium opens right beside it."""
    global CEIL, FLOOR
    keep = CEIL, FLOOR
    CEIL, FLOOR = LOW_CEIL, LOW_FLOOR
    try:
        x1 = x0 + LOW_W
        log_wall(a, x0 + 4, x1 - 4, 11)
        ceiling(a, x0, x1)
        floor(a, x0, x1)
        post(a, x0, CEIL, FLOOR + 6)
        post(a, x1 - 4, CEIL, FLOOR + 6)
        # the hatch in the core floor and the hole through the beam under it
        a.layer = FRONT
        for y in range(146, CEIL + 12):
            for x in range(448, 466):
                edge = x in (448, 465)
                a.put(x, y, 'beam', 0.32 if edge else 0.05 + 0.03 * ((y - 146) / 20))
        for x in range(448, 466):                        # the hatch's lit rim
            a.put(x, 146, 'beam', 0.6)
        # the ladder, the same as the one up to the surface: rails and a rung every 6 rows
        for y in range(LOW_Y0, FLOOR):
            for x, v in ((449, 0.65), (450, 0.45), (462, 0.6), (463, 0.4)):
                a.put(x, y, 'beam', v)
            if y % 6 == 0:
                for x in range(451, 462):
                    a.put(x, y, 'beam', 0.6)
                    a.put(x, y + 1, 'beam', 0.3)
        a.layer = PROP
        draw_bed(a)
    finally:
        CEIL, FLOOR = keep


def room_colours():
    """The colours of the core and the sleeping room as they are: what is drawn over them uses no others, so the palette doesn't grow."""
    core = np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGBA'))[46:ROOM_Y1, CORE_X0 - 2:CORE_X1 + 2]
    low = np.array(Image.open(os.path.join(PNG, 'room_bed.png')).convert('RGBA'))
    return np.unique(np.concatenate([k[k[..., 3] > 0][:, :3] for k in (core, low)]), axis=0).astype(float) / 255


def bed_only():
    """Draw room_bed.png alone. Before wall_only, whose old picture has the bed's colours."""
    a = Art(LOW_X0, LOW_Y0, LOW_W, LOW_Y1 - LOW_Y0, seed=41)
    draw_bed_room(a, LOW_X0)
    out = snap_map(a.render(), room_colours())
    # the bunker floor's front edge goes on over the hole, (Silver, Dec 25);
    # floor_put in game.c lays it over the climber
    core = np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGBA'))
    out[152 - LOW_Y0:158 - LOW_Y0, 445 - LOW_X0:466 - LOW_X0] = core[152:158, 445:466]
    Image.fromarray(out).save(os.path.join(PNG, 'room_bed.png'))


# ------------------------------------------------------------------ the aquarium and the bone altar (Silver, Dec 21)
AQUA_X0, AQUA_W = 472, 96            # right of the ladder room, sharing its right post; its own right wall under the radio room's (Silver)
ALTAR_X0, ALTAR_W = 320, 80          # left of it, sharing its left post
TANK = (486, 169, 554, 199)          # the water: x0, y0, x1, y1 (game.c TANK_*: the fish swim in it)
ALTAR_CX, SLAB_Y = 352, 190          # the altar's middle, its slab's top row (game.c draws the fire in the bowl on it)
SAUNA_X0, SAUNA_W = 240, 80          # left of the altar, sharing its left post (Silver, Dec 28)
WORMS_X0, WORMS_W = 160, 80          # left of the sauna
BED = (168, 191, 218, 207)           # the soil behind the worm bed's glass: x0, y0, x1, y1 (game.c WBED_*: the worms lie in it)
PAL16 = dict(K='#0b1020', B2='#1d2a4f', B1='#3b4f80', L='#8a88b4', I='#7d9ac4', S='#c3d4ea', W='#f4f8fd', O='#eba06a',
             Q3='#0a232e', Q2='#174554', Q1='#2b6e7e', G2='#2f421c', G1='#6f8a3a', M='#4a2f22', R='#d9573a', Y='#f2c46a')


def draw_aquarium(a, x0):
    """A plank room round one long glass tank on a timber stand (the water itself: tank_water)."""
    x1 = x0 + AQUA_W
    tx0, ty0, tx1, ty1 = TANK
    plank_wall(a, x0, x1 - 4)
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x1 - 4, CEIL, FLOOR + 6)
    a.layer = PROP
    a.rect(tx0 - 3, ty1 + 1, tx1 + 3, ty1 + 4, 'beam', 0.6)              # the stand: a thick top, legs, a crossbar
    a.rect(tx0 - 3, ty1 + 1, tx1 + 3, ty1 + 2, 'beam', 0.85)
    for lx in (tx0 - 1, (tx0 + tx1) // 2 - 2, tx1 - 3):
        a.rect(lx, ty1 + 4, lx + 4, FLOOR - 1, 'beam', 0.5)
        a.rect(lx, ty1 + 4, lx + 1, FLOOR - 1, 'beam', 0.75)
    a.rect(tx0 - 1, ty0 - 1, tx1 + 1, ty1 + 1, 'iron', 0.5)              # iron frame, brass corners
    for cx_, cy_ in ((tx0 - 1, ty0 - 1), (tx1 - 1, ty0 - 1), (tx0 - 1, ty1 - 1), (tx1 - 1, ty1 - 1)):
        a.rect(cx_, cy_, cx_ + 2, cy_ + 2, 'copper', 0.85)
    a.rows(tx0 + 8, FLOOR - 7, ['.cccccc.', 'IiiiiiiI', 'IiIiiiiI', '.IiiiiI.', '.IIIIII.'],       # a pail under it
           {'c': ('iron', 0.8), 'I': ('iron', 0.4), 'i': ('iron', 0.62)})
    a.rows(tx0 + 44, FLOOR - 7, ['RRRRRR', 'RwwwwR', 'RwRRwR', 'RwwwwR', 'RRRRRR'],               # a tin of fish food
           {'R': ('red', 0.6), 'w': ('wool', 0.8)})
    a.light((tx0 + tx1) // 2, (ty0 + ty1) // 2, 62, 0.75, 'cold')
    lantern(a, x0 + 7, 0, chain=1)


def tank_water(im):
    """The water, sand, weed and the sunken boot, in the lake's own colours, over the rendered room."""
    rgb = {k: tuple(int(v[i:i + 2], 16) for i in (1, 3, 5)) for k, v in PAL16.items()}
    tx0, ty0, tx1, ty1 = TANK
    rng = random.Random(5)

    def put(x, y, c):
        im[y - LOW_CEIL, x - AQUA_X0, :3] = rgb[c]

    h = ty1 - ty0
    for y in range(ty0, ty1):
        for x in range(tx0, tx1):
            k = (y - ty0) / h * 1.7 + (BAYER[y & 3, x & 3] - 0.5) * 0.3    # few dithered rows: long runs pack small
            put(x, y, 'K' if y == ty0 else 'S' if y == ty0 + 1 else 'Q1' if k < 1.0 else 'Q2')
    for x in range(tx0, tx1):                                            # a sandy bottom, a little uneven
        top = ty1 - 3 - (1 if (x * 7 // 11) % 5 < 2 else 0)
        for y in range(top, ty1):
            put(x, y, 'Y' if y == top else 'O' if rng.random() < 0.7 else 'M')
    for px_, hgt in ((4, 15), (7, 9), (27, 12), (30, 18), (57, 10), (60, 16), (63, 7)):        # weed
        for k in range(hgt):
            y = ty1 - 4 - k
            x = tx0 + px_ + (1 if (k // 3) % 2 else 0)
            put(x, y, 'G1' if k % 3 else 'G2')
            if k % 4 == 2:
                put(x + (1 if k % 8 == 2 else -1), y, 'G1')
    for j, row in enumerate(['MMMM....', 'MOOM....', 'KMOM....', '.MOMM...', '.MOOOMM.', '.MMMMMMM', '.KKKKKKK']):   # somebody's boot
        for i, ch in enumerate(row):
            if ch != '.':
                put(tx0 + 41 + i, ty1 - 10 + j, ch)
    for x, y in ((14, 3), (15, 4), (16, 3), (35, 3), (36, 3), (51, 3)):                           # pebbles
        put(tx0 + x, ty1 - y, 'L')
    for k in range(9):                                                   # the glass catches the lamp
        put(tx0 + 3 + k // 2, ty0 + 12 - k, 'I')
        if k < 6:
            put(tx0 + 6 + k // 2, ty0 + 10 - k, 'I')
    return im


def draw_altar(a, x0):
    """A dug-out shrine: plank walls dark with candle smoke, a stone altar with a bowl, a pike's skeleton over it."""
    x1 = x0 + ALTAR_W
    cx, sy = ALTAR_CX, SLAB_Y
    plank_wall(a, x0 + 4, x1)
    for y in range(CEIL + 8, FLOOR):                                     # old candle smoke
        for x in range(x0 + 4, x1):
            a.shade(x, y, -0.12)
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x0, CEIL, FLOOR + 6)
    a.layer = PROP
    key = {'w': ('wool', 0.95), 'v': ('wool', 0.72), 'd': ('wool', 0.45), 'K': ('beam', 0.05)}
    a.rows(cx - 17, 171, ['......v..v..v..v..v..v...........',
                          '..vv..v..v..v..v..v..v...vwwww...',
                          'vv.v...v..v..v..v..v..v.vwKKwwwwv',
                          '.vwwwwwwwwwwwwwwwwwwwwwwwwKKwwwww',
                          'vv.v...d..d..d..d..d..d.vwwwwKdKd',
                          '..vv..d..d..d..d..d..d...vwwwwwv.',
                          '......d..d..d..d..d..d...........'], key)
    a.rect(cx - 15, sy + 3, cx + 15, FLOOR - 1, 'stone', 0.5)            # the block, its carved fish, the slab
    for y in range(sy + 3, FLOOR - 1):
        a.put(cx - 15, y, 'stone', 0.72)
        a.put(cx + 14, y, 'stone', 0.28)
    for x in range(cx - 15, cx + 15):
        a.put(x, sy + 3, 'stone', 0.22)
    a.rows(cx - 8, sy + 7, ['....ggggg....g.', '..gg.....gg.gg.', '.g.g.......gg..', '..gg.....gg.gg.', '....ggggg....g.'],
           {'g': ('stone', 0.12)})
    a.rect(cx - 19, sy, cx + 19, sy + 3, 'stone', 0.7)
    a.rect(cx - 19, sy, cx + 19, sy + 1, 'stone', 0.95)
    a.rows(cx - 5, sy - 4, ['cccccccccc', '.CcCCCCcC.', '..CCCCCC..', '...CCCC...'], {'c': ('copper', 0.9), 'C': ('copper', 0.5)})
    for lx, hgt in ((cx - 16, 5), (cx - 12, 3), (cx + 11, 3), (cx + 15, 6)):                          # candles
        a.rect(lx, sy - hgt, lx + 2, sy, 'wool', 0.85)
        a.put(lx, sy - hgt - 1, 'flame', 0.8, True)
        a.put(lx, sy - hgt - 2, 'flame', 1.0, True)
    a.light(cx - 14, sy - 7, 46, 0.8, 'candle')
    a.light(cx + 14, sy - 8, 46, 0.8, 'candle')
    a.rows(x0 + 5, FLOOR - 7, ['...w.....', '..wvw.w..', '.vwwvwvw.', 'wvdwvwdvw', 'vwvvwvwwv'], key)     # a heap of bones
    for y, items in ((181, ['.ww..', 'wKKw.', 'wwww.', '.dd..']), (194, ['.v...v', 'v.v.v.', '.vvvv.', '..vv..'])):   # shelves
        a.rect(x1 - 19, y, x1 - 3, y + 2, 'beam', 0.6)
        a.rect(x1 - 19, y + 1, x1 - 3, y + 2, 'beam', 0.3)
        a.rows(x1 - 16, y - 4, items, key)
    a.rows(x1 - 8, 176, ['.r.', 'rRr', 'rRr', 'rrr', '.r.'], {'r': ('red', 0.45), 'R': ('red', 0.8)})
    herbs(a, x1 - 24, CEIL + 9)


def draw_worms(a, x0):
    """The worm room: a long timber bed of black earth with a glass front, a sack of bones to feed it, a shelf
    over it. game.c draws the worms and the bones in the earth."""
    x1 = x0 + WORMS_W
    rng = a.rng
    bx0, by0, bx1, by1 = BED
    plank_wall(a, x0 + 4, x1)
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x0, CEIL, FLOOR + 6)
    a.layer = PROP
    a.rect(bx0 - 3, by0 - 2, bx1 + 2, FLOOR, 'beam', 0.42)                # the box: boards, lit rim, corner irons
    a.rect(bx0 - 3, by0 - 2, bx0 - 2, FLOOR, 'beam', 0.8)
    a.rect(bx0 - 3, by1 + 1, bx1 + 2, by1 + 2, 'beam', 0.7)
    a.rect(bx1 + 1, by0 - 2, bx1 + 2, FLOOR, 'beam', 0.2)
    for y in range(by0, by1):                                             # black earth, darker below, with crumbs in it
        for x in range(bx0, bx1):
            a.put(x, y, 'dirt', 0.36 - 0.012 * (y - by0) + (rng.random() - 0.5) * 0.1)
    for _ in range(16):
        x, y = rng.randrange(bx0 + 1, bx1 - 2), rng.randrange(by0 + 2, by1 - 1)
        a.put(x, y, 'dirt', 0.78)
        a.put(x + 1, y, 'dirt', 0.6)
    for sx, sy, n in ((bx0 + 3, by0 + 6, 11), (bx0 + 19, by0 + 11, 13), (bx0 + 35, by0 + 5, 10)):     # the worms' runs
        y = sy
        for x in range(sx, sx + n):
            a.put(x, y, 'dirt', 0.04)
            a.put(x, y + 1, 'dirt', 0.14)
            if rng.random() < 0.35:
                y = min(by1 - 3, max(by0 + 3, y + rng.choice((-1, 1))))
    for x in range(bx0 - 1, bx1):                                         # straw and moss on top, heaped a little over the rim
        h = 1 + (1 if (x * 5 // 7) % 4 < 2 else 0)
        for k in range(h):
            a.put(x, by0 - 1 - k, 'straw' if rng.random() < 0.6 else 'green', 0.5 + 0.25 * rng.random())
    for cx in (bx0 - 3, bx1 - 1):
        for y in (by0 - 1, by1 + 1):
            a.rect(cx, y, cx + 3, y + 1, 'iron', 0.65)
    for k in range(6):                                                    # the glass catches the lamp
        a.put(bx0 + 2 + k // 2, by0 + 8 - k, 'glass', 0.55)
    bone = {'w': ('wool', 0.95), 'v': ('wool', 0.72), 's': ('straw', 0.55), 'S': ('straw', 0.38), 'K': ('beam', 0.15), 'r': ('red', 0.55)}
    a.rows(x1 - 13, FLOOR - 13, ['..w....w...', '.wvw..wvw..', '..v.w.v....', '..vwvwv.w..', '.sssssssss.', '.SsssssssS.', '..rrrrrrr..',
                                '.sssssssss.', 'sssssssssSS', 'sssSsssssSS', 'ssssssSssSS', 'SssssssssSS', '.SSSSSSSSS.'], bone)   # a sack of bones
    sy = 181                                                              # the shelf: a jar of worms, a scoop, bone meal
    a.rect(bx0 + 4, sy, bx1 - 6, sy + 2, 'beam', 0.62)
    a.rect(bx0 + 4, sy + 1, bx1 - 6, sy + 2, 'beam', 0.3)
    for lx in (bx0 + 7, bx1 - 10):
        a.rect(lx, sy + 2, lx + 1, sy + 4, 'iron', 0.5)
    jar = {'c': ('copper', 0.7), 'g': ('glass', 0.62), 'G': ('glass', 0.85), 'd': ('dirt', 0.4), 'p': ('red', 0.85), 'w': ('wool', 0.85), 'v': ('wool', 0.65)}
    a.rows(bx0 + 8, sy - 9, ['.ccccc.', 'gG...gg', 'gGpp..g', 'gddppdg', 'gdpdddg', 'gddpppg', 'gdddddg', 'ggggggg', '.ggggg.'], jar)
    a.rows(bx0 + 18, sy - 7, ['.cccc.', 'gG..gg', 'gwwvwg', 'gvwwwg', 'gwwvwg', 'gwvwwg', 'gggggg'], jar)
    a.rows(bx0 + 27, sy - 4, ['....iii', 'ss.iIIi', 'sssiIIi', '....iii'], {'i': ('iron', 0.7), 'I': ('iron', 0.4), 's': ('straw', 0.6)})
    lantern(a, x1 - 13, 0, chain=1)
    a.light((bx0 + bx1) // 2 - 4, by0 - 6, 50, 0.7, 'lamp')


SMITH_X0, SMITH_ROOM_W = 56, 104          # game.c SMITH_X, SMITH_W


def draw_smithy(a, x0):
    """The smelting and smithing room (Silver, Dec 30: "hand draw ... the smithing room for the low detail version"): a clay furnace on field stones with its bellows, the brick
    hearth, the anvil on its stump, tools on a rail, a tub to quench in and a basket of ore. Everything stands where the browser's does. Its fires are out: game.c draws them."""
    x1 = x0 + SMITH_ROOM_W
    rng = a.rng
    plank_wall(a, x0 + 4, x1, base=0.5)
    for y in range(CEIL + 8, FLOOR):                                     # soot over the furnace and the hearth
        for x in range(x0 + 4, x1):
            k = max(0, 1 - abs(x - x0 - 30) / 22) + max(0, 1 - abs(x - x0 - 74) / 16) * .6
            a.shade(x, y, -0.16 * k * (1 - (y - CEIL - 8) / 50))
    ceiling(a, x0, x1)
    floor(a, x0, x1)
    post(a, x0, CEIL, FLOOR + 6)
    a.layer = PROP
    # the pipe, up through the roof into the still's chimney
    for y in range(CEIL + 2, 181):
        for i, v in enumerate((0.22, 0.62, 0.45, 0.18)):
            a.put(x0 + 28 + i, y, 'iron', v)
    a.rect(x0 + 27, 169, x0 + 33, 171, 'iron', 0.62)
    a.rect(x0 + 27, 170, x0 + 33, 171, 'iron', 0.3)
    # the furnace: a shaft of clay that narrows upwards, bound with withies
    cx = x0 + 30
    for y in range(180, FLOOR - 1):
        half = 7 + (y - 180) * 6 / 28
        for x in range(int(round(cx - half)), int(round(cx + half)) + 1):
            t = (x - cx) / half
            v = 0.92 - 0.42 * abs(t - 0.2) ** 1.4 - (0.3 if abs(t) > 0.88 else 0)
            a.put(x, y, 'dirt', max(0.15, v + (rng.random() - 0.5) * 0.05))
    a.rect(cx - 6, 179, cx + 7, 180, 'dirt', 1.0)
    a.rect(cx - 5, 180, cx + 6, 181, 'dirt', 0.08)
    for pts in (((cx - 3, 183), (cx - 3, 184), (cx - 2, 185), (cx - 2, 186)), ((cx + 4, 188), (cx + 3, 189), (cx + 3, 190), (cx + 4, 191), (cx + 4, 192))):      # cracks from the heat
        for x, y in pts:
            a.put(x, y, 'dirt', 0.1)
    for y, half in ((184, 8), (192, 10)):                                # withies, twisted
        for x in range(cx - half, cx + half + 1):
            a.put(x, y, 'straw', 0.5 if (x + y) % 3 else 0.24)
            a.put(x, y + 1, 'straw', 0.2 if (x + y) % 3 else 0.1)
    stones = ((cx - 13, 203, 4, 5), (cx - 13, 198, 4, 4), (cx - 11, 195, 4, 3), (cx - 7, 194, 4, 3), (cx - 3, 193, 5, 3), (cx + 2, 194, 4, 3), (cx + 6, 195, 4, 3),
              (cx + 8, 198, 5, 4), (cx + 8, 203, 5, 5), (cx - 9, 202, 2, 6), (cx + 6, 202, 2, 6), (cx - 9, 198, 2, 3), (cx + 6, 198, 2, 3))
    for i, (sx, sy, w, h) in enumerate(stones):                          # its foot of field stones, round the mouth
        for y in range(h):
            for x in range(w):
                if w > 3 and x in (0, w - 1) and y in (0, h - 1):
                    a.put(sx + x, sy + y, 'stone', 0.1)
                    continue
                a.put(sx + x, sy + y, 'stone', (0.66, 0.54, 0.74)[i % 3] + (0.24 if y == 0 else -0.24 if y == h - 1 or x == w - 1 else 0))
    for y in range(197, FLOOR - 1):                                      # the mouth, black inside
        half = 5 if y > 200 else (2, 4, 5, 5)[y - 197]
        for x in range(cx - half, cx + half + 1):
            a.put(x, y, 'beam', 0.1 if y < 206 or rng.random() < .6 else 0.32)
    # the bellows between the furnace and the hearth: nozzle, leather in folds, two boards, on a trestle
    for px in (x0 + 49, x0 + 61):
        a.rect(px, 196, px + 2, FLOOR - 1, 'beam', 0.42)
        a.rect(px, 196, px + 1, FLOOR - 1, 'beam', 0.6)
    a.rect(x0 + 48, 202, x0 + 64, 203, 'beam', 0.6)
    for i in range(20):
        x = x0 + 46 + i
        hi, lo = 192 - (i * 6) // 19, 194 + (i * 3) // 19
        for y in range(hi, lo + 1):
            k = (y - hi) / (lo - hi + 1)
            a.put(x, y, 'smoked', 0.1 if abs(k - 0.36) < 0.09 and i > 3 or abs(k - 0.7) < 0.08 and i > 6 else 0.46 - 0.22 * k)
        a.put(x, hi - 1, 'plank', 0.6)
        a.put(x, hi, 'plank', 0.25)
        a.put(x, lo + 1, 'plank', 0.55)
        a.put(x, lo + 2, 'plank', 0.22)
        if i % 4 == 2:
            a.put(x, hi - 1, 'copper', 0.8)
    for i in range(7):
        a.put(x0 + 45 - i, 194 + i // 2, 'iron', 0.75)
        a.put(x0 + 45 - i, 195 + i // 2, 'iron', 0.35)
    for y in range(CEIL + 8, 184):                                       # the rope that lifts it
        a.put(x0 + 64, y, 'straw', 0.34 if y % 2 else 0.2)
    a.rect(x0 + 62, 184, x0 + 67, 185, 'beam', 0.5)
    # a basket of bog iron under it
    a.rows(x0 + 49, 200, ['...rRr.rR...', '.rRqRrRqRrR.', 'SSSSSSSSSSSS', 'KsSsSsSsSsSK', 'sSsSsSsSsSsS', '.sSsSsSsSsS.', '.KsSsSsSsSK.', '..KKKKKKKK..'],
           {'r': ('smoked', 0.32), 'R': ('copper', 0.55), 'q': ('copper', 0.82), 'S': ('straw', 0.68), 's': ('straw', 0.38), 'K': ('straw', 0.14)})
    # the hearth: bricks with an iron rim, coals on it, an ash hole below
    for y in range(190, FLOOR - 1):
        for x in range(x0 + 66, x0 + 86):
            side = x >= x0 + 82
            row = (y - 190) // 3
            joint = (y - 190) % 3 == 2 or (x - x0 + (row % 2) * 3) % 6 == 0
            v = 0.16 if joint else 0.44 + rng.uniform(-0.07, 0.07)
            a.put(x, y, 'brick', v * (0.55 if side else 1))
    a.rect(x0 + 65, 188, x0 + 87, 190, 'iron', 0.42)
    a.rect(x0 + 65, 188, x0 + 87, 189, 'iron', 0.6)
    a.rows(x0 + 67, 184, ['......kKk.......', '...kKkkkKkkk....', '.kkkKkkkkkKkkKk.', 'kkKkkkKkkkkkKkkk'], {'k': ('iron', 0.2), 'K': ('iron', 0.42)})
    for y in range(199, FLOOR - 1):
        half = (2, 3, 4)[min(2, y - 199)]
        for x in range(x0 + 74 - half, x0 + 75 + half):
            a.put(x, y, 'beam', 0.06 if y < 205 or (x * 5 + y * 3) % 4 else 0.35)
    for i in range(8):                                                   # the poker leans on it
        a.put(x0 + 80 + i // 2, 187 - i, 'iron', 0.45)
    # the anvil on its stump (ANVIL_X in game.c is 16 px left of its middle)
    a.rows(x0 + 84, 192, ['..iiiiiiiiiiiiii.', 'IIhhhhhhhhhhhhhhh', '.kIIIIiiiiiiIIIIk', '...kkkIIiiIIkk...', '......KIiiIK.....', '.....kIIiiIIk....', '....kIIIIIIIIk...'],
           {'h': ('iron', 0.52), 'i': ('iron', 0.74), 'I': ('iron', 0.44), 'k': ('iron', 0.24), 'K': ('iron', 0.16)})
    for y in range(199, FLOOR):
        for x in range(x0 + 87, x0 + 99):
            v = 0.5 - 0.3 * abs((x - x0 - 91) / 7) + (0.08 if (x * 3) % 5 == 0 else 0)
            a.put(x, y, 'plank', v + 0.12 + (0.25 if y == 199 else 0))
    a.rect(x0 + 87, 202, x0 + 99, 203, 'iron', 0.7)
    a.rect(x0 + 87, 203, x0 + 99, 204, 'iron', 0.25)
    # the rail of tools: two pairs of tongs, a horseshoe, a spade's blade, two hammers
    a.rect(x0 + 46, 174, x0 + 98, 176, 'beam', 0.3)
    a.rect(x0 + 46, 174, x0 + 98, 175, 'beam', 0.55)
    tone = {'i': ('iron', 0.68), 'I': ('iron', 0.48), 'k': ('iron', 0.3), 'w': ('plank', 0.5), 'W': ('plank', 0.3)}
    for tx in (x0 + 48, x0 + 55):
        a.rows(tx, 176, ['i...I', '.i.I.', '.i.I.', '..i..', '.I.i.', '.I.i.', '.I.i.', '.I.i.', '.I.i.'], tone)
    a.rows(x0 + 69, 177, ['ii.II', 'i...I', 'i...I', '.iII.'], tone)
    a.rows(x0 + 75, 177, ['iiiiI', '.iiII', '..iI.', '..I..'], tone)
    for hx in (x0 + 83, x0 + 90):
        a.rows(hx, 176, ['iiiiI', 'IIIIk', '..wW.', '..wW.', '..wW.', '..wW.', '..wW.', '..wW.'], tone)
    # the tub to quench in
    for y in range(200, FLOOR):
        for x in range(x0 + 5, x0 + 16):
            v = 0.5 + 0.3 * (1 - abs((x - x0 - 11) / 6)) - (0.16 if (x - x0) % 3 == 1 else 0)
            a.put(x, y, 'plank', v)
    for hy in (203, 207):
        a.rect(x0 + 5, hy, x0 + 16, hy + 1, 'iron', 0.62)
    a.rect(x0 + 5, 200, x0 + 16, 201, 'plank', 0.85)
    a.rect(x0 + 6, 201, x0 + 15, 202, 'ice', 0.4)
    a.rows(x0 + 7, 201, ['ww..w'], {'w': ('ice', 0.85)})
    near = a.L == PROP                                                   # a dark line on the wall round everything, or it is lost before the boards
    ring = np.zeros_like(near)
    ring[1:] |= near[:-1]; ring[:-1] |= near[1:]; ring[:, 1:] |= near[:, :-1]; ring[:, :-1] |= near[:, 1:]
    ring &= a.L == WALL
    a.v[ring] = a.v[ring] * 0.35
    lantern(a, x0 + 78, 0, chain=1)
    a.light(x0 + 40, 186, 60, 0.75, 'lamp')


# The small legendary fish of the kirp (Silver), 16x9, heads right, two tail beats each; game.c LEGEND order:
# golden perch, emerald roach, fire ruff, moon bream, aurora trout, ice grayling.
LEGENDS = [
    ['................', '......RRR.......', 'Y...YYYYYYYY....', 'YY.YYMYYMYYYWK..', '.YYYYMYYMYYYYYY.', 'YY.YYMYYMYYYYY..', 'Y...YYYYYYY.....', '......R..R......', '................'],
    ['................', '.......RR.......', 'R....GGGGGG.....', 'RR.GGYYGYYGGRK..', '.RGGGYYYYYYGGGG.', 'RR.GGGYYYYGGGG..', 'R....WWWWWW.....', '......R.R.......', '................'],
    ['................', '.....Y.Y.Y......', '....YRYRYRY.....', 'R..RRRRRRRRRWK..', 'RRRORRORRORRRRR.', 'R..OOOOOOOOOOO..', '.....YYYYY......', '................', '................'],
    ['......BB........', '.....BBBBB......', 'B...BLLLLLLB....', 'BB.BLLYYYLLLWK..', '.BBLLYYWYLLLLLL.', 'BB.BLLYYYLLLLL..', 'B...BLLLLLLB....', '.....BBBB.......', '......B.........'],
    ['................', '.......L........', 'L...LLLLLLL.....', 'LL.LLGLLGLLLWK..', '.LLGGGGGGGGGGGL.', 'LL.OOGOOGOOOOO..', 'L...OOOOOOO.....', '......O..O......', '................'],
['.....BSBSB......', '.....SBSBSB.....', 'B...BBSBSBBB....', 'BB.BIIIIIIIIWK..', '.BBISISISIIIIIB.', 'BB.BIIIIIIIII...', 'B...SSSSSSS.....', '......S..S......', '................'],
]


# The same six just caught, 12x7 (Silver, Dec 24: worms make them grow, so they start out a little smaller).
LEGENDS_S = [
    ['............', '.....RR.....', 'Y..YYYYYY...', 'YYYMYYMYYWK.', 'YYYMYYMYYYY.', 'Y..YYYYYY...', '....R..R....'],
    ['............', '.....RR.....', 'R..GGGGG....', 'RRGGYYYGGRK.', 'RRGGGYYGGGG.', 'R..WWWWW....', '....R.R.....'],
    ['............', '...Y.Y.Y....', 'R..RYRYRR...', 'RRRRRRRRRWK.', 'RRRORRORRRR.', 'R..OOOOOOO..', '....YYY.....'],
    ['....BBB.....', 'B..BLLLLB...', 'BBBLLYYLLL..', 'BBBLYYWYLWK.', 'BBBLLYYLLLL.', 'B..BLLLLB...', '.....BB.....'],
    ['............', '.....LL.....', 'L..LLLLLL...', 'LLLGLLGLLWK.', 'LLGGGGGGGGL.', 'L..OOOOOO...', '....O..O....'],
    ['....BSBS....', '....SBSB....', 'B..BSBSBB...', 'BBBIIIIIIWK.', 'BBISISIIIIB.', 'B..SSSSSS...', '....S..S....'],
]


def legend_big(n):
    """The full-grown one of kind n, 26x15 (Silver, Dec 24): the same colours and marks on a deep, heavy body."""
    W, H, CX, CY = 26, 15, 14.5, 7
    g = [['.'] * W for _ in range(H)]
    ry = (4.6, 4.4, 4.6, 6.2, 4.2, 4.4)[n]
    fin, tail = 'RRYBLB'[n], 'YRRBLB'[n]
    for x in range(6, 25):                                               # the body: blunt head, slim at the tail
        t = (x - CX) / 10
        half = ry * max(0.0, 1 - abs(t) ** 2.4) ** 0.6
        if x < 9:
            half = max(half, 1.4)
        for y in range(H):
            d = y - CY
            if abs(d) > half:
                continue
            v = d / ry                                                   # -1 the back, 1 the belly
            if n == 0:
                c = 'O' if v > 0.62 else 'M' if x in (9, 12, 15, 18) and v < 0.45 else 'Y'
            elif n == 1:
                c = 'W' if v > 0.55 else 'Y' if (x * 2 + y * 3) % 7 < 2 and x < 21 else 'G'
            elif n == 2:
                c = 'Y' if v > 0.72 else 'O' if v > 0.3 or (x * 5 + y * 3) % 11 == 0 else 'R'
            elif n == 3:
                r = (x - 13) ** 2 + (y - 7) ** 2
                c = 'W' if r <= 2 else 'Y' if r <= 9 else 'B' if abs(d) > half - 1 else 'L'
            elif n == 4:
                c = 'O' if v > 0.4 else 'G' if abs(d - (1 if x % 6 < 3 else 0)) < 1.2 else 'O' if (x * 3 + y * 5) % 13 == 0 else 'L'
            else:
                c = 'S' if v > 0.5 or (x + 2 * y) % 5 == 0 and x < 21 else 'I'
            g[y][x] = c
    for x in range(6):                                                   # the forked tail
        for y in range(H):
            d = abs(y - CY)
            if d <= 5 - x * 0.8 and d >= 2.6 - x * 1.1:
                g[y][x] = tail
    top = {x: min(y for y in range(H) if g[y][x] != '.') for x in range(9, 22)}
    low = {x: max(y for y in range(H) if g[y][x] != '.') for x in range(9, 22)}
    lo, hi, tall = ((11, 18, 2), (12, 16, 2), (10, 19, 2), (11, 16, 1), (12, 16, 2), (9, 19, 3))[n]
    for x in range(lo, hi + 1):                                          # the back fin: spines on the ruff, a sail on the grayling
        k = tall - (x == lo) - (x == hi)
        for i in range(1, k + 1):
            if top[x] - i >= 0 and not (n == 2 and x % 2):
                g[top[x] - i][x] = 'S' if n == 5 and (x + i) % 2 else fin
    under = 'RRYBOS'[n]
    for x in (11, 12, 17, 18):
        for i in range(1, 3 if x in (11, 17) else 2):
            if low[x] + i < H:
                g[low[x] + i][x] = under
    for x, y in ((18, 8), (19, 8), (18, 9)):                             # the side fin and the gill
        g[y][x] = under
    g[5][21], g[5][22] = 'R' if n == 1 else 'W', 'K'
    g[8][23] = g[8][24] if g[8][24] != '.' else g[8][23]
    return [''.join(r) for r in g]


def legend_strip():
    """legend_s.png, legend.png, legend_b.png (small, middling, full-grown): 12 frames, two a kind; in the second the
    tail fin is folded."""
    rgb = {k: tuple(int(v[i:i + 2], 16) for i in (1, 3, 5)) + (255,) for k, v in PAL16.items()}
    rgb['G'], rgb['B'] = rgb['G1'], rgb['B1']
    for name, kinds, fold in (('legend_s', LEGENDS_S, 1), ('legend', LEGENDS, 1), ('legend_b', [legend_big(n) for n in range(6)], 2)):
        h, w = len(kinds[0]), len(kinds[0][0])
        out = np.zeros((h, w * 12, 4), np.uint8)
        for n, rows in enumerate(kinds):
            for f in range(2):
                for y, row in enumerate(rows):
                    assert len(row) == w and len(rows) == h, (name, n, y, len(row))
                    for x, ch in enumerate(row):
                        if ch == '.' or (f and x < fold):
                            continue
                        out[y, (n * 2 + f) * w + x] = rgb[ch]
                if f:                                                   # folded: the lobes come together
                    c = rgb[next(ch for ch in rows[h // 2] if ch != '.')]
                    for x in range(fold - 1, fold * 3 - 2 if fold > 1 else 1):   # the big one's fork closes up too
                        for y in range(h // 2 - (fold > 1), h // 2 + fold):
                            if not out[y, (n * 2 + 1) * w + x, 3]:
                                out[y, (n * 2 + 1) * w + x] = c
        Image.fromarray(out).save(os.path.join(PNG, name + '.png'))


def lower_rooms_only(*only):
    """Draw room_aqua.png, room_altar.png, room_worms.png (rows LOW_CEIL..LOW_FLOOR+5) and legend.png alone, the rooms'
    colours all snapped to ones the bunker already uses: the palette is nearly full."""
    global CEIL, FLOOR
    src = [np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGBA'))[46:ROOM_Y1, CORE_X0 - 2:CORE_X1 + 2]]
    for name in ROOMS + ['radio']:
        src.append(np.array(Image.open(os.path.join(PNG, 'room_%s.png' % name)).convert('RGBA')))
    old = np.unique(np.concatenate([k[k[..., 3] > 0][:, :3] for k in src]), axis=0).astype(float) / 255
    keep = CEIL, FLOOR
    CEIL, FLOOR = LOW_CEIL, LOW_FLOOR
    try:
        for name, x0, w, seed, fn in (('aqua', AQUA_X0, AQUA_W, 52, draw_aquarium), ('altar', ALTAR_X0, ALTAR_W, 53, draw_altar),
                                     ('smoke', SAUNA_X0, SAUNA_W, 54, draw_smoke), ('worms', WORMS_X0, WORMS_W, 55, draw_worms), ('smithy', SMITH_X0, SMITH_ROOM_W, 56, draw_smithy)):
            if only and name not in only: continue
            a = Art(x0, LOW_CEIL, w, LOW_FLOOR + 6 - LOW_CEIL, seed=seed)
            fn(a, x0)
            im = snap_map(a.render(), old)
            if name == 'aqua':
                im = tank_water(im)
            Image.fromarray(im).save(os.path.join(PNG, 'room_%s.png' % name))
    finally:
        CEIL, FLOOR = keep
    if not only: legend_strip()


def snap_map(im, keep):
    """Float RGBA -> uint8 RGBA using only the colours in keep (dithered)."""
    h, w = im.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w]
    dth = (BAYER[ys & 3, xs & 3] - 0.47)[..., None] * 0.07
    rgb = np.clip(im[..., :3] + dth, 0, 1).reshape(-1, 3)
    best = np.argmin(((rgb[:, None, :] - keep[None]) ** 2).sum(2), axis=1)
    out = np.zeros((h, w, 4), np.uint8)
    out[..., :3] = (keep[best].reshape(h, w, 3) * 255).round().astype(np.uint8)
    out[..., 3] = (im[..., 3] > 0) * 255
    return out


def wall_only():
    """The ladder's side of the core in world_v7/v8 and nothing else: the changing room, with no wall
    between it and the ladder since Dec 27 (Silver)."""
    c = Art(CORE_X0 - 2, 46, CORE_X1 - CORE_X0 + 4, ROOM_Y1 - 46, seed=7)
    draw_core(c)
    im, old = c.render(), room_colours()
    for wname in ('world_v7.png', 'world_v8.png'):
        wp = os.path.join(PNG, wname)
        pic = Image.open(wp)
        wi = np.array(pic.convert('RGBA'))
        new = snap_map(im, old)
        wi[CEIL:FLOOR + 6, 444:508] = new[CEIL - 46:FLOOR + 6 - 46, 444 - (CORE_X0 - 2):508 - (CORE_X0 - 2)]
        Image.fromarray(wi).convert(pic.mode).save(wp)


def lines_only():
    """The bare wall over the stove in world_v7/v8, where a fish string was painted, and nothing else: the game draws
    the lines and the fish that are really on them (Silver, Dec 24). Colours the core already uses."""
    c = Art(CORE_X0 - 2, 46, CORE_X1 - CORE_X0 + 4, ROOM_Y1 - 46, seed=7)
    draw_core(c)
    im = c.render()
    for wname in ('world_v7.png', 'world_v8.png'):
        wp = os.path.join(PNG, wname)
        pic = Image.open(wp)
        wi = np.array(pic.convert('RGBA'))
        old = np.unique(wi[46:ROOM_Y1, CORE_X0 - 2:CORE_X1 + 2, :3].reshape(-1, 3), axis=0).astype(float) / 255
        new = snap_map(im, old)
        wi[78:92, 350:404] = new[78 - 46:92 - 46, 350 - (CORE_X0 - 2):404 - (CORE_X0 - 2)]
        Image.fromarray(wi).convert(pic.mode).save(wp)


def woodbox_only():
    """Put the log rack by the stove, the jar shelf and the calendar into world_v7/v8 and touch nothing else: colours the core already uses."""
    c = Art(CORE_X0 - 2, 46, CORE_X1 - CORE_X0 + 4, ROOM_Y1 - 46, seed=7)
    draw_core(c)
    im = c.render()
    for wname in ('world_v7.png', 'world_v8.png'):
        wp = os.path.join(PNG, wname)
        pic = Image.open(wp)
        wi = np.array(pic.convert('RGBA'))
        old = np.unique(wi[46:ROOM_Y1, CORE_X0 - 2:CORE_X1 + 2, :3].reshape(-1, 3), axis=0).astype(float) / 255
        new = snap_map(im, old)
        for y0, y1, xa, xb in ((86, 102, 404, 444), (84, 86, 429, 444), (102, FLOOR, 402, 447)):   # shelf and calendar, rack
            wi[y0:y1, xa:xb] = new[y0 - 46:y1 - 46, xa - (CORE_X0 - 2):xb - (CORE_X0 - 2)]
        Image.fromarray(wi).convert(pic.mode).save(wp)


def rooms_only():
    """Redraw the room pictures (and the core's fish string) without re-running main(), which
    would re-quantize world_v7 and with it the ground art: colours snap to those the core in
    world_v7 already uses where one is close; the rest join as a few new ones."""
    world = np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGBA'))
    corepx = world[46:ROOM_Y1, CORE_X0 - 2:CORE_X1 + 2]
    old = np.array(sorted(set(map(tuple, corepx[..., :3].reshape(-1, 3)))), float) / 255
    draw = dict(workshop=draw_workshop, shed=draw_shed, cellar=draw_cellar, still=draw_still)
    arts, ims, x0 = [], [], CORE_X0
    for name in ROOMS:
        w = STILL_W if name == 'still' else ROOM_W
        x0 -= w
        a = Art(x0, ROOM_Y0, w, ROOM_Y1 - ROOM_Y0, seed=SEED.get(name, 31))
        draw[name](a, x0)
        arts.append(a)
        ims.append(a.render(1.2 if name == 'cellar' else 1.0))
    core = Art(CORE_X0 - 2, 46, CORE_X1 - CORE_X0 + 4, ROOM_Y1 - 46, seed=7)
    draw_core(core)
    ims.append(core.render())
    q = quantize(ims, 140)
    cols = np.unique(np.concatenate([p[p[..., 3] > 0][:, :3] for p in q]), axis=0).astype(float) / 255
    keep = []
    for c in cols:
        d = ((old - c) ** 2).sum(1)
        keep.append(old[d.argmin()] if d.min() < 0.0035 else c)
    keep = np.unique(np.array(keep), axis=0)
    for name, im in zip(ROOMS, ims):
        Image.fromarray(snap_map(im, keep)).save(os.path.join(PNG, 'room_%s.png' % name))
    # the core: only the fish string over the stove and the calendar by the ladder change
    c = snap_map(ims[-1], keep)
    for wname in ('world_v7.png', 'world_v8.png'):
        wp = os.path.join(PNG, wname)
        wi = np.array(Image.open(wp).convert('RGBA'))
        if wname == 'world_v8.png':
            wi = wi.copy()
        for (y0, y1, xa, xb) in ((78, 92, 352, 404), (84, 101, 429, 444)):    # bare wall over the stove, calendar
            sub = c[y0 - 46:y1 - 46, xa - (CORE_X0 - 2):xb - (CORE_X0 - 2)]
            wi[y0:y1, xa:xb][sub[..., 3] > 0] = sub[sub[..., 3] > 0]
        Image.fromarray(wi[..., :3] if wname == 'world_v8.png' else wi).save(wp)
    nnew = len({tuple(k) for k in (keep * 255).round().astype(int)} - {tuple(k) for k in (old * 255).round().astype(int)})
    print('rooms:', ', '.join(ROOMS), '%d colours, %d not in the core' % (len(keep), nnew))


def room_only(name):
    """Redraw only room_<name>.png, its colours snapped to the game's palette as it is
    (src/assets.c), so no other picture changes and the palette does not grow."""
    import re
    src = open(os.path.join(HERE, '..', 'src', 'assets.c')).read()
    body = src[src.index('PALETTE_RGB'):]
    body = body[body.index('{') + 1:body.index('}')]
    pal = [int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{6})', body)]
    n = int(re.search(r'#define PAL_COLOURS (\d+)', open(os.path.join(HERE, '..', 'src', 'assets.h')).read()).group(1))
    keep = np.array([((v >> 16) & 255, (v >> 8) & 255, v & 255) for v in pal[:n]], float) / 255
    x0 = CORE_X0 - ROOM_W * (ROOMS.index(name) + 1)
    draw = dict(workshop=draw_workshop, shed=draw_shed, cellar=draw_cellar)
    a = Art(x0, ROOM_Y0, ROOM_W, ROOM_Y1 - ROOM_Y0, seed=SEED[name])
    draw[name](a, x0)
    Image.fromarray(snap_map(a.render(1.2 if name == 'cellar' else 1.0), keep)).save(os.path.join(PNG, 'room_%s.png' % name))
    print('room_%s.png redrawn at x' % name, x0)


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
# woodshed lantern 236,80; cellar lamp 166,83 (order since Dec 21) (cold, steady); smoke sauna lantern 109,82, fire 73,145 r56.
N_COLOURS = 140                     # the bunker's share of the 255-colour palette


def main():
    world = soil_world()
    core = Art(CORE_X0 - 2, 46, CORE_X1 - CORE_X0 + 4, ROOM_Y1 - 46, seed=7)
    draw_core(core)
    arts, pics = [core], [core.render()]
    draw = dict(workshop=draw_workshop, shed=draw_shed, cellar=draw_cellar, still=draw_still)
    x0 = CORE_X0
    for k, name in enumerate(ROOMS):
        w = STILL_W if name == 'still' else ROOM_W
        x0 -= w
        a = Art(x0, ROOM_Y0, w, ROOM_Y1 - ROOM_Y0, seed=SEED.get(name, 31))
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
    if sys.argv[1:] == ['rooms']:
        rooms_only()
    elif sys.argv[1:2] == ['room']:
        room_only(sys.argv[2])          # python3 art/bunker.py room shed
    elif sys.argv[1:] == ['woodbox']:
        woodbox_only()
    elif sys.argv[1:] == ['lines']:
        lines_only()
    elif sys.argv[1:] == ['wall']:
        wall_only()
    elif sys.argv[1:] == ['radio']:
        radio_only()
    elif sys.argv[1:] == ['bed']:
        bed_only()
    elif sys.argv[1:2] == ['aqua']:
        lower_rooms_only(*sys.argv[2:])      # python3 art/bunker.py aqua smoke: only that one
    else:
        main()
