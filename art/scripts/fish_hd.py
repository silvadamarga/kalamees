#!/usr/bin/env python3
"""Detailed fish (Silver, Dec 17: "less pixelated, more detailed in the water and in the
inventory picture"). Draws perch, pike and trout from shape curves at 4x, shades them like a
lit cylinder, adds each species' markings, fins, gill cover and eye, then shrinks to 1x and
snaps every pixel to a small per-species palette. Bending the 4x picture column by column
gives smooth swim and hooked frames.

Writes into art/png:
  card_perch.png, card_pike.png, card_trout.png      big raw fish for the pack item card
  hd_<kind>_swim/hooked.png only with WATER_TOO (Silver kept the old fish in the water)
  fish_lut.json      raw colour -> cooked / smoked / burnt colour (export.py makes FISH_LUT,
                     so the card shows cooked fish without storing more pictures)
Run: python3 art/scripts/fish_hd.py
"""
import json
import math
import os

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
SS = 4   # supersampling


def hexc(h):
    return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], float)


SPEC = {
    'perch': dict(
        up=[(0, .055), (.1, .07), (.3, .13), (.55, .175), (.75, .15), (.9, .095), (1, .025)],
        lo=[(0, .055), (.1, .065), (.3, .10), (.55, .12), (.75, .115), (.9, .075), (1, .01)],
        tail=.2, spread=.17, notch=.4,
        ramp=[(-1, '#3a5a1c'), (-.55, '#5d7d27'), (-.1, '#93a63a'), (.35, '#c6c45a'), (.75, '#efe6b6'), (1, '#efe6b6')],
        pal=['#1b2a12', '#3a5a1c', '#5d7d27', '#93a63a', '#c6c45a', '#efe6b6', '#2c4416', '#e2652a', '#a8401c',
             '#56603a', '#e8c04a', '#0b1020', '#f4f8fd'],
        fin='#e2652a', fin2='#a8401c', dfin='#56603a', eye=.9, eyev=-.25, mouth=.07),
    'pike': dict(
        up=[(0, .045), (.1, .058), (.3, .072), (.6, .078), (.8, .068), (.9, .045), (1, .02)],
        lo=[(0, .045), (.1, .055), (.3, .07), (.6, .074), (.8, .064), (.92, .03), (1, .012)],
        tail=.15, spread=.11, notch=.18,
        ramp=[(-1, '#1c3019'), (-.4, '#2f4f2a'), (.1, '#4d7339'), (.5, '#88a060'), (.82, '#dfe4c4'), (1, '#dfe4c4')],
        pal=['#12200f', '#1c3019', '#2f4f2a', '#4d7339', '#88a060', '#dfe4c4', '#c4d490', '#8a6a34', '#b89048',
             '#d8c050', '#0b1020', '#f4f8fd'],
        fin='#b89048', fin2='#8a6a34', dfin='#8a6a34', eye=.86, eyev=-.35, mouth=.1),
    'trout': dict(
        up=[(0, .05), (.1, .06), (.3, .10), (.5, .12), (.75, .11), (.9, .075), (1, .02)],
        lo=[(0, .05), (.1, .055), (.3, .085), (.5, .10), (.75, .095), (.9, .06), (1, .005)],
        tail=.19, spread=.15, notch=.25,
        ramp=[(-1, '#4a4426'), (-.5, '#7a6a34'), (0, '#c49a48'), (.4, '#e2c374'), (.75, '#f2e4b4'), (1, '#f2e4b4')],
        pal=['#261c10', '#4a4426', '#7a6a34', '#c49a48', '#e2c374', '#f2e4b4', '#1e1a14', '#c8402c', '#f0e0c0',
             '#9a7a44', '#e8c04a', '#0b1020', '#f4f8fd'],
        fin='#9a7a44', fin2='#6a5430', dfin='#7a6a34', eye=.89, eyev=-.25, mouth=.09),
}
for s in SPEC.values():
    s['pal'] = [hexc(h) for h in s['pal']]


def ramp(r, v):
    vs = [p[0] for p in r]
    out = np.zeros(v.shape + (3,))
    cols = [hexc(p[1]) for p in r]
    for k in range(3):
        out[..., k] = np.interp(v, vs, [c[k] for c in cols])
    return out


def poly_mask(W, H, pts):
    from PIL import ImageDraw
    im = Image.new('L', (W, H), 0)
    ImageDraw.Draw(im).polygon([(float(x), float(y)) for x, y in pts], fill=255)
    return np.array(im) > 0


