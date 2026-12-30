#!/usr/bin/env python3
"""Not in use since Dec 30: these pictures come from art/scripts/wild.py now, and running this would put the old ones back.
Game in the woods (Silver, Dec 18): white winter hares and one wolf with burning eyes.
Shapes are built from ellipses and lines, then outlined, all in the game's base palette so they
cost no new colours (the eyes' ember red/yellow are base colours too).
Writes art/png/hare_sit.png (2 frames), hare_hop.png (4), hare_dead.png (1),
wolf_trot.png (4), wolf_stand.png (2), wolf_bite.png (2), wolf_dead.png (1). All face right; anchor = bottom middle."""
import math
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
PAL = {'K': '#0b1020', 'B2': '#1d2a4f', 'B1': '#3b4f80', 'L': '#8a88b4', 'I': '#7d9ac4', 'S': '#c3d4ea',
       'W': '#f4f8fd', 'O': '#eba06a', 'R': '#d9573a', 'Y': '#f2c46a', 'M': '#4a2f22',
       # the wolf's greys (Silver: grey, not blue)
       'D2': '#38383c', 'D1': '#67666a', 'DL': '#a19f9c'}


class G:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.c = np.full((h, w), '', object)

    def put(self, x, y, col):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h:
            self.c[y, x] = col

    def ell(self, cx, cy, rx, ry, col, shade=None):
        for y in range(self.h):
            for x in range(self.w):
                d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
                if d <= 1.0:
                    self.c[y, x] = shade(x, y) if shade else col

    def line(self, x0, y0, x1, y1, col, wid=1):
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(n + 1):
            t = i / n
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            for k in range(wid):
                self.put(x, y + k, col)

    def outline(self):
        m = self.c != ''
        out = self.c.copy()
        for y in range(self.h):
            for x in range(self.w):
                if m[y, x]:
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    if 0 <= x + dx < self.w and 0 <= y + dy < self.h and m[y + dy, x + dx]:
                        out[y, x] = 'K'
                        break
        self.c = out

    def rgba(self):
        a = np.zeros((self.h, self.w, 4), np.uint8)
        for y in range(self.h):
            for x in range(self.w):
                if self.c[y, x]:
                    h = PAL[self.c[y, x]]
                    a[y, x] = [int(h[i:i + 2], 16) for i in (1, 3, 5)] + [255]
        return a


# ------------------------------------------------------------------ hare (18 x 14)
HW, HH = 18, 14


def hare(stretch=0.0, lift=0, ears=0.0, legs='sit', dead=False):
    g = G(HW, HH)
    by = 9 - lift
    if dead:                                    # on its side in the snow
        g.ell(8, 10.5, 6.5, 2.2, 'W', lambda x, y: 'S' if y >= 11 else 'W')
        g.ell(14, 10, 2.6, 2, 'W')
        g.line(15, 9, 17, 7, 'W', 1); g.put(17, 7, 'K')
        g.put(1.5, 10, 'W')
        g.line(4, 12, 1, 13, 'S'); g.line(11, 12, 13, 13, 'S')
        g.outline()
        g.put(14, 9, 'K')                       # closed eye
        return g
    rx, ry = 5.5 + stretch * 1.6, 3.0 - stretch * 0.6
    g.ell(8, by, rx, ry, 'W', lambda x, y: 'S' if y >= by + ry * 0.45 else 'W')
    hx, hy = 13 + stretch * 1.5, by - 3 + stretch * 1.2
    g.ell(hx, hy, 2.8, 2.3, 'W')
    EARS = [(hx - 1.5, -118 + ears * 50), (hx + 0.8, -84 + ears * 40)]   # spread; laid back in the air
    for x0, deg in EARS:
        a = math.radians(deg)
        g.line(x0, hy - 1.5, x0 + math.cos(a) * 5, hy - 1.5 + math.sin(a) * 5, 'W')
    g.put(8 - rx - 0.2, by - 1, 'W')            # tail puff
    if legs == 'sit':
        g.line(10.5, by + 2, 11.5, by + 4, 'W'); g.line(4, by + 3, 7, by + 4, 'S')
    elif legs == 'push':
        g.line(4, by + 2, 1, by + 4, 'S'); g.line(12, by + 1, 14, by + 3, 'W')
    elif legs == 'air':
        g.line(3, by + 1, 0, by + 2, 'S'); g.line(13, by + 1, 16, by + 2, 'W')
    elif legs == 'land':
        g.line(12, by + 2, 13, by + 4, 'W'); g.line(5, by + 2, 3, by + 3, 'S')
    g.outline()
    g.put(hx + 0.8, hy - 0.4, 'K'); g.put(hx + 0.8, hy + 0.6, 'B2')   # eye
    g.put(hx + 2.6, hy + 0.6, 'O')               # nose
    for x0, deg in EARS:                         # black ear tips
        a = math.radians(deg)
        g.put(x0 + math.cos(a) * 5, hy - 1.5 + math.sin(a) * 5, 'K')
    return g


