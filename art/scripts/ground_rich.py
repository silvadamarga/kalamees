#!/usr/bin/env python3
"""Richer soil and water (Silver, Dec 18: "make the ground and water more visually pleasing";
a smooth version was "more boring", so this keeps the dithered texture and adds detail).
Reads art/png/world_v7.png, writes art/png/world_v8.png.
Soil: the navy/brown checker stays; its brown takes the colour of wavy layers (dark humus under
the snow, a warm clay band, grey-brown stony ground deeper), plus root hairs under the surface,
pebbles and a few worms. Water: the same three teal tones, re-dithered by depth in VIEW rows so
there is no hard line where the game cuts picture rows 102..125, with slow wavy streaks."""
import os
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
src = np.array(Image.open(os.path.join(PNG, 'world_v7.png')).convert('RGB')).astype(np.int32)
H, W, _ = src.shape

# ---- shore warp (Silver: "the water/ground transition is too noticeable, a straight line"): the
# game cuts picture rows 102..125 from the view, so the sloping lake bed jumps there and leaves a
# flat edge. Under the lake (columns from the shore on, ramping in over 560..620) squash each
# column so the visible rows show the whole column smoothly instead.
CUT_Y0, CUT_H0 = 102, 24
def _view(p): return p - CUT_H0 if p >= CUT_Y0 + CUT_H0 else min(p, CUT_Y0)
warped = src.copy()
for c in range(560, W):
    st = min(1.0, (c - 560) / 60.0)
    for p in range(56, H):
        v = _view(p)
        full = 56 + (v - 56) * (H - 56) / (H - 56 - CUT_H0)
        sp = int(round(p + st * (full - p)))
        warped[p, c] = src[min(H - 1, max(0, sp)), c]
src = warped
out = src.copy()
key = lambda c: (c[0] << 16) | (c[1] << 8) | c[2]
K = (src[..., 0] << 16) | (src[..., 1] << 8) | src[..., 2]
N, B = (11, 16, 32), (74, 47, 34)
W0, W1, W2 = (10, 35, 46), (23, 69, 84), (43, 110, 126)
HUMUS, CLAY, STONY = (60, 39, 31), (86, 55, 37), (66, 54, 52)
SOFT = (34, 25, 29)                                     # dark brown that stands in for navy: calmer
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
CUT_Y, CUT_H = 102, 24                                   # tune.h view_cut_y / view_cut_h
rng = np.random.default_rng(11)

yy, xx = np.mgrid[0:H, 0:W]
vyy = np.where(yy >= CUT_Y + CUT_H, yy - CUT_H, np.minimum(yy, CUT_Y))   # view rows
def to_view(r): return np.where(r >= CUT_Y + CUT_H, r - CUT_H, np.minimum(r, CUT_Y))