def render(kind, B, bend=None):
    """Fish facing right, body length B px (tail extra). bend(u 0 tail..1 snout) -> dy px.
    Returns RGBA uint8 at 1x."""
    sp = SPEC[kind]
    b = B * SS
    tl = sp['tail'] * b
    pad = 3 * SS
    W = int(b + tl + 2 * pad)
    maxh = max(h for _, h in sp['up']) * b
    fin_room = .12 * b
    H = int(2 * (maxh + fin_room) + 2 * pad + 4 * SS)
    cy = H / 2 + .02 * b
    x0 = pad + tl                        # tail base
    X, Y = np.meshgrid(np.arange(W) + .5, np.arange(H) + .5)
    t = (X - x0) / b
    tc = np.clip(t, 0, 1)
    hu = np.interp(tc, *zip(*sp['up'])) * b
    hl = np.interp(tc, *zip(*sp['lo'])) * b
    dyv = Y - cy
    body = (t >= 0) & (t <= 1) & (dyv >= -hu) & (dyv <= hl)
    v = np.where(dyv < 0, dyv / np.maximum(hu, 1e-3), dyv / np.maximum(hl, 1e-3))
    rgb = np.zeros((H, W, 3))
    alpha = np.zeros((H, W), bool)

    def paint(mask, col):
        rgb[mask] = col
        alpha[mask] = True

    def tpt(u, off):                     # point at body position u, off in body lengths (+down)
        return (x0 + u * b, cy + off * b)

    def up_edge(u):
        return -np.interp(u, *zip(*sp['up']))

    def lo_edge(u):
        return np.interp(u, *zip(*sp['lo']))

    def fin(pts, col, col2, rays=True):
        m = poly_mask(W, H, pts) & ~alpha
        c = np.tile(hexc(col), (H, W, 1))
        if rays:
            stripe = (np.floor(X / (1.6 * SS)) % 2) == 0
            c[stripe] = hexc(col2)
        paint(m, c[m])

    # fins behind the body: dorsal(s), tail, anal, pelvic
    if kind == 'perch':
        # spiny first dorsal with membranes and the dark spot at its rear
        pts = [tpt(.36, up_edge(.36))]
        for k in range(8):
            u = .36 + k * .045
            pts += [tpt(u + .012, up_edge(u) - .1 + .03 * (k / 7) ** 2), tpt(u + .03, up_edge(u + .03) - .055)]
        pts += [tpt(.72, up_edge(.72))]
        fin(pts, sp['dfin'], '#3a4426')
        m = poly_mask(W, H, [tpt(.38, up_edge(.38) - .02), tpt(.44, up_edge(.44) - .09), tpt(.47, up_edge(.47) - .02)])
        rgb[m & ~body] = hexc('#1b2a12')
        fin([tpt(.18, up_edge(.18)), tpt(.22, up_edge(.22) - .08), tpt(.33, up_edge(.33) - .065), tpt(.35, up_edge(.35))],
            sp['dfin'], '#3a4426')
        fin([tpt(.16, lo_edge(.16)), tpt(.2, lo_edge(.2) + .07), tpt(.3, lo_edge(.3) + .05), tpt(.3, lo_edge(.3))], sp['fin'], sp['fin2'])
        fin([tpt(.5, lo_edge(.5)), tpt(.56, lo_edge(.56) + .085), tpt(.64, lo_edge(.62) + .02), tpt(.66, lo_edge(.66))], sp['fin'], sp['fin2'])
    elif kind == 'pike':
        fin([tpt(.06, up_edge(.06)), tpt(.1, up_edge(.1) - .06), tpt(.22, up_edge(.22) - .045), tpt(.24, up_edge(.24))], sp['fin'], sp['fin2'])
        fin([tpt(.06, lo_edge(.06)), tpt(.1, lo_edge(.1) + .055), tpt(.2, lo_edge(.2) + .04), tpt(.22, lo_edge(.22))], sp['fin'], sp['fin2'])
        fin([tpt(.42, lo_edge(.42)), tpt(.46, lo_edge(.46) + .05), tpt(.52, lo_edge(.52) + .015), tpt(.53, lo_edge(.53))], sp['fin'], sp['fin2'])
    else:
        fin([tpt(.42, up_edge(.42)), tpt(.47, up_edge(.47) - .09), tpt(.58, up_edge(.58) - .05), tpt(.6, up_edge(.6))], sp['dfin'], '#5a4a26')
        fin([tpt(.14, up_edge(.14)), tpt(.17, up_edge(.17) - .035), tpt(.2, up_edge(.2))], sp['dfin'], sp['dfin'], rays=False)
        fin([tpt(.16, lo_edge(.16)), tpt(.2, lo_edge(.2) + .065), tpt(.29, lo_edge(.29) + .04), tpt(.3, lo_edge(.3))], sp['fin'], sp['fin2'])
        fin([tpt(.46, lo_edge(.46)), tpt(.51, lo_edge(.51) + .07), tpt(.58, lo_edge(.58) + .02), tpt(.6, lo_edge(.6))], sp['fin'], sp['fin2'])
    # tail: grows from the tail base, forked end
    s0 = sp['up'][0][1] * b
    xt = x0 - X
    sprd = s0 + (sp['spread'] * b - s0) * np.clip(xt / tl, 0, 1)
    ay = np.abs(dyv)
    tailm = (xt > -1) & (xt <= tl) & (ay <= sprd)
    tailm &= ~((xt > tl * (1 - sp['notch'] * (1 - ay / np.maximum(sprd, 1)))) & (ay < sprd))
    tailm &= ~alpha
    tcol = np.tile(hexc(sp['fin'] if kind != 'perch' else sp['fin']), (H, W, 1))
    rays = (np.floor((dyv + 100 * SS) / (1.6 * SS)) % 2) == 0
    tcol[rays] = hexc(sp['fin2'])
    if kind == 'pike':
        tcol[(np.floor(xt / (2.5 * SS)) % 3 == 0)] = hexc('#4d7339')
    paint(tailm, tcol[tailm])

    # body
    col = ramp(sp['ramp'], v)
    light = 1.06 - .16 * np.clip(v, 0, 1) - .22 * np.abs(v) ** 6
    light += .07 * np.exp(-((v + .45) / .25) ** 2) * (t > .1)      # sheen along the upper side
    if kind == 'perch':
        for k, u in enumerate((.2, .31, .42, .53, .63, .73)):
            w = .022 + .012 * (k % 2)
            uc = u + .03 * (v + 1) * .5                              # bars lean back
            m = (np.abs(t - uc) < w * (1 - .5 * np.clip(v + .2, 0, 1))) & (v < .45 - .1 * (k % 2))
            col[m] = col[m] * .35 + hexc('#2c4416') * .65
    elif kind == 'pike':
        rng = np.random.RandomState(4)
        for row in np.linspace(-.55, .3, 5):
            for u in np.arange(.05, .8, .06):
                uu = u + rng.uniform(-.012, .012) + (.02 if int(row * 10) % 2 else 0)
                vv = row + rng.uniform(-.08, .08)
                m = ((t - uu) / .016) ** 2 + ((v - vv) / .11) ** 2 < 1
                col[m] = hexc('#c4d490')
    else:
        rng = np.random.RandomState(7)
        for _ in range(70):
            uu, vv = rng.uniform(.12, .86), rng.uniform(-.85, .25)
            m = ((t - uu) / .011) ** 2 + ((v - vv) / .1) ** 2 < 1
            col[m] = hexc('#1e1a14')
        for _ in range(14):
            uu, vv = rng.uniform(.2, .78), rng.uniform(-.1, .35)
            halo = ((t - uu) / .02) ** 2 + ((v - vv) / .18) ** 2 < 1
            col[halo] = hexc('#f0e0c0')
            m = ((t - uu) / .012) ** 2 + ((v - vv) / .11) ** 2 < 1
            col[m] = hexc('#c8402c')
    if kind != 'pike':                   # lateral line
        ll = np.abs(v - (-.35 + .25 * (1 - tc) ** 2)) < .05
        col[ll & (t < .8) & (t > .05)] *= .85
    col = col * light[..., None]
    paint(body, col[body])
    # gill cover arc, mouth, pectoral fin, eye
    gu = .8 if kind != 'pike' else .78
    arc = np.abs(t - (gu - .035 * v ** 2)) < .008 * (b / max(b, 1)) + .7 * SS / b
    rgb[arc & body & (np.abs(v) < .85)] *= .62
    mouth = (t > 1 - sp['mouth']) & (np.abs(v - .2) < .07 + .6 * SS / (hl + hu + 1e-3)) & body
    rgb[mouth] = sp['pal'][0]
    fu = .74 if kind != 'pike' else .76
    pf = [tpt(fu, .025), tpt(fu - .07, .06), tpt(fu - .08, .045), tpt(fu - .015, .012)]
    pm = poly_mask(W, H, pf) & body
    rgb[pm] = hexc(sp['fin2'])
    ex, ey = x0 + sp['eye'] * b, cy + sp['eyev'] * np.interp(sp['eye'], *zip(*sp['up'])) * b
    er = max(.034 * b, 1.6 * SS)
    d = np.hypot(X - ex, Y - ey)
    rgb[d < er] = hexc('#e8c04a' if kind != 'pike' else '#d8c050')
    rgb[d < er * .62] = hexc('#0b1020')
    rgb[np.hypot(X - ex + er * .25, Y - ey + er * .3) < er * .22] = hexc('#f4f8fd')

    # bend: shift each column
    if bend:
        out = np.zeros_like(rgb)
        oa = np.zeros_like(alpha)
        for x in range(W):
            s = int(round(bend(np.clip((x - x0) / b, -.2, 1)) * SS))
            if s > 0:
                out[s:, x] = rgb[:-s, x]; oa[s:, x] = alpha[:-s, x]
            elif s < 0:
                out[:s, x] = rgb[-s:, x]; oa[:s, x] = alpha[-s:, x]
            else:
                out[:, x] = rgb[:, x]; oa[:, x] = alpha[:, x]
        rgb, alpha = out, oa
    # shrink: average covered subpixels, keep pixels at least half covered
    h1, w1 = H // SS, W // SS
    rgb = rgb[:h1 * SS, :w1 * SS]
    alpha = alpha[:h1 * SS, :w1 * SS]
    a = alpha.reshape(h1, SS, w1, SS).astype(float)
    cov = a.mean(axis=(1, 3))
    sm = (rgb * alpha[..., None]).reshape(h1, SS, w1, SS, 3).sum(axis=(1, 3)) / np.maximum(a.sum(axis=(1, 3)), 1)[..., None]
    keep = cov >= .45
    pal = np.array(sp['pal'][1:])
    dist = ((sm[..., None, :] - pal[None, None]) ** 2).sum(-1)
    q = pal[dist.argmin(-1)]
    img = np.zeros((h1, w1, 4), np.uint8)
    img[keep, :3] = q[keep].astype(np.uint8)
    img[keep, 3] = 255
    # dark outline outside the fish
    o = np.zeros_like(keep)
    o[1:] |= keep[:-1]; o[:-1] |= keep[1:]; o[:, 1:] |= keep[:, :-1]; o[:, :-1] |= keep[:, 1:]
    o &= ~keep
    img[o, :3] = sp['pal'][0].astype(np.uint8)
    img[o, 3] = 255
    return img