# ------------------------------------------------------------------ wolf (44 x 26)
# Silver (Dec 18): bigger and meaner. Dark coat with raised hackles along the back, head held low,
# lips drawn back over white fangs, ember eyes. EYE gives the eye pixels per pose for game.c.
WW, WH = 44, 26
EYE = {}


def wolf(phase=None, pose='trot', dead=False, eye='Y'):
    g = G(WW, WH)
    if dead:
        g.ell(19, 22.5, 14, 2.8, 'D1', lambda x, y: 'DL' if y >= 23 else ('D2' if y <= 20 else 'D1'))
        g.ell(35, 22, 5, 2.8, 'D1')
        g.line(39, 22, 43, 23, 'D1', 2)
        g.line(5, 22, 0, 24, 'D2', 2)
        for lx in (12, 16, 25, 29):
            g.line(lx, 24.5, lx + 3, 25, 'D1')
        g.outline()
        g.put(37, 21, 'K')
        g.line(39, 23, 42, 23, 'K')
        return g
    top = 9
    low = {'trot': 1, 'stand': 4, 'bite': 2}[pose]
    lunge = 1 if pose == 'bite' else 0
    body = lambda x, y: 'D2' if y <= top + 1 else ('DL' if y >= top + 6 else 'D1')
    g.ell(19 + lunge * 0.3, top + 4.5, 13.5, 5.4, 'D1', body)                  # body
    for k, hx0 in enumerate(range(9, 29, 3)):                                    # hackles: a ragged ridge
        h = 2 + (k % 2) + (1 if 13 < hx0 < 24 else 0)
        g.line(hx0, top - 0.5, hx0 + 1, top - 0.5 - h, 'D2')
    hx, hy = 33 + lunge, top - 1 + low
    g.ell(hx, hy + 1.5, 5.2, 4, 'D1', lambda x, y: 'D2' if y <= hy else 'D1')   # head
    g.line(hx - 5, hy + 3, hx - 2, top + 4, 'D2', 3)                             # thick neck
    sn = hx + 3                                                                  # snout
    if pose == 'bite':                                                           # snout up, jaw dropped wide
        g.line(sn, hy + 1.5, sn + 6, hy + 0.5, 'D1', 2)
        g.line(sn, hy + 5, sn + 5, hy + 8, 'D1', 2)
    else:
        g.line(sn, hy + 1.5, sn + 7, hy + 2.5, 'D1', 2)
    if pose == 'bite':
        pass
    else:
        g.line(sn, hy + 3.5, sn + 6, hy + 4, 'D1', 1)
    for ex0 in (hx - 3.2, hx + 0.8):                                             # ears laid back, pointed
        for r in range(6):
            half = 1.7 - r * 0.32
            for x in range(int(math.floor(ex0 - half - r * 0.5 + 0.5)), int(math.floor(ex0 + half - r * 0.5 + 0.5)) + 1):
                g.put(x, hy - 1.5 - r, 'D2' if r < 4 else 'D1')
    g.line(6, top + 1, 1, top + 9, 'D2', 3); g.put(0.6, top + 11, 'DL')          # bushy tail, down
    ph = phase or 0.0
    for k, lx in enumerate((11, 15, 25 + lunge, 29 + lunge)):
        if phase is not None:
            a = ph * 2 * math.pi + (0 if k in (0, 3) else math.pi)
            sw, lift = math.sin(a) * 2.8, max(0, math.cos(a)) * 1.6
        else:
            sw, lift = ((-2, -1, 2, 3)[k] if pose == 'bite' else (0, 0, 1, 1)[k]), 0
        col = 'D2' if k in (0, 2) else 'D1'
        for w in range(2):
            g.line(lx + w, top + 8, lx + w + sw, WH - 2 - lift, col, 1)
        g.put(lx + 2 + sw, WH - 2 - lift, col)
    g.outline()
    # face: ember eyes under a heavy brow, lips back, fangs
    ex, ey = int(round(hx + 1.8)), int(round(hy + 0.5))
    EYE[pose] = (ex, ey)
    g.line(ex - 2, ey - 1, ex + 2, ey - 2, 'K')                                 # brow
    g.put(ex, ey, eye); g.put(ex + 1, ey, eye); g.put(ex, ey + 1, 'R')
    g.put(sn + (6.5 if pose == 'bite' else 7.5), hy + (0 if pose == 'bite' else 2), 'K')                    # nose
    if pose == 'bite':
        for k in range(4):                                                       # open red maw
            g.line(sn + 1 + k, hy + 3, sn + 1 + k, hy + 4 + k * 0.7, 'R')
        for fx, fy in ((sn + 2, hy + 3), (sn + 4, hy + 3), (sn + 2, hy + 5), (sn + 4, hy + 6)):
            g.put(fx, fy, 'W')
    else:
        g.line(sn + 1, hy + 3, sn + 6, hy + 3.5, 'K')
        for fx in (sn + 2, sn + 4):
            g.put(fx, hy + 3.5, 'W'); g.put(fx, hy + 4.5 if fx == sn + 2 else hy + 4, 'W')
    return g


