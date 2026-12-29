#!/usr/bin/env python3
"""The longest pictures of the big fish, made out of the longest one drawn by hand (Silver, Dec 29: true proportions, "pike seems way too small").

    python3 art/scripts/fish_grow.py      then art/export.py (the build scripts run it)

GROW: kind -> {length in px: from which length}. Every frame of the strip is enlarged: colours only as they are, never mixed
(edges smoothed as Scale2x does, twice, then each new pixel takes the commonest colour under it), and the outline drawn anew,
one px wide; a black pixel inside it (a pupil) stays. Writes art/png/fish/fish_KIND_N.png and fish.json; running it again gives the same."""
import json, os
import numpy as np
from PIL import Image

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png', 'fish')
OUTLINE = (11, 16, 32)
GROW = {'pike': {52: 60, 76: 60}, 'zander': {66: 53}, 'burbot': {60: 50}, 'asp': {68: 55}, 'eel': {76: 60}, 'salmon': {82: 67}, 'wels': {100: 86}}
DROP = {'salmon': [42], 'wels': [49]}      # shorter than any that is caught


def scale2x(a):
    p = np.pad(a, 1, mode='edge')
    e, b, d, f, h = p[1:-1, 1:-1], p[:-2, 1:-1], p[1:-1, :-2], p[1:-1, 2:], p[2:, 1:-1]
    ok = (b != h) & (d != f)
    out = np.empty((a.shape[0] * 2, a.shape[1] * 2), a.dtype)
    out[0::2, 0::2] = np.where(ok & (d == b), d, e)
    out[0::2, 1::2] = np.where(ok & (b == f), f, e)
    out[1::2, 0::2] = np.where(ok & (d == h), d, e)
    out[1::2, 1::2] = np.where(ok & (h == f), f, e)
    return out


def near(m):
    p = np.pad(m, 1)
    return p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]


def grow(a, s, w, h, ax, ay, nax, nay):
    """a: colour numbers, 0 clear, 1 the outline's. s: how much larger."""
    clear = np.pad(a == 0, 1, constant_values=True)
    edge = (a == 1) & near(clear)[1:-1, 1:-1]
    big = scale2x(scale2x(np.where(edge, 0, a)))
    out = np.zeros((h, w), a.dtype)
    for j in range(h):
        for i in range(w):
            x0, x1 = (((i + k - nax - .5) / s + ax + .5) * 4 for k in (0, 1))
            y0, y1 = (((j + k - nay - .5) / s + ay + .5) * 4 for k in (0, 1))
            c = {}
            for y in range(max(0, int(y0)), min(big.shape[0], int(np.ceil(y1)))):
                for x in range(max(0, int(x0)), min(big.shape[1], int(np.ceil(x1)))):
                    c[big[y, x]] = c.get(big[y, x], 0) + (min(x + 1, x1) - max(x, x0)) * (min(y + 1, y1) - max(y, y0))
            if c:
                out[j, i] = max(sorted(c), key=lambda v: round(c[v], 6))
    for y, x in zip(*np.nonzero((a == 1) & ~edge)):      # pupils and mouths are too thin to win a pixel by themselves
        j, i = round((y - ay) * s) + nay, round((x - ax) * s) + nax
        if out[j, i]:
            out[j, i] = 1
    out[(out == 0) & near(out > 0)] = 1
    return out


def main():
    path = os.path.join(HERE, 'fish.json')
    meta = json.load(open(path))
    for kind, todo in GROW.items():
        have = {z['len']: z for z in meta[kind]['sizes'] if z['len'] not in todo and z['len'] not in DROP.get(kind, [])}
        strips = {n: Image.open(os.path.join(HERE, z['file'])).convert('RGBA') for n, z in have.items()}
        for n, src in todo.items():
            z, im = have[src], np.array(strips[src])
            cols = [(0, 0, 0, 0), OUTLINE + (255,)] + sorted({tuple(map(int, c)) for c in im.reshape(-1, 4) if c[3]} - {OUTLINE + (255,)})
            idx = np.zeros(im.shape[:2], np.int16)
            for k, c in enumerate(cols[1:], 1):
                idx[(im == c).all(-1)] = k
            s = (n - 2) / (src - 2)
            w, h = 2 * int(np.ceil(z['w'] * s / 2)), int(np.ceil(z['h'] * s)) + 1
            nax, nay = w // 2, round(z['ay'] * s)
            new = [grow(idx[:, f * z['w']:(f + 1) * z['w']], s, w + 4, h + 4, z['ax'], z['ay'], nax + 2, nay + 2) for f in range(idx.shape[1] // z['w'])]
            rows = np.flatnonzero(np.any([f.any(1) for f in new], 0))
            y0, y1 = rows[0], rows[-1] + 1
            part = max(max(nax + 2 - np.flatnonzero(f.any(0))[0], np.flatnonzero(f.any(0))[-1] + 1 - nax - 2) for f in new)      # the anchor is in the middle
            new = [f[y0:y1, nax + 2 - part:nax + 2 + part] for f in new]
            strips[n] = Image.fromarray(np.array(cols, np.uint8)[np.concatenate(new, 1)], 'RGBA')
            have[n] = {'len': n, 'w': int(2 * part), 'h': int(y1 - y0), 'ax': int(part), 'ay': int(nay + 2 - y0)}
        old = {z['file'] for z in meta[kind]['sizes']}
        meta[kind]['sizes'] = []
        for k, n in enumerate(sorted(have)):
            name = 'fish_%s_%d.png' % (kind, k)
            f = os.path.join(HERE, name)
            if not os.path.exists(f) or Image.open(f).size != strips[n].size or Image.open(f).convert('RGBA').tobytes() != strips[n].tobytes():
                strips[n].save(f, optimize=True)
            old.discard(name)
            z = have[n]
            meta[kind]['sizes'].append({'file': name, 'len': n, 'w': z['w'], 'h': z['h'], 'ax': z['ax'], 'ay': z['ay']})
        for name in old:
            os.remove(os.path.join(HERE, name))
        print(kind, [(z['len'], z['w'], z['h']) for z in meta[kind]['sizes']])
    json.dump(meta, open(path, 'w'), indent=1)


if __name__ == '__main__':
    main()