def trim(imgs):
    m = np.zeros(imgs[0].shape[:2], bool)
    for i in imgs:
        m |= i[..., 3] > 0
    ys, xs = np.nonzero(m)
    return [i[ys.min() - 1:ys.max() + 2, xs.min() - 1:xs.max() + 2] for i in imgs]


def strip(imgs):
    imgs = trim(imgs)
    return np.concatenate(imgs, axis=1)


def save(a, name):
    Image.fromarray(a, 'RGBA').save(os.path.join(PNG, name))


CARD = {'perch': 74, 'pike': 118, 'trout': 92}      # body length in px on the pack card
WATER = {'perch': 24, 'pike': 44, 'trout': 32}      # in the water (old sprites 14 / 25 / 19)
WATER_TOO = False   # nothing from here is in the game now (Silver kept the old fish)

if __name__ == '__main__':
    lut = {}
    for kind in SPEC:
        save(trim([render(kind, CARD[kind])])[0], 'card_%s.png' % kind)
        if WATER_TOO:   # Silver preferred the old fish in the water; off, kept for later
            sw = [render(kind, WATER[kind], lambda u, ph=2 * math.pi * k / 6: 2.0 * (1 - u) ** 2 * math.sin(ph)) for k in range(6)]
            save(strip(sw), 'hd_%s_swim.png' % kind)
            hk = [render(kind, WATER[kind], lambda u, ph=2 * math.pi * k / 4: 3.6 * ((1 - u) ** 2 - .25) * math.sin(ph) + 1.6 * u * math.sin(ph + 1))
                  for k in range(4)]
            save(strip(hk), 'hd_%s_hooked.png' % kind)
        # cooked / smoked / burnt by brightness (fins and eyes too, so it reads as one fish)
        for c in SPEC[kind]['pal']:
            lum = (.3 * c[0] + .59 * c[1] + .11 * c[2]) / 255
            key = '#%02x%02x%02x' % tuple(int(x) for x in c)
            cooked = ramp([(0, '#3a2014'), (.25, '#7a4220'), (.5, '#c27a3a'), (.75, '#e8b060'), (1, '#f6dc9a')], np.array(lum))
            smoked = ramp([(0, '#24140c'), (.25, '#5a3016'), (.5, '#94561e'), (.75, '#c4862e'), (1, '#e0b05a')], np.array(lum))
            burnt = ramp([(0, '#0b1020'), (.4, '#1e1612'), (.7, '#3a2418'), (1, '#5a3a24')], np.array(lum))
            lut[key] = ['#%02x%02x%02x' % tuple(int(x) for x in cc) for cc in (cooked, smoked, burnt)]
    json.dump(lut, open(os.path.join(PNG, 'fish_lut.json'), 'w'), indent=0)
    print('fish_hd: cards, swim and hooked strips, %d LUT colours' % len(lut))
