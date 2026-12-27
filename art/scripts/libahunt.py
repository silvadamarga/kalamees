#!/usr/bin/env python3
"""The libahunt, the werewolf behind the cave bear's den (Dec 25; redrawn the same day: "really good", "scary").

A small rig like art/scripts/bear.py. A pose is a handful of points (hips, shoulders, head, hands, toes); frames are poses
or the way between two. Each body part is drawn 4x, rounded and lit from above and behind, so it stays a near black shape
with a cold rim, then brought down to pixels: hackles, ribs, long claws, a mouth full of teeth and burning eyes.

Frames (cell 128 x 98, anchor (60, 97) = bottom middle, faces right):
  were_idle.png  4  hunched, breathing, claws hanging
  were_howl.png  7  sinks down, rises, throws its head back and howls (the last two repeat)
  were_run.png   8  the charge, on all fours
  were_walk.png  6  close to you: up on its hind legs, claws out
  were_prowl.png 20 roaming: a low stalk, 2 px of ground a frame, so its feet stay where they are put
  were_sniff.png 6  a stop: down to the ground, two of sniffing it, up, and two of sniffing the air
  were_turn.png  1  half way round when it turns back
  were_claw.png  6  arm back, higher, the slash, its end, and up again
  were_hurt.png  2  silver burns it
  were_die.png   7  staggers, falls on its knees and then its face; the last one stays
  libahunt.png      a portrait for the wiki, 48 px wide
Needs numpy, scipy and Pillow. Run: python3 art/scripts/libahunt.py [preview.png]"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
W, H, S = 128, 98, 4
YO = 12                                 # poses are laid out for the ground at 84
GY = 84
RAMP = ['0b0b16', '15161f', '27202a', '38383c', '545460', '76768a', 'a19f9c', 'c3d4ea']
HEX = {'K': '070405', 'w': 'f4f8fd', 't': 'afbabd', 'm': '421215', 'r': '8d3013', 'e': 'fa582a', 'E': 'fee7ac', 'g': 'a93d16', 's': 'c3d4ea'}
rgb = lambda h: tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def rot(p, a, c=(0, 0)):
    a = math.radians(a); s, co = math.sin(a), math.cos(a); x, y = p[0] - c[0], p[1] - c[1]
    return (c[0] + x * co - y * s, c[1] + x * s + y * co)


def ik(a, p, l1, l2, bend):
    """The joint between a and p, and p pulled in when it is out of reach."""
    dx, dy = p[0] - a[0], p[1] - a[1]; d = math.hypot(dx, dy) or 1e-3; m = l1 + l2 - 0.3
    if d > m: p = (a[0] + dx * m / d, a[1] + dy * m / d); d = m
    ca = (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)
    g = math.atan2(dy, dx) + bend * math.acos(max(-1, min(1, ca)))
    return (a[0] + l1 * math.cos(g), a[1] + l1 * math.sin(g)), p


def spline(pts, n=7):
    out, m = [], len(pts)
    for i in range(m):
        p0, p1, p2, p3 = (pts[(i + k) % m] for k in (-1, 0, 1, 2))
        for k in range(n):
            t = k / n
            out.append(tuple(0.5 * (2 * p1[j] + (p2[j] - p0[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t * t
                                    + (3 * p1[j] - p0[j] - 3 * p2[j] + p3[j]) * t ** 3) for j in (0, 1)))
    return out


class Rig:
    def __init__(self):
        self.tone = np.zeros((H * S, W * S)); self.id = np.zeros((H * S, W * S), int); self.n = 0; self.edge = [0]; self.dots = []; self.soft = np.zeros((H * S, W * S), bool)

    def part(self, shapes, lum=0.0, r=5.0, lit=1.0, root=None, edge=9):
        """shapes: polygons, or (centre, rx, ry) ellipses, or ('limb', points, widths). r: how round it is, in pixels."""
        im = Image.new('1', (W * S, H * S)); d = ImageDraw.Draw(im); q = lambda p: (p[0] * S, (p[1] + YO) * S)
        for s in shapes:
            if s[0] == 'limb':
                for a, b, wa, wb in zip(s[1], s[1][1:], s[2], s[2][1:]):
                    g = math.atan2(b[1] - a[1], b[0] - a[0]) + math.pi / 2; ox, oy = math.cos(g) / 2, math.sin(g) / 2
                    d.polygon([q(p) for p in ((a[0] + ox * wa, a[1] + oy * wa), (b[0] + ox * wb, b[1] + oy * wb),
                                              (b[0] - ox * wb, b[1] - oy * wb), (a[0] - ox * wa, a[1] - oy * wa))], fill=1)
                for p, w in zip(s[1], s[2]): self.ell(d, p, w / 2, w / 2)
            elif len(s) == 3 and not isinstance(s[1], tuple): self.ell(d, *s)
            else: d.polygon([q(p) for p in s], fill=1)
        m = np.array(im); m[(GY + 1 + YO) * S:] = False
        if not m.any(): return
        dist = nd.distance_transform_edt(m) / S; u = np.clip(dist / r, 0, 1); h = r * np.sqrt(1 - (1 - u) ** 2)
        gy, gx = np.gradient(nd.gaussian_filter(h, 3), 1 / S); k = 1 / np.sqrt(gx * gx + gy * gy + 1)
        light = (0.42 * gx + 0.80 * gy + 0.30) * k                                       # from above, a little behind
        self.n += 1; self.edge.append(edge)
        v = lum + lit * light
        if root:                                    # melts into what lies under it around its root
            (x, y), z = root; yy, xx = np.mgrid[0:H * S, 0:W * S]
            f = np.clip(np.hypot(xx / S - x, yy / S - y - YO) / z - 0.45, 0, 1); on = self.id > 0; f = np.where(on, f * f * (3 - 2 * f), 1)
            v = v * f + self.tone * (1 - f)
            self.soft |= m & (f < 0.75)
        self.tone[m] = v[m]; self.id[m] = self.n

    @staticmethod
    def ell(d, c, rx, ry):
        x, y = c[0] * S, (c[1] + YO) * S; d.ellipse([x - rx * S, y - ry * S, x + rx * S, y + ry * S], fill=1)

    def dot(self, p, c, line_to=None):
        """Single pixels on top of it all: teeth, claws, eyes."""
        if line_to is None: self.dots.append((p, c)); return
        n = max(1, int(max(abs(line_to[0] - p[0]), abs(line_to[1] - p[1])) + 0.5))
        for i in range(n + 1): self.dots.append(((p[0] + (line_to[0] - p[0]) * i / n, p[1] + (line_to[1] - p[1]) * i / n), c))

    def image(self):
        b = lambda a: a.reshape(H, S, W, S).transpose(0, 2, 1, 3).reshape(H, W, S * S)
        t, i, soft = b(self.tone), b(self.id), b(self.soft).mean(2) > 0.4; out = np.zeros((H, W, 4), np.uint8); ids = np.zeros((H, W), int); lv = np.zeros((H, W))
        for y in range(H):
            for x in range(W):
                v = i[y, x]; f = v[v > 0]
                if len(f) < S * S // 2: continue
                k = np.bincount(f).argmax(); ids[y, x] = k; lv[y, x] = t[y, x][v == k].mean()
        for y in range(H):
            for x in range(W):
                k = ids[y, x]
                if not k: continue
                q = lv[y, x] + (0.10 if (x * 3 + y * 5) % 11 < 2 else -0.10 if (x * 5 - y * 3) % 13 < 2 else 0)      # short strokes of fur
                near = [ids[y + dy, x + dx] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= x + dx < W and 0 <= y + dy < H]
                if any(n > k for n in near) and not any(soft[y + dy, x + dx] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= x + dx < W and 0 <= y + dy < H): q = max(min(q, 0.0), q - self.edge[max(near)])                                  # dark where a nearer part crosses it
                out[y, x] = rgb(RAMP[int(np.clip(q * 6.2 + 1.2, 0, 7))]) + (255,)
        m = ids > 0; ring = nd.binary_dilation(m) & ~m
        out[ring] = rgb('0b1020') + (255,)
        for (x, y), c in self.dots:
            x, y = int(round(x)), int(round(y + YO))
            if 0 <= x < W and 0 <= y < H: out[y, x] = rgb(HEX[c]) + (255,)
        return out


# hip, sho, head: (x, y); ha: the head's tilt (+ = snout down); jaw: how far open; hn, hf: near and far hand (x, y, angle);
# tn, tf: near and far toes (x, y, heel lift); hack: how high the hackles stand; ear: pinned back; tail: its angle
def pose(**k):
    p = dict(hip=(52, 53), sho=(64, 36), head=(81, 34), ha=12, jaw=8, hn=(77, 63, 80), hf=(72, 60, 85), tn=(58, 84, 0), tf=(45, 84, 0),
             hack=1.0, ear=0, tail=200, eye=1, arc=0)
    p.update(k); return p


def mix(a, b, t):
    return {k: tuple(x + (y - x) * t for x, y in zip(a[k], b[k])) if isinstance(a[k], tuple) else a[k] + (b[k] - a[k]) * t for k in a}


def draw(p):
    r = Rig(); hip, sho, hd = p['hip'], p['sho'], p['head']
    dx, dy = sho[0] - hip[0], sho[1] - hip[1]; ln = math.hypot(dx, dy); ux, uy = dx / ln, dy / ln; bx, by = uy, -ux   # b: towards the back
    if by > 0 and abs(ux) > 0.2: bx, by = -bx, -by
    at = lambda t, o: (hip[0] + dx * t + bx * o, hip[1] + dy * t + by * o)
    hp = lambda x, y: rot((hd[0] + x, hd[1] + y), p['ha'], hd)

    def spikes(pts, base, size, lean):
        """Tufts of fur along pts; lean: the way they point."""
        out = []
        for i, (x, y) in enumerate(pts):
            z = size * (1.0 if i % 2 else 0.68) * (1 + 0.18 * math.sin(i * 2.4)); a = math.radians(lean[i] if isinstance(lean, list) else lean)
            nx, ny = -math.sin(a) * base / 2, math.cos(a) * base / 2
            out.append([(x + nx, y + ny), (x + math.cos(a) * z, y + math.sin(a) * z), (x - nx, y - ny)])
        return out

    def leg(root, toe, lum, wd):
        x, y, lift = toe; hock = rot((x - 5.5, y - 11), lift, (x, y)); knee, hock = ik(root, hock, 15, 14, -1)
        g = math.degrees(math.atan2(hock[1] - knee[1], hock[0] - knee[0]))
        r.part([('limb', [root, knee, hock], [wd + 5, wd - 3, 4.2]), ('limb', [hock, (x - 1, y - 1.6)], [4.6, 4.0]),
                ('limb', [(x - 2, y - 1.4), (x + 4.5, y - 1.0)], [3.8, 3.0])]
               + spikes([((knee[0] + hock[0]) / 2 - 1, (knee[1] + hock[1]) / 2), hock], 3.5, 5.5, g + 55 if g < 100 else g + 40)
               + spikes([((root[0] * 2 + knee[0]) / 3 - wd * 0.35, (root[1] * 2 + knee[1]) / 3 + 2), ((root[0] + knee[0]) / 2 - wd * 0.2, (root[1] + knee[1]) / 2 + 3)], 4.5, 5.5, 125), lum, 4.5, 1.0, (root, wd * 0.95))
        for k in (0, 2, 4): r.dot((x + 3 + k * 0.9, y - 0.4 - (k == 4) * 0.4), 't' if lum > -0.1 else 's')

    def arm(root, hand, lum, wd):
        x, y, a = hand; elb, wr = ik(root, (x, y), 15.5, 17.5, 1)
        g = math.degrees(math.atan2(wr[1] - elb[1], wr[0] - elb[0]))
        r.part([('limb', [root, elb, wr], [wd + 3, wd - 3, 4.6]), ('limb', [((elb[0] * 3 + wr[0]) / 4, (elb[1] * 3 + wr[1]) / 4), wr], [wd - 1.5, 4.4]), (wr, 3.2, 3.0)]
               + spikes([elb, ((elb[0] * 2 + wr[0]) / 3, (elb[1] * 2 + wr[1]) / 3), ((elb[0] + wr[0] * 2) / 3, (elb[1] + wr[1] * 2) / 3)], 4, 7, g + 145), lum, 4.5, 1.0, (root, wd * 1.05))
        for f, l in ((-40, 5.4), (-12, 7.2), (14, 7.0), (44, 5.4)):              # four long fingers and their claws
            b = rot((wr[0] + 2.2, wr[1]), a + f, wr); m = rot((wr[0] + l, wr[1]), a + f, wr); e = rot((wr[0] + l + 4.2, wr[1]), a + f * 0.45, wr)
            r.part([('limb', [b, m], [2.6, 2.0])], lum + 0.02, 2)
            if lum > -0.1: r.dot(rot((wr[0] + l + 1.2, wr[1]), a + f * 0.8, wr), 't', e); r.dot(e, 'w')
            else: r.dot(e, 't')

    ta = p['tail']; q0 = at(-0.18, 2); pts = [q0]
    for i in range(1, 6): g = math.radians(ta - 7 * i); pts.append((pts[-1][0] + 5 * math.cos(g), pts[-1][1] + 5 * math.sin(g)))
    r.part([('limb', pts, [4.5, 6, 7.5, 7, 5, 1.2])] + spikes(pts[1:5], 5, 8, [ta + 8 - 7 * i for i in range(4)]) + spikes(pts[1:4], 5, 7.5, [ta - 34 - 7 * i for i in range(3)]), -0.08, 4)
    arm((sho[0] + 1.5, sho[1] + 2), p['hf'], -0.16, 8); leg((hip[0] - 1.5, hip[1] + 0.5), p['tf'], -0.16, 10)
    # the trunk: a high hump, a deep chest and a starved waist
    torso = spline([at(-0.30, 1), at(-0.12, 7.5), at(0.30, 7.6), at(0.68, 11.5), at(1.0, 12.8), at(1.26, 8), at(1.36, 0), at(1.12, -9), at(0.72, -9.5), at(0.36, -5.0), at(0.02, -6.5), at(-0.22, -5)])
    lean = math.degrees(math.atan2(by * 0.95 - uy * 0.45, bx * 0.95 - ux * 0.45)); hk = p['hack']
    ts = [-0.05, 0.12, 0.28, 0.44, 0.60, 0.76, 0.90, 1.04, 1.16]
    hum = [6, 6.4, 6.6, 8, 9.8, 11, 11.6, 11, 9]
    r.part([torso] + [s for i, t in enumerate(ts) for s in spikes([at(t, hum[i])], 5.5, (5 + 7 * min(1, max(0, t))) * hk * (1.0 if i % 2 else 0.75), lean)], 0.0, 8)
    for i, t in enumerate((0.52, 0.66, 0.80)):                                    # ribs
        a, b, c = at(t, -8.6 + i * 0.1), at(t + 0.06, -4), at(t + 0.03, 1)
        r.part([('limb', [a, b, c], [1.0, 1.1, 0.6])], -0.12, 1.5, 0.1)
    leg(hip, p['tn'], 0.0, 12)
    # neck and mane
    nk = ((sho[0] + bx * 3 + hd[0]) / 2, (sho[1] + by * 3 + hd[1]) / 2)
    na = math.degrees(math.atan2(sho[1] - hd[1], sho[0] - hd[0]))
    back = [hp(-3, -6), hp(-7, -3), (nk[0] + bx * 6, nk[1] + by * 6), at(1.12, 9)]
    under = [hp(-4, 6), hp(-7, 4), (nk[0] - bx * 6, nk[1] - by * 6)]
    r.part([('limb', [at(1.04, 2), nk, hp(-3, 0)], [21, 16, 13])] + spikes(back, 6.5, 12 * hk, na + 22) + spikes([hp(-5, -5), (nk[0] + bx * 7 + 2, nk[1] + by * 7 - 1)], 5, 8 * hk, na + 40) + spikes(under, 5.5, 9, na - 28), 0.02, 7)
    arm(sho, p['hn'], 0.03, 10)
    # the mane over neck and shoulders: rows of tufts, each lying over the one behind it
    a0, a1 = at(0.80, 2.5), hp(-4.5, 0.5); mx, my = a1[0] - a0[0], a1[1] - a0[1]; ml = math.hypot(mx, my) or 1; px, py = my / ml, -mx / ml
    if px * bx + py * by < 0: px, py = -px, -py
    side = 1 if px * math.sin(math.radians(na)) - py * math.cos(math.radians(na)) < 0 else -1
    rnd = np.random.RandomState(7); tufts = []                                      # the same tufts in every frame, or the fur would boil
    for i in range(30):
        f, o = (i + rnd.uniform(-1.5, 1.5)) / 29, rnd.uniform(-1, 1)
        o = -1 + 2 * ((i * 0.618) % 1) + 0.15 * o
        tufts.append((f, o, rnd.uniform(7, 13), rnd.uniform(4.5, 6.5), rnd.uniform(-14, 14), rnd.uniform(-0.05, 0.07)))
    for f, o, z, base, da, dl in tufts:
        w = 11.5 - 4.5 * f
        r.part(spikes([(a0[0] + mx * f + px * w * o, a0[1] + my * f + py * w * o)], base, z * 1.45 * (0.8 + 0.2 * hk), na + side * o * 36 + da), 0.03 + dl + 0.10 * o, 2.8, 0.95, edge=0.26)
    # head
    ear = p['ear']; e = lambda pts, c: [rot(q, -ear, c) for q in pts]; hp2 = lambda pts: [hp(*q) for q in pts]
    r.part([hp2(e([(-1, -5), (-1.5, -17), (5, -6)], (1, -5)))], -0.14, 3)
    j = p['jaw']; jw = lambda x, y: hp(*rot((x, y), j, (3.5, 2.5)))
    if j > 4: r.part([[hp(3, 1), hp(16.5, 2.4), jw(14.5, 3.6), jw(4, 4.5)]], -0.30, 9, 0)
    r.part([[jw(1, 1.5), jw(8, 3.2), jw(15.5, 3.0), jw(17, 3.9), jw(15, 5.6), jw(8, 7.2), jw(1, 7.4), hp(-3, 4)]], -0.04, 3.0)
    r.part([(hd, 8.2, 7.2), hp2([(1, -6.8), (7, -5.6), (10.5, -3.6), (17.5, -2.6), (20.3, -0.8), (20, 1.6), (17, 2.9), (8, 3.2), (2, 4.6)])]
           + spikes([hp(-5, 4.5), hp(-3, 6), hp(0.5, 5.6)], 4.5, 7, p['ha'] + 118), 0.05, 4.5)
    r.part([hp2(e([(-7, -3.5), (-9.5, -17.5), (-0.5, -6.5)], (-3, -5)))], 0.04, 3)
    r.dot(hp2(e([(-5.2, -7)], (-3, -5)))[0], 'm', hp2(e([(-7.6, -13)], (-3, -5)))[0])           # inside of the ear
    if j > 4:                                                                  # gullet, tongue
        for x in range(6, 16):
            a, b = hp(x, 3.4), jw(x, 2.9); n = int(math.hypot(a[0] - b[0], a[1] - b[1]) + 1)
            for i in range(1, n): r.dot((a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n), 'r' if i >= n - max(1, n // 4) and x < 14 else 'm')
    for x, l in ((18.3, 2.4), (16.2, 4.2 if j > 4 else 3), (13.6, 2), (11.2, 2.6), (8.8, 1.6)): r.dot(hp(x, 2.9), 'w', hp(x - 0.5, 2.9 + l - 1))
    if j > 4:
        for x, l in ((16, 2), (14.2, 3.6), (11.8, 1.8), (9.2, 1.8)): r.dot(jw(x, 3.0), 'w', jw(x, 3.0 - l + 1))
    for q in ((19.8, -1.2), (20.2, -0.2), (19.2, -0.4), (19.0, -1.4)): r.dot(hp(*q), 'K')
    for x in (12, 14, 16): r.dot(hp(x, -1.2 + (x % 4) * 0.2), 'K')                           # the snarl's folds
    for q in ((2.5, -4.6), (4, -4.3), (5.5, -3.8), (7, -3.1), (8.4, -2.4)): r.dot(hp(*q), 'K')      # a heavy brow
    ey = p['eye']
    if ey > 0.5:
        for q in ((3.0, -2.2), (7.9, -0.9), (5.2, -0.6), (4.0, -0.8)): r.dot(hp(*q), 'g')
        for q in ((4.2, -2.6), (5.2, -2.3), (6.2, -1.9), (7.0, -1.4), (5.6, -1.4)): r.dot(hp(*q), 'e')
        r.dot(hp(5.4, -2.0), 'E'); r.dot(hp(6.3, -1.7), 'E')
    elif ey > 0.1: r.dot(hp(5, -2), 'g'); r.dot(hp(6, -1.7), 'g')
    if p['arc']:                                                             # three claws through the air
        for o, a0 in ((0, -62), (5, -50), (10, -36)):
            for i in range(70):
                f = i / 69; g = math.radians(a0 + (66 - a0) * f)
                q = (sho[0] + 2 + (46 - o) * math.cos(g), sho[1] + 3 + (46 - o) * math.sin(g))
                if q[0] < hd[0] + 21 and q[1] < hd[1] + 11: continue
                r.dot(q, 'w' if f > 0.6 else 's' if f > 0.3 else 't')
                if f > 0.5: r.dot((q[0] - 1, q[1]), 's')
    return r.image()


IDLE = pose()
SINK = pose(hip=(50, 58), sho=(64, 45), head=(80, 48), ha=30, jaw=6, hn=(82, 74, 80), hf=(74, 74, 85), hack=0.8, ear=30, tail=165)
RISE = pose(hip=(51, 52), sho=(60, 32), head=(73, 22), ha=-15, jaw=14, hn=(76, 56, 60), hf=(66, 56, 100), hack=1.15)
HOWL = pose(hip=(53, 51), sho=(55, 29), head=(62, 13), ha=-66, jaw=30, hn=(76, 46, 20), hf=(38, 50, 140), hack=1.35, ear=35, tail=215)
HOWL2 = mix(HOWL, pose(hip=(53, 51), sho=(54, 28), head=(60, 12), ha=-71, jaw=36, hn=(78, 44, 12), hf=(36, 48, 148), hack=1.5, ear=42, tail=222), 1)


def run(k):
    hip, sho, head, hn, hf, tn, tf = [
        ((42, 55), (66, 52), (87, 50), (57, 75, 110), (52, 73, 120), (62, 78, -10), (57, 76, 0)),
        ((40, 56), (66, 49), (87, 46), (82, 68, 40), (76, 66, 50), (54, 84, 0), (49, 84, 0)),
        ((41, 54), (69, 47), (90, 45), (96, 62, 15), (91, 65, 20), (40, 84, 25), (35, 84, 30)),
        ((40, 50), (70, 47), (91, 47), (101, 66, 20), (97, 70, 25), (17, 76, 75), (13, 71, 80)),
        ((41, 49), (69, 50), (90, 52), (92, 81, 40), (98, 77, 35), (19, 68, 95), (24, 64, 95)),
        ((43, 49), (69, 53), (90, 55), (75, 81, 60), (83, 81, 50), (32, 68, 70), (37, 67, 65)),
        ((45, 51), (69, 54), (90, 55), (59, 81, 95), (67, 81, 80), (48, 73, 30), (53, 73, 25)),
        ((44, 53), (67, 53), (88, 52), (53, 78, 115), (57, 80, 110), (59, 77, 0), (63, 77, -5))][k]
    return pose(hip=hip, sho=sho, head=head, hn=hn, hf=hf, tn=tn, tf=tf, ha=8 - 5 * math.sin(k * math.pi / 4), jaw=(16, 20, 26, 28, 24, 18, 14, 14)[k],
                hack=1.15, ear=38, tail=178 + 16 * math.sin(k * math.pi / 4 + 1))


def walk(k):
    t = k / 6; s = math.sin(2 * math.pi * t)

    def toe(u):
        u %= 1.0
        if u < 0.6: return (66 - 26 * u / 0.6, 84, 22 * max(0, u - 0.35) / 0.25)
        v = (u - 0.6) / 0.4; return (40 + 26 * v, 84 - 8 * math.sin(math.pi * v), 40 * (1 - v))
    tn, tf = toe(t), toe(t + 0.5)
    return pose(hip=(52, 53 - 1.5 * abs(s)), sho=(66 + s, 36 - 1.5 * abs(s)), head=(83 + s, 33 - abs(s)), ha=8 + 4 * s, jaw=20 + 6 * s, tn=tn, tf=tf,
                hn=(92 + 3 * s, 50 + 5 * s, 5 + 10 * s), hf=(89 - 3 * s, 42 - 5 * s, -5 - 10 * s), hack=1.2, ear=22, tail=196 + 10 * s)


PROWL = 20                              # frames, 2 px of ground each: game.c's WERE_STEP


def prowl(k):
    """The stalk: head low and swinging a little, the weight sinking onto each foot, hands hanging and going against the legs."""
    t = k / PROWL; c = 2 * math.pi * t; s, dip = math.sin(c), math.cos(2 * c - 0.7)      # dip: down just after a foot lands, twice a round

    def toe(u):
        u %= 1.0
        if u < 0.6: return (65 - 40 * u, 84, 26 * max(0, u - 0.38) / 0.22)               # on the ground: back as fast as it goes forward
        v = (u - 0.6) / 0.4; e = v * v * (3 - 2 * v)
        return (41 + 24 * e, 84 - 9 * math.sin(math.pi * v ** 0.8), 50 * (1 - v) ** 1.3 - 8 * math.sin(math.pi * v) * v)
    tn, tf = toe(t), toe(t + 0.5)
    return pose(hip=(50, 55.5 + 1.3 * dip), sho=(65.5 + 0.8 * s, 41.5 + 1.8 * dip), head=(84 + 0.8 * s, 43 + 2.0 * math.cos(2 * c - 1.5) + 1.2 * s),
                ha=15 + 4 * math.sin(c - 0.6), jaw=9 + 3 * math.sin(c + 1), tn=tn, tf=tf,
                hn=(76 - 8.5 * s, 68 + 1.2 * dip - 2.5 * abs(s), 78 - 16 * s), hf=(75 + 8.5 * s, 66 + 1.2 * dip - 2.5 * abs(s), 78 + 16 * s),
                hack=1.0 + 0.08 * dip, ear=12 + 6 * math.sin(c + 0.8), tail=192 + 9 * math.sin(c - 1))


STAND = dict(tn=(60, 84, 0), tf=(44, 84, 0))
LOW = pose(hip=(50, 57), sho=(66, 51), head=(83, 65), ha=34, jaw=5, hn=(74, 80, 60), hf=(68, 79, 70), hack=0.85, ear=4, tail=186, **STAND)
LOW2 = pose(hip=(50, 57), sho=(66.5, 51.5), head=(86, 66.5), ha=27, jaw=9, hn=(74, 80, 60), hf=(68, 79, 70), hack=0.9, ear=-4, tail=180, **STAND)
AIR = pose(hip=(51, 52), sho=(60, 33), head=(76, 25), ha=-20, jaw=5, hn=(74, 62, 82), hf=(68, 60, 88), hack=1.1, ear=-6, tail=206, **STAND)
AIR2 = pose(hip=(51, 52), sho=(60, 32.4), head=(77, 23), ha=-28, jaw=9, hn=(74, 61, 80), hf=(68, 59, 86), hack=1.2, ear=8, tail=211, **STAND)
TURN = pose(hip=(56, 55), sho=(60, 38), head=(68, 42), ha=38, jaw=6, hn=(66, 68, 88), hf=(62, 67, 95), hack=1.05, ear=20, tail=222, tn=(62, 84, 0), tf=(54, 84, 6))
FEET = dict(tn=(64, 84, 0), tf=(42, 84, 10))
WIND1 = pose(hip=(51, 54), sho=(60, 35), head=(76, 32), ha=6, jaw=16, hn=(54, 18, -115), hf=(84, 50, 10), hack=1.3, ear=30, tn=(62, 84, 0), tf=(42, 84, 8))
WIND2 = pose(hip=(50, 54), sho=(57, 33), head=(72, 29), ha=0, jaw=28, hn=(43, 8, -130), hf=(82, 44, 0), hack=1.45, ear=36, tn=(62, 84, 0), tf=(42, 84, 10))
SLASH = pose(hip=(55, 55), sho=(72, 40), head=(90, 37), ha=10, jaw=36, hn=(101, 53, 35), hf=(66, 62, 120), hack=1.2, ear=42, arc=1, tail=180, **FEET)
FOLLOW = pose(hip=(56, 56), sho=(74, 44), head=(92, 46), ha=22, jaw=24, hn=(90, 72, 80), hf=(68, 60, 125), hack=1.1, ear=38, tail=175, **FEET)
HURT = pose(hip=(50, 55), sho=(54, 36), head=(62, 25), ha=-30, jaw=34, hn=(80, 34, -30), hf=(74, 24, -50), hack=1.5, ear=45, tail=150, tn=(62, 84, 0), tf=(42, 84, 0))
HURT2 = pose(hip=(49, 57), sho=(56, 40), head=(70, 36), ha=14, jaw=24, hn=(70, 44, 150), hf=(66, 48, 140), hack=1.3, ear=45, tail=160, tn=(61, 84, 0), tf=(42, 84, 0))
D1 = pose(hip=(50, 60), sho=(54, 40), head=(60, 25), ha=-60, jaw=36, hn=(74, 48, 40), hf=(40, 58, 130), hack=1.4, ear=45, tail=165, tn=(62, 84, 0), tf=(40, 84, 30))
D2 = pose(hip=(47, 68), sho=(57, 48), head=(71, 41), ha=-12, jaw=22, hn=(68, 58, 160), hf=(74, 70, 80), hack=1.0, ear=40, tail=170, tn=(56, 84, 0), tf=(34, 84, 70))
D3 = pose(hip=(45, 70), sho=(63, 55), head=(80, 56), ha=24, jaw=18, hn=(84, 80, 30), hf=(78, 80, 40), hack=0.8, ear=30, tail=172, tn=(48, 84, 40), tf=(28, 84, 80))
D4 = pose(hip=(43, 73), sho=(67, 67), head=(86, 71), ha=26, jaw=16, hn=(97, 82, 5), hf=(90, 82, 10), hack=0.65, ear=20, tail=176, tn=(30, 83, 80), tf=(22, 83, 85))
D5 = pose(hip=(42, 76), sho=(67, 74), head=(87, 77), ha=10, jaw=12, hn=(100, 82, 4), hf=(94, 82, 8), hack=0.55, ear=10, tail=172, tn=(24, 83, 85), tf=(18, 83, 88))
D6 = dict(D5, eye=0.0, jaw=9, hack=0.45)
D5 = dict(D5, eye=0.3)
SETS = {
    'idle': [IDLE, mix(IDLE, pose(sho=(64, 34.6), head=(81, 32.5), ha=10, hn=(77.5, 62, 76), hf=(72, 59, 82), hack=1.1), 1),
             pose(sho=(64, 34), head=(81.5, 32), ha=9, jaw=12, hn=(78, 61, 72), hf=(72.5, 58, 80), hack=1.18, tail=204),
             pose(sho=(64, 35), head=(81, 33), ha=11, jaw=10, hn=(77.5, 62.5, 78), hf=(72, 59.5, 84), hack=1.08, tail=202)],
    'howl': [mix(IDLE, SINK, 0.5), SINK, mix(SINK, RISE, 0.6), RISE, mix(RISE, HOWL, 0.65), HOWL, HOWL2],
    'run': [run(k) for k in range(8)], 'walk': [walk(k) for k in range(6)], 'prowl': [prowl(k) for k in range(PROWL)],
    'sniff': [mix(pose(**STAND), LOW, 0.55), LOW, LOW2, mix(LOW, AIR, 0.55), AIR, AIR2], 'turn': [TURN],
    'claw': [WIND1, WIND2, SLASH, FOLLOW, mix(FOLLOW, IDLE, 0.45), mix(FOLLOW, IDLE, 0.8)],
    'hurt': [HURT, HURT2], 'die': [HURT, D1, D2, D3, D4, D5, D6],
}

if __name__ == '__main__':
    rows = []
    for name in ('idle', 'prowl', 'sniff', 'turn'):          # game.c's WERE_EYE
        eyes = [rot((p['head'][0] + 5.8, p['head'][1] - 1.9), p['ha'], p['head']) for p in SETS[name]]
        print(name, ', '.join('{%d, %d}' % (round(x), round(y + YO)) for x, y in eyes))
    with ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as ex: done = iter(list(ex.map(draw, [p for ps in SETS.values() for p in ps])))
    for name, ps in SETS.items():
        f = [next(done) for _ in ps]
        if name == 'claw': Image.fromarray(f[1]).crop((55, YO + 4, 103, YO + 50)).save(os.path.join(PNG, 'libahunt.png'))
        a = np.concatenate(f, 1); rows.append(a)
        Image.fromarray(a).save(os.path.join(PNG, 'were_%s.png' % name)); print('were_%s.png' % name, len(f), W, H)
    if len(sys.argv) > 1:
        pv = Image.new('RGBA', (W * PROWL, H * len(rows)), (31, 32, 48, 255))
        for i, a in enumerate(rows): im = Image.fromarray(a); pv.paste(im, (0, i * H), im)
        pv.resize((pv.width * 2, pv.height * 2), Image.NEAREST).save(sys.argv[1])