# ------------------------------------------------------------------ dead fox (40 x 24)
# Silver (Dec 18): the fox can be shot too. Same cell and anchor (20, 22) as the trotting fox of
# art/scripts/ideas_extra.py; it lies on its side, legs out, tail stretched behind.
def dead_fox():
    g = G(40, 24)
    g.line(9, 20, 1, 21.5, 'O', 3)                                              # tail, flat
    g.ell(1.5, 21.5, 1.6, 1.3, 'W')                                             # white tip
    g.ell(18, 19.5, 10, 2.7, 'O', lambda x, y: 'W' if y >= 21 else ('R' if y <= 17.5 else 'O'))
    g.ell(30, 20, 3.6, 2.4, 'O')                                                # head
    g.line(33, 21, 37, 21.6, 'O', 2)                                            # snout
    g.line(29, 18.2, 27, 16.5, 'O', 1)                                          # ear
    for lx in (13, 16, 22, 25):                                                 # stiff legs
        g.line(lx, 21.5, lx + 3, 22.6, 'K')
    g.outline()
    g.put(30, 19, 'K'); g.put(38, 21.5, 'K')                                    # shut eye, nose
    return g


def strip(frames, name):
    a = np.concatenate([f.rgba() for f in frames], axis=1)
    Image.fromarray(a).save(os.path.join(PNG, name))
    print(name, a.shape[1], 'x', a.shape[0])
    return a


if __name__ == '__main__':
    strip([hare(), hare(ears=0.15)], 'hare_sit.png')
    strip([hare(0.2, 0, 0.2, 'push'), hare(1.0, 3, 0.8, 'air'), hare(0.8, 2, 0.6, 'air'), hare(0.1, 0, 0.3, 'land')], 'hare_hop.png')
    strip([hare(dead=True)], 'hare_dead.png')
    strip([wolf(k / 4) for k in range(4)], 'wolf_trot.png')
    strip([wolf(None, 'stand', eye='Y'), wolf(None, 'stand', eye='O')], 'wolf_stand.png')
    strip([wolf(None, 'bite'), wolf(None, 'stand')], 'wolf_bite.png')
    strip([wolf(dead=True)], 'wolf_dead.png')
    strip([dead_fox()], 'fox_dead.png')
    print('wolf eyes (x, row) per pose:', EYE)
    # preview
    tiles = [np.array(Image.open(os.path.join(PNG, n))) for n in
             ('hare_sit.png', 'hare_hop.png', 'hare_dead.png', 'wolf_trot.png', 'wolf_stand.png', 'wolf_bite.png', 'wolf_dead.png')]
    W = max(t.shape[1] for t in tiles)
    H = sum(t.shape[0] + 2 for t in tiles)
    bg = np.zeros((H, W, 4), np.uint8); bg[..., :3] = (225, 232, 245); bg[..., 3] = 255
    y = 0
    pv = Image.fromarray(bg)
    for t in tiles:
        im = Image.fromarray(t)
        pv.paste(im, (0, y), im)
        y += t.shape[0] + 2
    pv.resize((W * 6, H * 6), Image.NEAREST).save('/tmp/hunt_preview.png')
