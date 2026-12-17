"""Shared pixel-art helpers for the Kalamees screens (320x240 native)."""
import math, random
import numpy as np

W, H = 320, 240
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + 0.5) / 16


def hx(s):
    s = s.lstrip('#')
    return np.array([int(s[i:i + 2], 16) for i in (0, 2, 4)], np.uint8)


P = {k: hx(v) for k, v in {
    # sky
    's0': '#0b1020', 's1': '#141c36', 's2': '#1d2a4f', 's3': '#2a3a66', 's4': '#3b4f80',
    's5': '#566c9e', 's6': '#8a88b4', 's7': '#c88f9c', 's8': '#eba06a', 's9': '#f7cf8a',
    # forest
    'f0': '#0f1830', 'f1': '#1b2645', 'f2': '#2c3a63', 'f3': '#4a5a8c',
    # snow
    'spark': '#ffffff', 'w0': '#f4f8fd', 'w1': '#dfe9f5', 'w2': '#c3d4ea', 'w3': '#9fb6d6', 'w4': '#7d95bd',
    'glow': '#f8e3b0',
    # ice
    'i0': '#bcd9ec', 'i1': '#93b9d6', 'i2': '#6d96ba', 'i3': '#4b7398',
    # water
    'q0': '#3a8494', 'q1': '#2b6e7e', 'q2': '#1f5867', 'q3': '#174554', 'q4': '#103341', 'q5': '#0a232e',
    # bottom
    'm0': '#5b4032', 'm1': '#432e25', 'm2': '#2e1f1a', 'st0': '#6d7684', 'st1': '#4a515e',
    # plants
    'g0': '#6f8f3a', 'g1': '#4a6428', 'g2': '#2f421c',
    # perch
    'p0': '#b3bf55', 'p1': '#839f3f', 'p2': '#5b742b', 'p3': '#34461b', 'pk': '#16231a',
    'b0': '#ebe3bb', 'r0': '#e66b3d', 'r1': '#b8452a', 'pf': '#d99a4e',
    # people & props
    'k0': '#f0c39e', 'k1': '#c98d6c', 'j0': '#4a68a0', 'j1': '#2f4274', 'j2': '#1a2440', 'jp': '#1d2238',
    'h0': '#e05a3c', 'h1': '#a8432b', 'o0': '#f2a65a', 'o1': '#c9783f',
    'y0': '#f6d57a', 'y1': '#c9a23e', 'c0': '#c9d3de', 'c1': '#8b97a6', 'wd': '#6b4430', 'wd2': '#4a2f22',
    'fg': '#8bd04a',
}.items()}
PAL = np.array(list(P.values()))