def vnoise(scale, seed, sy=None):
    """Smooth value noise 0..1 in view space (x, view row), cells `scale` px (sy: other y scale)."""
    sy = sy or scale
    g = np.random.default_rng(seed).random((H // sy + 2, W // scale + 2))
    ys, xs = vyy / sy, xx / scale
    y0, x0 = ys.astype(int), xs.astype(int)
    fy, fx = ys - y0, xs - x0
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    return ((g[y0, x0] * (1 - fx) + g[y0, x0 + 1] * fx) * (1 - fy) +
            (g[y0 + 1, x0] * (1 - fx) + g[y0 + 1, x0 + 1] * fx) * fy)
bay = np.tile(BAYER, (H // 4 + 2, W // 4 + 1))[vyy, xx % 4] if False else BAYER[vyy % 4, xx % 4]

def count3(mask):
    p = np.pad(mask.astype(np.int32), 1)
    return sum(p[1 + dy:1 + dy + H, 1 + dx:1 + dx + W] for dy in (-1, 0, 1) for dx in (-1, 0, 1))

# ---- stones (Silver: "underground stones are too identical"): every stone fully in the soil is
# replaced by one of its own: size, outline wobble and rock colour all vary.
B1, LL = (59, 79, 128), (138, 136, 180)
isst = (K == key(B1)) | (K == key(LL))
isnb0 = (K == key(N)) | (K == key(B))
ROCKS = [((29, 42, 79), (59, 79, 128), (138, 136, 180)), ((70, 70, 84), (104, 104, 118), (150, 150, 166)),
         ((84, 66, 58), (120, 98, 84), (160, 136, 116)), ((40, 48, 64), (66, 76, 96), (104, 116, 138)),
         ((60, 66, 58), (92, 100, 88), (132, 140, 124))]
seen = np.zeros_like(isst)
srng = np.random.default_rng(23)
nst = 0
for y0 in range(57, H):
    for x0 in range(W):
        if not isst[y0, x0] or seen[y0, x0]: continue
        stack, pts = [(y0, x0)], []
        seen[y0, x0] = True
        while stack:
            y, x = stack.pop(); pts.append((y, x))
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < H and 0 <= nx < W and isst[ny, nx] and not seen[ny, nx]:
                    seen[ny, nx] = True; stack.append((ny, nx))
        ys, xs = [p[0] for p in pts], [p[1] for p in pts]
        ya, yb, xa, xb = min(ys) - 1, max(ys) + 2, min(xs) - 1, max(xs) + 2
        if ya < 57 or yb >= H or xa < 1 or xb >= W - 1 or len(pts) < 6: continue
        ring = np.ones((yb - ya + 2, xb - xa + 2), bool)
        ring[1:-1, 1:-1] = False
        box = (slice(ya - 1, yb + 1), slice(xa - 1, xb + 1))
        if not (isnb0[box] | isst[box])[ring].all(): continue        # touches something: keep it
        # erase with the soil texture from beside it (a plain checker drew boxes, Silver), then
        # draw a new stone around the same middle
        bw = xb - xa + 2
        for y in range(ya, yb):
            for x in range(xa, xb):
                for sx in (x - bw, x + bw, x - 2 * bw, x + 2 * bw):
                    if 0 <= sx < W and isnb0[y, sx]:
                        src[y, x] = src[y, sx]; break
                else:
                    src[y, x] = N if (x + y) & 1 else B
        cy, cx = (ya + yb) / 2, (xa + xb) / 2
        w = int(srng.integers(8, 17)); h = max(6, int(w * srng.uniform(0.55, 0.85)))
        dark, mid, light = ROCKS[int(srng.integers(len(ROCKS)))]
        tilt = srng.uniform(-0.12, 0.12)
        wob = srng.uniform(-0.18, 0.18, size=8)
        inside = {}
        for y in range(int(cy - h / 2) - 1, int(cy + h / 2) + 2):
            for x in range(int(cx - w / 2) - 1, int(cx + w / 2) + 2):
                if not (57 <= y < H and 0 <= x < W): continue
                dx, dy = (x + 0.5 - cx) / (w / 2), (y + 0.5 - cy - tilt * (x - cx)) / (h / 2)
                ang = int((np.arctan2(dy, dx) + np.pi) / (2 * np.pi) * 8) % 8
                if dx * dx + dy * dy <= (1 + wob[ang]) ** 2 and dy < 0.95: inside[(y, x)] = dy
        for (y, x), dy in inside.items():
            edge = any((y + a, x + b) not in inside for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            col = N if edge else light if dy < -0.35 else dark if dy > 0.35 else mid
            if not edge and srng.random() < 0.08: col = dark if col != dark else mid      # speckles
            src[y, x] = col
        nst += 1
print('stones redrawn', nst)
K = (src[..., 0] << 16) | (src[..., 1] << 8) | src[..., 2]
out = src.copy()

isw = (K == key(W0)) | (K == key(W1)) | (K == key(W2))
isnb = (K == key(N)) | (K == key(B))
soil = isnb & (count3(isnb) >= 8) & (yy >= 50)
water = isw & (count3(isw) >= 6)
lake_col = isw.any(0)

# ---- soil layers: depth from the surface (row 56 on land, the lake bed under the lake)
top = np.where(soil.any(0), soil.argmax(0), H)
top = np.where(lake_col, top, 56)
depth = vyy - to_view(top)[None, :]
wav = 10 * (vnoise(36, 1, 12) - 0.5) + 4 * (vnoise(9, 2, 6) - 0.5)
d = depth + wav
layer = np.select([d < 7, (d >= 26) & (d < 40), d >= 64], [0, 1, 2], 3)   # 3 = keep the old brown
for li, c in ((0, HUMUS), (1, CLAY), (2, STONY)):
    out[soil & (K == key(B)) & (layer == li)] = c
# Silver: "ground more calming": less contrast, so much of the navy in the checker becomes a dark
# brown, most near the surface and fading out deeper down
soft_f = np.clip(0.92 - d / 240.0, 0.62, 0.92)   # Silver (Dec 20): same pattern, more subtle (was 0.75 - d/120, 0.15..0.75)
out[soil & (K == key(N)) & (bay < soft_f)] = SOFT

# ---- root hairs hanging under the surface (land only, not under the bunker or the shore lake)
ROOT, ROOT_D = (124, 86, 52), (92, 60, 38)
okx = [x for x in range(W) if not lake_col[x] and not (300 <= x <= 520)]
for x in rng.choice(okx, size=len(okx) // 9, replace=False):
    y, cx, n = 57, int(x), int(rng.integers(3, 12))
    for i in range(n):
        if 0 <= cx < W and soil[y, cx]:
            out[y, cx] = ROOT if i < n - 2 else ROOT_D
        y += 1
        if rng.random() < 0.3: cx += int(rng.choice([-1, 1]))

# ---- pebbles: small rounded stones, grey or ochre, a dark outline and a light top
PEB = [((96, 92, 108), (138, 136, 180)), ((120, 92, 60), (166, 128, 84)), ((84, 84, 96), (118, 118, 138))]
SHAPES = [[".##.", "####", ".##."], ["##", "##"], [".###.", "#####", ".###."], ["###", "###"]]
placed = 0
for _ in range(4000):
    if placed >= 70: break
    y, x = int(rng.integers(60, H - 4)), int(rng.integers(2, W - 6))
    sh = SHAPES[int(rng.integers(len(SHAPES)))]
    h, w = len(sh), len(sh[0])
    if not soil[y - 1:y + h + 1, x - 1:x + w + 1].all(): continue
    if rng.random() > 0.35 + 0.6 * min(1, max(0, (y - 70) / 120)): continue   # more deeper down
    body, hi = PEB[int(rng.integers(len(PEB)))]
    for dy, row in enumerate(sh):
        for dx, ch in enumerate(row):
            if ch == '#':
                out[y + dy, x + dx] = hi if dy == 0 else body
    for dx, ch in enumerate(sh[-1]):              # shadow under it
        if ch == '#': out[y + h, x + dx] = N
    soil[y - 1:y + h + 1, x - 1:x + w + 1] = False
    placed += 1

# ---- a few worms
WORM = (196, 120, 128)
for _ in range(300):
    y, x = int(rng.integers(62, 110)), int(rng.integers(2, W - 8))
    if not soil[y - 1:y + 3, x - 1:x + 6].all(): continue
    for i, (dx, dy) in enumerate([(0, 1), (1, 0), (2, 0), (3, 1), (4, 1)]):
        out[y + dy, x + dx] = WORM
    soil[y - 1:y + 3, x - 1:x + 6] = False
    placed += 1
    if placed >= 74: break

# ---- water: three tones by view depth under the ice, wavy, ordered dither
wtop = np.where(water.any(0), water.argmax(0), H)
wd = np.clip((vyy - to_view(wtop)[None, :]) / 105.0, 0, 1)
streak = vnoise(70, 5, 5)                                 # long flat streaks
wl = 1.75 - 2.2 * wd + 0.55 * (streak - 0.5) + 0.25 * (vnoise(16, 6) - 0.5)
wi = np.clip(np.floor(wl + bay), 0, 2).astype(int)
for i, c in enumerate((W0, W1, W2)):
    out[water & (wi == i)] = c

Image.fromarray(out.astype(np.uint8)).save(os.path.join(PNG, 'world_v8.png'))
print('world_v8.png: pebbles+worms', placed)
