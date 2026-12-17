#!/usr/bin/env python3
"""Roach (särg) and burbot (luts) as real catches (Silver, Dec 17). Their swim frames are the
picked graphics ideas (art/ideas/fish_roach.png, fish_burbot.png, drawn by ideas_extra.py).
From those this makes, in art/png:
  i_rr / i_rc / i_rs, i_lr / i_lc / i_ls   pack icons 22x14, head left: raw, cooked, smoked
  roach_flop.png, burbot_flop.png          4 frames flopping on the ice (anchor bottom centre)
Holding the fish reuses the perch / pike poses; the cellar piles reuse theirs too.
Run: python3 art/scripts/new_fish.py   (then art/export.py)
"""
import json
import os
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, '..')
PNG = os.path.join(ART, 'png')
IDEAS = os.path.join(ART, 'ideas')
sys.path.insert(0, ART)
import bunker   # noqa: E402

COOKED = [(0x4a, 0x2f, 0x22), (0xeb, 0xa0, 0x6a), (0xf2, 0xc4, 0x6a)]   # M, O, Y as in anim.py's cooked fish


def frames(idea, name):
    meta = json.load(open(os.path.join(IDEAS, idea + '.json')))['anims'][name]
    a = np.array(Image.open(os.path.join(IDEAS, idea + '.png')).convert('RGBA'))
    w, h = meta['w'], meta['h']
    return [a[meta['y']:meta['y'] + h, k * w:(k + 1) * w] for k in range(meta['n'])]


def trim(a):
    ys, xs = np.nonzero(a[..., 3] > 0)
    return a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


def squeeze(a, w):
    """Narrow a fish to w columns by dropping evenly spread columns (keeps it crisp)."""
    if a.shape[1] <= w:
        return a
    keep = np.round(np.linspace(0, a.shape[1] - 1, w)).astype(int)
    return a[:, keep]


def icon(fish):
    fi = squeeze(trim(fish), 21)[:, ::-1]           # head left like the other icons
    fi = fi[:14]
    ic = np.zeros((14, 22, 4), np.uint8)
    y, x = (14 - fi.shape[0]) // 2, (22 - fi.shape[1]) // 2
    ic[y:y + fi.shape[0], x:x + fi.shape[1]] = fi
    return ic


def cooked(ic):
    out = ic.copy()
    m = ic[..., 3] > 0
    lum = (0.3 * ic[..., 0] + 0.55 * ic[..., 1] + 0.15 * ic[..., 2]) / 255
    for y, x in zip(*np.nonzero(m)):
        if lum[y, x] < 0.1:                         # keep the outline
            continue
        c = COOKED[0] if lum[y, x] < 0.3 else COOKED[1] if lum[y, x] < 0.65 else COOKED[2]
        if (x * 5 + y * 3) % 9 == 0:
            c = COOKED[0]
        out[y, x, :3] = c
    return out


def flop(fs):
    """Four frames: the swim frames hopping on the ice (like anim.py's flop rows)."""
    f0 = [trim(f) for f in (fs[0], fs[2], fs[3], fs[5])]
    w = max(f.shape[1] for f in f0) + 2
    h = max(f.shape[0] for f in f0) + 6
    out = []
    for k, f in enumerate(f0):
        c = np.zeros((h, w, 4), np.uint8)
        jump = [0, 3, 0, 1][k]
        y = h - f.shape[0] - jump - 1
        x = (w - f.shape[1]) // 2
        c[y:y + f.shape[0], x:x + f.shape[1]][f[..., 3] > 0] = f[f[..., 3] > 0]
        if k == 0:                                    # snow flicks
            c[h - 2, 2] = (195, 212, 234, 255); c[h - 3, w - 3] = (244, 248, 253, 255)
        out.append(c)
    return np.concatenate(out, axis=1), w, h


def save(a, name):
    Image.fromarray(a, 'RGBA').save(os.path.join(PNG, name))


for idea, anim, tag, kind in (('fish_roach', 'roach_swim', 'r', 'roach'), ('fish_burbot', 'burbot_swim', 'l', 'burbot')):
    fs = frames(idea, anim)
    ic = icon(fs[0])
    save(ic, 'i_%sr.png' % tag)
    save(cooked(ic), 'i_%sc.png' % tag)
    bunker.smoked_icon('i_%sc.png' % tag, 'i_%ss.png' % tag)
    strip, w, h = flop(fs)
    save(strip, '%s_flop.png' % kind)
    print('%s: icons i_%sr/c/s, flop %dx%d x4' % (kind, tag, w, h))
