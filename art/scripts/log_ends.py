#!/usr/bin/env python3
"""Log ends for the woodshed's stack (Silver, Dec 21: stacked with the cut ends out, looking
natural and like wood). art/png/log_ends.png: 16 frames of 9x9, by tree kind (spruce, birch,
pine, maple: the game's TR_ order) x shape (big round, smaller round, a split half, a split
quarter). Each end: bark round the edge in its tree's colours, pale sapwood, darker heartwood,
growth rings, a drying crack from the pith, light from the top left. Colours snap to the
game's palette as it is (src/assets.c), so it does not grow.
Run: python3 art/scripts/log_ends.py (then art/export.py)."""
import math
import os
import random
import re

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')
N = 9
KINDS = {   # bark dark, bark light, sapwood, heartwood, bark flecks
    'spruce': ((52, 34, 26), (104, 70, 48), (236, 206, 150), (214, 170, 110), None),
    'birch': ((150, 146, 140), (238, 236, 228), (240, 220, 178), (222, 192, 140), (34, 30, 30)),
    'pine': ((96, 40, 26), (172, 84, 48), (238, 192, 120), (204, 128, 66), None),
    'maple': ((70, 70, 74), (136, 134, 132), (240, 216, 172), (216, 184, 132), None),
}
ORDER = ['spruce', 'birch', 'pine', 'maple']


def palette():
    src = open(os.path.join(ROOT, 'src', 'assets.c')).read()
    body = src[src.index('PALETTE_RGB'):]
    body = body[body.index('{') + 1:body.index('}')]
    pal = [int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{6})', body)]
    n = int(re.search(r'#define PAL_COLOURS (\d+)', open(os.path.join(ROOT, 'src', 'assets.h')).read()).group(1))
    return np.array([((v >> 16) & 255, (v >> 8) & 255, v & 255) for v in pal[:n]], float)


def end(kind, shape, rng):
    bd, bl, sap, heart, fleck = [np.array(c, float) if c else None for c in KINDS[kind]]
    out = np.zeros((N, N, 4))
    R = (4.4, 3.8, 5.6, 7.8)[shape]
    cx, cy = (4.0, 4.0) if shape < 2 else (4.0, 8.0) if shape == 2 else (0.0, 8.0)
    if shape == 1:
        cy = 4.6
    crack = rng.uniform(-math.pi, 0)
    ring_ph = rng.uniform(0, 6)
    for y in range(N):
        for x in range(N):
            dx, dy = x + 0.5 - (cx + 0.5), y + 0.5 - (cy + 0.5)
            r = math.hypot(dx, dy)
            if r > R or (shape >= 2 and dy > 0.1) or (shape == 3 and dx < -0.1):
                continue
            a = math.atan2(dy, dx)
            edge = R - r
            if edge < 1.0 or (edge < 1.7 and rng.random() < 0.35):     # bark, a little ragged
                c = bl if (dx + dy < 0) else bd
                if fleck is not None and rng.random() < 0.3:
                    c = fleck
            else:
                t = r / R
                c = heart + (sap - heart) * min(1, max(0, (t - 0.35) / 0.4))
                c = c * (0.92 + 0.08 * math.cos(r * 2.6 + ring_ph))      # growth rings
                if abs((a - crack + math.pi) % (2 * math.pi) - math.pi) < 0.22 and 0.4 < r < R - 1.2:
                    c = c * 0.55                                          # a drying crack
                if r < 0.8:
                    c = c * 0.8                                           # the pith
                if shape >= 2 and (dy > -1.0 or (shape == 3 and dx < 1.0)):
                    c = c * 0.86                                          # split face in shade
            light = 1.08 - 0.07 * (dx + dy) / max(R, 1)                   # light from the top left
            out[y, x, :3] = np.clip(c * light, 0, 255)
            out[y, x, 3] = 255
    return out


def main():
    pal = palette()
    rng = random.Random(21)
    frames = []
    for kind in ORDER:
        for shape in range(4):
            im = end(kind, shape, rng)
            rgb = im[..., :3].reshape(-1, 3)
            best = np.argmin(((rgb[:, None, :] - pal[None]) ** 2 * np.array([3, 4, 2])).sum(2), axis=1)
            q = np.zeros((N, N, 4), np.uint8)
            q[..., :3] = pal[best].reshape(N, N, 3).astype(np.uint8)
            q[..., 3] = im[..., 3].astype(np.uint8)
            frames.append(q)
    strip = np.concatenate(frames, axis=1)
    Image.fromarray(strip).save(os.path.join(ROOT, 'art', 'png', 'log_ends.png'))
    print('log_ends.png', strip.shape[1], 'x', strip.shape[0])


if __name__ == '__main__':
    main()