class Canvas:
    def __init__(self, w=W, h=H, seed=7):
        self.w, self.h = w, h
        self.a = np.zeros((h, w, 3), np.uint8)
        self.rng = random.Random(seed)
        self.nrs = np.random.RandomState(seed)

    def put(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h:
            self.a[y, x] = P[c] if isinstance(c, str) else c

    def get(self, x, y):
        return self.a[y, x]

    def ramp(self, x, y, names, t):
        n = len(names)
        t = max(0.0, min(n - 1.0, t))
        i = int(t)
        if i >= n - 1:
            return names[-1]
        return names[i + 1] if (t - i) > BAYER[y % 4, x % 4] else names[i]

    def noise(self, scale, seed=1, octaves=2):
        out = np.zeros((self.h, self.w))
        amp, tot = 1.0, 0.0
        rs = np.random.RandomState(seed)
        for o in range(octaves):
            s = max(1, int(scale / (2 ** o)))
            g = rs.rand(self.h // s + 3, self.w // s + 3)
            ys, xs = np.mgrid[0:self.h, 0:self.w]
            fy, fx = ys / s, xs / s
            y0, x0 = fy.astype(int), fx.astype(int)
            ty, tx = fy - y0, fx - x0
            ty, tx = ty * ty * (3 - 2 * ty), tx * tx * (3 - 2 * tx)
            v = (g[y0, x0] * (1 - tx) * (1 - ty) + g[y0, x0 + 1] * tx * (1 - ty)
                 + g[y0 + 1, x0] * (1 - tx) * ty + g[y0 + 1, x0 + 1] * tx * ty)
            out += v * amp
            tot += amp
            amp *= 0.5
        return out / tot

    def sprite(self, x0, y0, rows, legend, flip=False):
        wmax = max(len(r) for r in rows)
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch == '.' or ch == ' ':
                    continue
                x = x0 + (wmax - 1 - i if flip else i)
                self.put(x, y0 + j, legend[ch])

    def line(self, x0, y0, x1, y1, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for k in range(n + 1):
            t = k / max(1, n)
            self.put(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, c)

    def disc(self, cx, cy, r, c):
        for y in range(int(cy - r) - 1, int(cy + r) + 2):
            for x in range(int(cx - r) - 1, int(cx + r) + 2):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.put(x, y, c)

    def spruce(self, cx, base, h, dark, light, snow=None, tier=4):
        for r in range(h):
            y = base - h + r
            w = int(0.4 + (r / h) * h * 0.30 + ((r % tier) / tier) * 1.6)
            for dx in range(-w, w + 1):
                c = light if dx > 0 and dx >= w - 1 else dark
                if snow and r % tier == tier - 1 and abs(dx) >= w - 1 and self.rng.random() < 0.7:
                    c = snow
                if snow and r % tier == tier - 2 and dx < 0 and abs(dx) == w and self.rng.random() < 0.4:
                    c = snow
                self.put(cx + dx, y, c)

    def perch(self, hx_, hy, L, facing=-1, dim=0.0):
        """Draw a perch. (hx_, hy) is the mouth tip; facing=-1 head points left."""
        Hh = L * 0.36
        px = {}
        sgn = 1 if facing == -1 else -1

        def setp(lx, y, c):
            px[(int(round(hx_ + sgn * lx)), int(round(y)))] = c

        n = int(L)
        for i in range(n + 1):
            u = i / L
            # body
            if u <= 0.88:
                hh = Hh / 2 * (math.sin(math.pi * min(1.0, u * 0.95 + 0.05)) ** 0.55)
                if u > 0.72:
                    hh = max(Hh * 0.13, hh)
                hump = -Hh * 0.08 * math.sin(math.pi * u)
                top, bot = hy + hump - hh, hy + hump + hh * 0.92
                for y in range(int(math.floor(top)), int(math.ceil(bot)) + 1):
                    v = (y - top) / max(0.5, bot - top)
                    jit = BAYER[y % 4, i % 4] * 0.12
                    vv = v + jit - 0.06
                    c = 'p2' if vv < 0.22 else 'p1' if vv < 0.48 else 'p0' if vv < 0.66 else 'b0'
                    ue = u + (v - 0.3) * 0.05
                    for k, s in enumerate((0.28, 0.37, 0.46, 0.55, 0.64, 0.73)):
                        lim = 0.7 if k % 2 == 0 else 0.55
                        if abs(ue - s) * L < 0.85 and v < lim:
                            c = 'p3'
                    if 0.16 < u < 0.2 and 0.18 < v < 0.85:
                        c = 'p2'
                    if 0.2 <= u < 0.29 and 0.5 < v < 0.68:
                        c = 'pf'
                    if u < 0.07 and 0.52 < v < 0.64:
                        c = 'pk'
                    setp(i, y, c)
                # dorsal fins
                if 0.24 <= u <= 0.5:
                    fh = Hh * 0.5 * math.sin(math.pi * (u - 0.24) / 0.26)
                    for k in range(1, int(fh) + 1):
                        c = 'p3' if (i % 2 == 0 or k < fh - 1) else 'p1'
                        if 0.42 < u < 0.48 and k <= 2:
                            c = 'pk'
                        setp(i, top - k + 0.5, c)
                if 0.55 <= u <= 0.7:
                    fh = Hh * 0.3 * math.sin(math.pi * (u - 0.55) / 0.15)
                    for k in range(1, int(fh) + 1):
                        setp(i, top - k + 0.5, 'p2' if k > 1 else 'p1')
                if 0.22 <= u <= 0.31:
                    fh = Hh * 0.34 * (1 - (u - 0.22) / 0.09)
                    for k in range(1, int(fh) + 1):
                        setp(i, bot + k - 0.5, 'r0' if k < fh else 'r1')
                if 0.64 <= u <= 0.74:
                    fh = Hh * 0.28 * math.sin(math.pi * (u - 0.64) / 0.1)
                    for k in range(1, int(fh) + 1):
                        setp(i, bot + k - 0.5, 'r0')
            # tail
            if u > 0.84:
                sp = (u - 0.84) / 0.18 * Hh * 0.62
                if u > 1.02:
                    continue
                for y in range(int(-sp), int(sp) + 1):
                    if u > 0.96 and abs(y) < sp * 0.4:
                        continue
                    setp(i, hy + y, 'r1' if abs(y) >= sp - 1 else 'r0')
        for i in range(n + 1, int(L * 1.03) + 1):
            u = i / L
            sp = (u - 0.84) / 0.18 * Hh * 0.62
            for y in (int(-sp), int(sp)):
                setp(i, hy + y, 'r1')
        # eye
        ex, ey = 0.1 * L, hy - Hh * 0.08
        setp(ex, ey, 'y0')
        setp(ex + 1, ey, 'pk')
        if L >= 22:
            setp(ex, ey + 1, 'pk')
            setp(ex + 1, ey + 1, 'pk')
            setp(ex + 1, ey - 1, 'y0')
        # outline
        keys = set(px)
        outline = set()
        for (x, y) in keys:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (x + dx, y + dy)
                if q not in keys:
                    outline.add(q)
        for q in outline:
            self.put(q[0], q[1], 'pk')
        for (x, y), c in px.items():
            col = P[c].astype(float)
            if dim:
                col = col * (1 - dim) + P['q4'].astype(float) * dim
            self.put(x, y, col.astype(np.uint8))

    def quantize(self):
        a = self.a.reshape(-1, 3).astype(int)
        d = ((a[:, None, :] - PAL[None, :, :].astype(int)) ** 2).sum(-1)
        self.a = PAL[d.argmin(1)].reshape(self.h, self.w, 3)

    def save(self, path):
        from PIL import Image
        self.quantize()
        Image.fromarray(self.a).save(path)
        cols = len(np.unique(self.a.reshape(-1, 3), axis=0))
        print(path, 'colours used:', cols)

# --- 16-colour game palette (v2+): every image is quantized to these ---
PAL16 = {
    'K': '#0b1020', 'B2': '#1d2a4f', 'B1': '#3b4f80', 'L': '#8a88b4',
    'I': '#7d9ac4', 'S': '#c3d4ea', 'W': '#f4f8fd', 'O': '#eba06a',
    'Q3': '#0a232e', 'Q2': '#174554', 'Q1': '#2b6e7e', 'G2': '#2f421c',
    'G1': '#6f8a3a', 'M': '#4a2f22', 'R': '#d9573a', 'Y': '#f2c46a',
}
P.update({k: hx(v) for k, v in PAL16.items()})
P['qL'] = hx('#2b6e7e')
PAL = np.array([hx(v) for v in PAL16.values()])
