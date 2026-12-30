"""Kalamees v3 animation atlas: angler frames, fish, trees, fire, smoke.
All frames use the shared 16-colour palette. Output: out/anim_atlas.png + out/anim_atlas.json
Every animation is one row of equal-size cells; the angler faces right (mirror for left)."""
import json
import math
import numpy as np
from PIL import Image

PAL = {
    'K': '#0b1020', 'B2': '#1d2a4f', 'B1': '#3b4f80', 'L': '#8a88b4',
    'I': '#7d9ac4', 'S': '#c3d4ea', 'W': '#f4f8fd', 'O': '#eba06a',
    'Q3': '#0a232e', 'Q2': '#174554', 'Q1': '#2b6e7e', 'G2': '#2f421c',
    'G1': '#6f8a3a', 'M': '#4a2f22', 'R': '#d9573a', 'Y': '#f2c46a',
}
RGB = {k: tuple(int(v[i:i + 2], 16) for i in (1, 3, 5)) for k, v in PAL.items()}
# Look overrides: art/ideas.py runs this file with LOOK set to draw graphics ideas (another coat,
# hat, fish colours). Without LOOK every colour is the game's own.
LOOK = globals().get('LOOK') or {}


def lk(key, default):
    return LOOK.get(key, default)


BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


class Cell:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.a = np.zeros((h, w, 4), np.uint8)

    def put(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h:
            if c is None:
                self.a[y, x] = 0
            else:
                self.a[y, x, :3] = RGB[c]
                self.a[y, x, 3] = 255

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h and self.a[y, x, 3]:
            t = tuple(self.a[y, x, :3])
            for k, v in RGB.items():
                if v == t:
                    return k
        return None

    def rect(self, x0, y0, x1, y1, c):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1):
                self.put(x, y, c)

    def stamp(self, x, y, w, c):
        lo = -(w // 2)
        for dy in range(lo, lo + w):
            for dx in range(lo, lo + w):
                self.put(x + dx, y + dy, c)

    def thick(self, pts, w, c):
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
            for i in range(n + 1):
                t = i / max(n, 1)
                self.stamp(round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t), w, c)

    def limb(self, pts, w, c):
        self.thick(pts, w + 2, 'K')
        self.thick(pts, w, c)

    def line(self, x0, y0, x1, y1, c):
        self.thick([(x0, y0), (x1, y1)], 1, c)

    def disc(self, cx, cy, r, c):
        for y in range(int(cy - r - 1), int(cy + r + 2)):
            for x in range(int(cx - r - 1), int(cx + r + 2)):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.put(x, y, c)

    def paste(self, img, x, y):
        """img: RGBA array, pasted with alpha"""
        x, y = int(round(x)), int(round(y))
        h, w = img.shape[:2]
        for j in range(h):
            for i in range(w):
                if img[j, i, 3] and 0 <= x + i < self.w and 0 <= y + j < self.h:
                    self.a[y + j, x + i] = img[j, i]

    def outline(self, c='K'):
        m = self.a[..., 3] > 0
        n = np.zeros_like(m)
        n[1:] |= m[:-1]; n[:-1] |= m[1:]; n[:, 1:] |= m[:, :-1]; n[:, :-1] |= m[:, 1:]
        for y, x in zip(*np.nonzero(n & ~m)):
            self.put(x, y, c)


def rows_to_rgba(rows, legend):
    h, w = len(rows), max(len(r) for r in rows)
    a = np.zeros((h, w, 4), np.uint8)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch in legend and legend[ch]:
                a[y, x, :3] = RGB[legend[ch]]
                a[y, x, 3] = 255
    return a


# ------------------------------------------------------------------ angler
HEAD_R = [  # rows 0-12 of the original right-facing sprite: pompom, hat, face, scarf
    "......WW........",
    ".....WssW.......",
    "....KRRRRK......",
    "...KRRRRRRK.....",
    "..KRRRRRRRRK....",
    "..KmmmmmmmmK....",
    "..KooooooooK....",
    "..KoooooKooK....",
    "..KRoooooooooK..",
    "..KRRoooooooK...",
    "..KRRRRoooK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]
HEAD_BLINK = list(HEAD_R)
HEAD_BLINK[7] = "..KoooooooooK..."[:16]
HEAD_BLINK[7] = "..KooooooooK...."
HEAD_BACK = [
    "......WW........",
    ".....WssW.......",
    "....KRRRRK......",
    "...KRRRRRRK.....",
    "..KRRRRRRRRK....",
    "..KmmmmmmmmK....",
    "..KRRRRRRRRK....",
    ".KoRRRRRRRRoK...",
    "..KRRRRRRRRK....",
    "..KRRRRRRRRK....",
    "...KRRRRRRK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]
HL = {'W': 'W', 's': 'S', 'K': 'K', 'R': 'R', 'm': 'M', 'o': 'O', 'Y': 'Y'}
HEAD_R = lk('head_r', HEAD_R)
HEAD_BLINK = lk('head_blink', HEAD_BLINK)
HEAD_BACK = lk('head_back', HEAD_BACK)
HL = dict(HL, **lk('hl', {}))
CW, CH = 48, 48     # angler cell
CX, FY = 20, 40     # body centre column and boot sole row


def ik(sh, tgt, l1, l2, bend):
    sx, sy = sh
    dx, dy = tgt[0] - sx, tgt[1] - sy
    d = math.hypot(dx, dy)
    d = max(0.01, min(d, l1 + l2 - 0.01))
    a = math.atan2(dy, dx)
    c = (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)
    b = math.acos(max(-1, min(1, c)))
    e = (sx + l1 * math.cos(a + bend * b), sy + l1 * math.sin(a + bend * b))
    h = (sx + d * math.cos(a), sy + d * math.sin(a))
    return e, h


def angler(p):
    """p: dict of pose values. Returns a Cell."""
    c = Cell(CW, CH)
    bob = p.get('bob', 0)
    crouch = p.get('crouch', 0)
    lean = p.get('lean', 0)
    back = p.get('back', False)
    hipy = FY - 8 + crouch
    top = FY - 27 + bob + crouch
    shy = top + 14
    hip_b, hip_f = (CX - 2, hipy), (CX + 1, hipy)
    sh_b, sh_f = (CX - 3 + lean, shy), (CX + 2 + lean, shy)
    if back:
        sh_b, sh_f = (CX - 5, shy), (CX + 4, shy)
        hip_b, hip_f = (CX - 3, hipy), (CX + 2, hipy)
    pre = p.get('pre')
    if pre:
        pre(c)

    def leg(hip, foot, colr):
        kn, ft = ik(hip, foot, 4.5, 4.5, -1 if not back else 1)
        if back:
            kn, ft = ik(hip, foot, 4.5, 4.5, 1 if foot[0] > hip[0] else -1)
        c.limb([hip, kn, ft], 3, colr)
        fx, fy = round(ft[0]), round(ft[1])
        if back:
            c.rect(fx - 2, fy, fx + 2, fy + 1, 'K')
        else:
            c.rect(fx - 2, fy, fx + 3, fy + 1, 'K')
            c.put(fx + 4, fy + 1, 'K')

    def arm(sh, hand, colr, bend=1):
        el, hd = ik(sh, hand, 4.5, 4.5, bend)
        c.limb([sh, el, hd], 2, colr)
        hx, hy = round(hd[0]), round(hd[1])
        c.rect(hx - 1, hy - 1, hx + 1, hy + 1, 'K')
        c.rect(hx - 1, hy - 1, hx, hy, lk('mitt', 'M') if not p.get('mittR') else 'R')
        return hd

    ft_b = p.get('foot_b', (CX - 3, FY - 1))
    ft_f = p.get('foot_f', (CX + 3, FY - 1))
    hd_b = p.get('hand_b', (CX - 5 + lean, shy + 8))
    hd_f = p.get('hand_f', (CX + 5 + lean, shy + 8))
    tool = p.get('tool')
    hd_b = ik(sh_b, hd_b, 4.5, 4.5, p.get('bend_b', 1))[1]
    hd_f = ik(sh_f, hd_f, 4.5, 4.5, p.get('bend_f', 1))[1]
    c.hb, c.hf = hd_b, hd_f
    if tool and p.get('tool_back'):
        tool(c, hd_b, hd_f)
    if not back:
        arm(sh_b, hd_b, lk('coat_d', 'B2'), p.get('bend_b', 1))
    leg(hip_b, ft_b, lk('legs', 'B2'))
    # torso (coat), slightly sheared by lean
    for y in range(shy - 2, hipy + 2):
        f = (hipy - y) / max(1, hipy - shy)
        off = round(lean * f)
        x0, x1 = CX - 5 + off, CX + 5 + off
        for x in range(x0 - 1, x1 + 2):
            c.put(x, y, 'K')
    for y in range(shy - 2, hipy + 1):
        f = (hipy - y) / max(1, hipy - shy)
        off = round(lean * f)
        x0, x1 = CX - 5 + off, CX + 5 + off
        for x in range(x0, x1 + 1):
            col = lk('coat', 'B1')
            if (x == x0 and not back) or y >= hipy - 1 or (back and x == x1):
                col = lk('coat_d', 'B2')
            c.put(x, y, col)
    if back:  # coat seam
        for y in range(shy, hipy - 1):
            c.put(CX, y, lk('coat_d', 'B2'))
    leg(hip_f, ft_f, lk('legs', 'B2'))
    # scarf tail
    tail = p.get('tail', 0)
    tx = CX - 6 + lean
    if not back:
        for dy in range(0, 4):
            sx = tx - (1 if dy >= 2 else 0) - (tail if dy == 3 else 0)
            c.rect(sx - 2, top + 11 + dy, sx + 1, top + 12 + dy, 'K')
        for dy in range(0, 4):
            sx = tx - (1 if dy >= 2 else 0) - (tail if dy == 3 else 0)
            c.rect(sx - 1, top + 11 + dy, sx, top + 11 + dy, lk('scarf', 'Y') if dy < 3 else lk('scarf_end', 'R'))
    head = HEAD_BACK if back else (HEAD_BLINK if p.get('blink') else HEAD_R)
    hrgba = rows_to_rgba(head, HL)
    c.paste(hrgba, CX - 8 + lean + p.get('headx', 0), top + p.get('heady', 0))
    if tool and not p.get('tool_back'):
        if p.get('tool_mid'):
            tool(c, hd_b, hd_f)
    if back:
        arm(sh_b, hd_b, lk('coat', 'B1'), p.get('bend_b', 1))
    arm(sh_f, hd_f, lk('coat', 'B1'), p.get('bend_f', 1))
    if tool and not p.get('tool_back') and not p.get('tool_mid'):
        tool(c, hd_b, hd_f)
    post = p.get('post')
    if post:
        post(c)
    return c


# --------------------------------------------------------------- tools
# The axe's head at three angles, drawn by hand: a turned one gets holes at this size. The edge is always on
# the side the axe swings to. m = where the handle goes through; i, s, w = the steel (LOOK 'axe').
AXE_UP = [".KKKKKK.",
          "KimssswK",
          "KimssswK",
          ".KmKsswK",
          ".KmKKKK."]
AXE_DIAG = ["....KK....",
            "...KimKKK.",
            "..KimssswK",
            "..KmssswK.",
            ".KmKsswK..",
            "KmKKswK...",
            "mK.KwK....",
            "K...K....."]
AXE_BITE = ["....KK....",       # the edge is in the wood
            "...KimKK..",
            "..KimsssK.",
            "..KmsssK..",
            ".KmKssK...",
            "KmKKsK....",
            "mK..K.....",
            "K........."]
AXE_HEAD = {-90: (AXE_UP, 2, 1), -45: (AXE_DIAG, 4, 2), -135: ([''.join(r[9 - y] for r in AXE_DIAG) for y in range(10)], 2, 5)}


def axe_tool(ang, reach, bite=False):
    """The axe held at the front hand, its head reach steps up the handle. ang: where the handle points,
    -45 up ahead, -90 straight up, -135 back over the shoulder. The back hand goes AXE_GAP steps lower."""
    rows, ax, ay = AXE_HEAD[ang]
    rows = AXE_BITE if bite else rows
    ux, uy = AXE_DIR[ang]
    steel = dict(zip('isw', lk('axe', ['I', 'S', 'W'])))

    def f(c, hb, hf):
        gx, gy = round(hf[0]), round(hf[1])
        x0, y0, x1, y1 = gx - ux * (AXE_GAP + 2), gy - uy * (AXE_GAP + 2), gx + ux * reach, gy + uy * reach
        c.thick([(x0, y0), (x1, y1)], 3, 'K')
        c.line(x0, y0, x1, y1, 'M')
        c.paste(rows_to_rgba(rows, dict(steel, K='K', m='M')), x1 - ax, y1 - ay)
    return f


AXE_DIR = {-45: (1, -1), -90: (0, -1), -135: (-1, -1)}
AXE_GAP = 3


def hammer_tool(ang, glow=0):
    """The smith's hammer in the front hand: ang is where the handle points. glow: sparks fly from the iron under it."""
    def f(c, hb, hf):
        a = math.radians(ang)
        ux, uy = math.cos(a), math.sin(a)
        x0, y0, x1, y1 = hf[0] - ux * 2, hf[1] - uy * 2, hf[0] + ux * 7, hf[1] + uy * 7
        c.thick([(x0, y0), (x1, y1)], 3, 'K')
        c.thick([(x1 + uy * 3, y1 - ux * 3), (x1 - uy * 3, y1 + ux * 3)], 5, 'K')
        c.line(x0, y0, x1, y1, 'O')
        c.thick([(x1 + uy * 3, y1 - ux * 3), (x1 - uy * 3, y1 + ux * 3)], 3, 'I')
        c.line(x1 + uy * 3, y1 - ux * 3, x1 - uy * 3, y1 + ux * 3, 'S')
        for x, y, col in SPARKS[glow]:
            c.put(CX + x, FY + y, col)
    return f


SPARKS = [(), ((12, -19, 'W'), (20, -20, 'Y'), (22, -18, 'W'), (13, -22, 'Y'), (19, -23, 'O')),
          ((10, -22, 'Y'), (23, -23, 'O'), (12, -26, 'O'), (21, -27, 'Y'))]


def auger_tool(crank):
    def f(c, hb, hf):
        sx = CX + 9
        c.thick([(sx, FY - 17), (sx, FY + 5)], 3, 'K')
        c.thick([(sx, FY - 17), (sx, FY + 5)], 1, 'I')
        for y in range(FY - 2, FY + 6, 2):     # flighting
            c.put(sx - 1, y, 'S'); c.put(sx + 1, y + 1, 'S')
        # T top + crank bend
        c.thick([(sx - 3, FY - 17), (sx + 3, FY - 17)], 3, 'K')
        c.thick([(sx - 3, FY - 17), (sx + 3, FY - 17)], 1, 'M')
        kx = sx + crank
        c.thick([(sx, FY - 10), (kx, FY - 10), (kx, FY - 12)], 3, 'K')
        c.thick([(sx, FY - 10), (kx, FY - 10), (kx, FY - 12)], 1, 'S')
    return f


def line_tool(to=(CX + 13, FY + 7), extra=None):
    def f(c, hb, hf):
        c.line(hf[0] + 1, hf[1], to[0], to[1], 'S')
        if extra:
            extra(c, hb, hf)
    return f


def spade_tool(ang, length=13, clod=False):
    """A short garden spade held in both hands: ang is where the blade points, clod = earth on it."""
    def f(c, hb, hf):
        a = math.radians(ang)
        ux, uy = math.cos(a), math.sin(a)
        x0, y0 = hb[0] - ux * 3, hb[1] - uy * 3
        x1, y1 = hb[0] + ux * length, hb[1] + uy * length
        c.thick([(x0, y0), (x1, y1)], 3, 'K')
        c.thick([(x1, y1), (x1 + ux * 4, y1 + uy * 4)], 5, 'K')
        c.thick([(x0, y0), (x1, y1)], 1, 'O')
        c.thick([(x1, y1), (x1 + ux * 4, y1 + uy * 4)], 3, 'S')
        c.line(x1, y1, x1 + ux * 4, y1 + uy * 4, 'I')
        if clod:
            c.disc(x1 + ux * 2, y1 - 3, 3.3, 'K')
            c.disc(x1 + ux * 2, y1 - 3, 2.3, 'M')
            c.put(x1 + ux * 2 - 1, y1 - 5, 'G1')
    return f


# ------------------------------------------------------------------ fish
def fish_img(kind, bend=None, flip=False, scale=1.0, cooked=None):
    """Side view fish facing right. bend(x_norm)->dy (pixels). Returns RGBA."""
    if kind == 'perch':
        L, T, H = int(14 * scale), max(3, int(4 * scale)), 3.4 * scale
    elif kind == 'pike':
        L, T, H = int(25 * scale), max(3, int(5 * scale)), 2.4 * scale
    elif kind == 'trout':    # river trout (brown trout): slim, golden sides, dark and red spots
        L, T, H = int(19 * scale), max(3, int(4 * scale)), 2.9 * scale
    elif kind == 'ruff':     # kiisk (Silver, Dec 18): a little perch cousin, speckled, spiny back, big eye
        L, T, H = int(12 * scale), 3, 2.6 * scale
    elif kind == 'bream':    # latikas: deep flat body, humped back, small head, long anal fin, dark fins
        L, T, H = int(18 * scale), max(3, int(5 * scale)), 5.0 * scale
    elif kind == 'zander':   # koha: long like a pike, perch fins, grey with dark bars, glassy eye
        L, T, H = int(23 * scale), max(3, int(5 * scale)), 2.7 * scale
    elif kind == 'grayling': # harjus (Silver, river): slim, silver-grey, a few dark spots, a big sail of a dorsal fin
        L, T, H = int(18 * scale), max(3, int(4 * scale)), 2.5 * scale
    elif kind == 'salmon':   # lohe (Silver, Dec 22: the river's rare big fish): long and deep, bright silver, blue back
        L, T, H = int(44 * scale), max(3, int(8 * scale)), 5.8 * scale   # nearly twice a trout
    elif kind == 'whitefish':   # siig (Silver, Dec 23): slim silver, a grey-green back, a small pointed head
        L, T, H = int(20 * scale), max(3, int(5 * scale)), 2.9 * scale
    elif kind == 'eel':      # angerjas (Silver, Dec 26, the black river): long and thin like a snake, olive over a yellow belly, one fin all round the tail
        L, T, H = int(52 * scale), 3, 1.7 * scale   # its cell is 63 px, draw_sized_fish takes 64
    elif kind == 'wels':     # säga (Silver, Dec 26, the black river): the biggest, a broad flat head with barbels, a long body thinning to a small tail
        L, T, H = int(50 * scale), max(3, int(5 * scale)), 6.2 * scale
    elif kind == 'ide':      # säinas (Dec 26, the lake): a stout carp fish, dark grey back, silver sides with a gold glint, red fins
        L, T, H = int(20 * scale), max(3, int(5 * scale)), 3.9 * scale
    elif kind == 'asp':      # tõugjas (Dec 26, the black river): long, silver, a big mouth that opens upwards, a wide forked tail
        L, T, H = int(29 * scale), max(3, int(7 * scale)), 3.7 * scale
    else:
        L, T, H = 7, 2, 1.6
    fc = lk(kind, {}) if kind in ('perch', 'pike') else {}
    BACK, SIDE = fc.get('back', 'G2'), fc.get('side', 'G1')
    BELLY = fc.get('belly', 'Y' if kind == 'perch' else 'S')
    MARK, FIN = fc.get('mark', 'G2' if kind == 'perch' else 'Y'), fc.get('fin', 'R' if kind == 'perch' else 'M')
    STRIPES = fc.get('stripes', (.3, .48, .66))
    if kind == 'trout':
        BACK, SIDE, BELLY, MARK, FIN = 'G2', 'O', 'Y', 'K', 'M'
    elif kind == 'ruff':
        BACK, SIDE, BELLY, MARK, FIN = 'G2', 'G1', 'S', 'M', 'L'
    elif kind == 'bream':
        BACK, SIDE, BELLY, MARK, FIN = 'M', 'Y', 'S', 'O', 'B2'
    elif kind == 'zander':
        BACK, SIDE, BELLY, MARK, FIN = 'G2', 'I', 'S', 'B1', 'L'
    elif kind == 'grayling':
        BACK, SIDE, BELLY, MARK, FIN = 'B1', 'S', 'W', 'K', 'L'
    elif kind == 'salmon':
        BACK, SIDE, BELLY, MARK, FIN = 'B1', 'S', 'W', 'K', 'B1'
    elif kind == 'whitefish':
        BACK, SIDE, BELLY, MARK, FIN = 'Q1', 'S', 'W', 'I', 'L'
    elif kind == 'eel':
        BACK, SIDE, BELLY, MARK, FIN = 'G2', 'M', 'Y', 'G1', 'G2'
    elif kind == 'wels':
        BACK, SIDE, BELLY, MARK, FIN = 'B2', 'B1', 'L', 'G2', 'B2'
    elif kind == 'ide':
        BACK, SIDE, BELLY, MARK, FIN = 'B2', 'S', 'W', 'Y', 'R'
    elif kind == 'asp':
        BACK, SIDE, BELLY, MARK, FIN = 'B1', 'S', 'W', 'I', 'M'
    big = kind == 'wels' and scale > 1        # the river's picture of it: more of everything, not only longer
    W = L + T + 6 + 5 * big
    Hh = int(H * 2 + 12) + (4 if kind == 'eel' else 14 * big)     # room for its bends, the big one's fins and barbels
    c = Cell(W, Hh)
    cy = Hh // 2
    x0 = T + 2   # body starts after the tail

    def dy(x):
        if not bend:
            return 0
        return int(round(bend((x - 2) / (W - 4))))

    def prof(t):  # half height along body, t 0 tail .. 1 snout
        if kind == 'perch':
            return max(0.8, H * math.sin(math.pi * (0.08 + 0.86 * t)) ** 0.75)
        if kind == 'pike':
            v = 0.9 + (H - 0.9) * min(1, t * 2.2) ** 0.6
            if t > 0.78:
                v *= 1 - (t - 0.78) * 2.6
            return max(0.7, v)
        if kind == 'trout':
            v = H * math.sin(math.pi * (0.1 + 0.8 * t)) ** 0.6
            if t > 0.86:
                v *= 1 - (t - 0.86) * 2.2
            return max(0.8, v)
        if kind == 'ruff':      # big blunt head, body tapers to the tail
            return max(0.8, H * math.sin(math.pi * (0.06 + 0.8 * t)) ** 0.6)
        if kind == 'bream':     # tallest just behind the head, a small pointed snout
            v = H * math.sin(math.pi * (0.04 + 0.9 * t ** 1.15)) ** 0.9
            return max(0.8, v)
        if kind == 'grayling':  # small head, slim body
            v = H * math.sin(math.pi * (0.1 + 0.8 * t)) ** 0.55
            if t > 0.84:
                v *= 1 - (t - 0.84) * 2.4
            return max(0.8, v)
        if kind == 'salmon':    # a full body, a slim tail root, a long tapering head
            v = H * math.sin(math.pi * (0.09 + 0.78 * t)) ** 0.7
            if t > 0.82:
                v *= 1 - (t - 0.82) * 2.4
            return max(1.2, v)
        if kind == 'whitefish':  # an even body, a small head that ends in a point
            v = H * math.sin(math.pi * (0.09 + 0.78 * t)) ** 0.65
            if t > 0.8:
                v *= 1 - (t - 0.8) * 2.9
            return max(0.7, v)
        if kind == 'eel':       # as thick all along, thinning out in the tail, a small pointed head
            v = H * min(1, 0.45 + t * 1.6)
            if t > 0.88:
                v *= 1 - (t - 0.88) * 3.5
            return max(0.7, v)
        if kind == 'wels':      # thickest behind the head, thinning evenly to the tail; a wide blunt snout
            v = H * min(1, 0.2 + t * 1.25)
            if big:                 # a slimmer tail half and a round snout
                v = H * (0.16 + 0.84 * min(1, t / .7) ** 1.25)
                return max(1.4, v * math.sqrt(max(0, 1 - ((t - .7) / .31) ** 2)) ** .8 if t > .7 else v)
            if t > 0.8:
                v *= 1 - (t - 0.8) * 2.2
            return max(1.0, v)
        if kind == 'ide':       # tallest in the middle, a blunt head
            v = H * math.sin(math.pi * (0.07 + 0.82 * t)) ** 0.7
            return max(0.9, v)
        if kind == 'asp':       # a thin tail root, flat along the back, the head tapers late
            v = H * math.sin(math.pi * (0.08 + 0.76 * t)) ** 0.75
            if t > 0.84:
                v *= 1 - (t - 0.84) * 1.9
            return max(1.0, v)
        if kind == 'zander':
            v = 0.9 + (H - 0.9) * min(1, t * 2.0) ** 0.6
            if t > 0.8:
                v *= 1 - (t - 0.8) * 2.2
            return max(0.7, v)
        return max(0.6, H * math.sin(math.pi * (0.1 + 0.8 * t)) ** 0.7)

    for i in range(L):
        t = i / (L - 1)
        x = x0 + i
        hh = prof(t)
        for yy in range(int(math.floor(-hh)), int(math.ceil(hh)) + 1):
            if abs(yy + 0.5 * (yy > 0)) > hh + 0.35:
                continue
            f = (yy + hh) / (2 * hh)
            if cooked:
                col = 'M' if f < 0.3 else ('O' if f < 0.8 else 'Y')
                if cooked == 'burnt':
                    col = 'K' if (i + yy) % 3 else 'M'
                if (i * 5 + yy * 3) % 9 == 0 and cooked != 'burnt':
                    col = 'M'
            elif kind == 'perch':
                col = BACK if f < 0.28 else (SIDE if f < 0.72 else BELLY)
                if 0.28 <= f < 0.72 and i in [int(L * s) for s in STRIPES]:
                    col = MARK
            elif kind == 'pike':
                col = BACK if f < 0.3 else (SIDE if f < 0.74 else BELLY)
                if 0.3 <= f < 0.74 and (i * 3 + yy * 5) % fc.get('spots', 7) == 0 and t < 0.8:
                    col = MARK
            elif kind == 'trout':
                col = BACK if f < 0.34 else ('G1' if f < 0.44 and (i + yy) % 2 else SIDE if f < 0.74 else BELLY)
                if f < 0.62 and t < 0.84 and (i * 5 + yy * 3) % 7 == 0:
                    col = MARK
                elif 0.36 <= f < 0.7 and 0.2 < t < 0.8 and (i * 3 + yy * 7) % 11 == 0:
                    col = 'R'
            elif kind == 'ruff':      # sandy olive with dark speckles all over the back and sides
                col = BACK if f < 0.26 else (SIDE if f < 0.7 else BELLY)
                if f < 0.7 and (i * 2 + yy * 3) % 5 == 0:
                    col = MARK if f >= 0.26 else 'K'
            elif kind == 'bream':     # bronze sides, a dark back, a pale belly; a lateral line
                col = BACK if f < 0.22 else ('O' if f < 0.42 else SIDE if f < 0.8 else BELLY)
                if 0.22 <= f < 0.42 and (i + yy) % 2:
                    col = MARK if f >= 0.3 else BACK
            elif kind == 'zander':    # grey-green back, silver sides with dark saddle bars
                col = BACK if f < 0.3 else (SIDE if f < 0.72 else BELLY)
                if f < 0.7 and 0.12 < t < 0.8 and int(t * 9) % 2 == 1:
                    col = MARK if f >= 0.3 else 'K'
            elif kind == 'grayling':  # dark back, violet-grey sides with lines, a few black spots up front
                col = BACK if f < 0.26 else ('L' if f < 0.4 else SIDE if f < 0.76 else BELLY)
                if 0.4 <= f < 0.76 and yy % 2 == 0 and (i + yy) % 3:
                    col = 'L'
                if 0.3 <= f < 0.6 and t > 0.55 and (i * 3 + yy * 5) % 7 == 0:
                    col = MARK
            elif kind == 'salmon':    # blue back, silver sides with a rosy sheen, a few black spots on top
                col = BACK if f < 0.24 else ('I' if f < 0.38 else SIDE if f < 0.72 else BELLY)
                if 0.5 <= f < 0.62 and 0.15 < t < 0.76 and i % 3:
                    col = 'O'
                if f < 0.42 and 0.2 < t < 0.9 and (i * 3 + yy * 5) % 11 == 0:
                    col = MARK
            elif kind == 'whitefish':  # no spots: a green back over plain silver, big scales glint a little
                col = BACK if f < 0.3 else (SIDE if f < 0.7 else BELLY)
                if 0.3 <= f < 0.7 and t < 0.76 and (i + yy * 2) % 5 == 0:
                    col = MARK
            elif kind == 'eel':
                col = BACK if f < 0.4 else (SIDE if f < 0.7 else BELLY)
                if 0.4 <= f < 0.7 and i % 3 == 0:
                    col = MARK
            elif kind == 'wels':      # no scales: dark, marbled sides over a pale belly
                col = BACK if f < 0.34 else (SIDE if f < 0.72 else BELLY)
                if 0.2 <= f < 0.76 and t < 0.86 and (i // 2 * 5 + yy // 2 * 3) % 7 < 2:
                    col = MARK if f >= 0.34 else SIDE
                if big and 0.3 <= f < 0.38 and i % 4 < 2:       # wet light along the back
                    col = 'I'
                if big and 0.66 <= f < 0.76 and (i // 3 + yy) % 3 == 0:
                    col = 'L'
            elif kind == 'ide':       # dark grey back, silver scales, a few of them gold
                col = BACK if f < 0.24 else ('L' if f < 0.4 else SIDE if f < 0.74 else BELLY)
                if 0.4 <= f < 0.74 and t < 0.78 and (i + yy * 2) % 4 == 0:
                    col = MARK
            elif kind == 'asp':       # blue-grey back, plain silver, a faint line of scales
                col = BACK if f < 0.26 else (MARK if f < 0.4 else SIDE if f < 0.74 else BELLY)
                if 0.4 <= f < 0.74 and t < 0.76 and (i + yy * 2) % 6 == 0:
                    col = MARK
            else:
                col = 'O'
            c.put(x, cy + yy + dy(x), col)
    # tail fork
    tc = FIN if kind in ('perch', 'pike', 'trout', 'ruff', 'bream', 'zander', 'grayling', 'salmon', 'whitefish', 'ide', 'asp', 'eel', 'wels') else 'O'
    if cooked:
        tc = 'M' if cooked != 'burnt' else 'K'
    for k in range(T):
        x = x0 - 1 - k
        spread = 0.6 if kind == 'eel' else min(3.4, 1.6 + k * .5) if kind == 'wels' and scale > 1 else 1.6 if kind == 'wels' else 0.6 + k * (0.85 if kind in ('pike', 'zander') else 1.5 if kind == 'bream' else 1.1)
        for yy in range(-int(spread), int(spread) + 1):
            if kind == 'asp' and not cooked and k > 1 and abs(yy) < (k - 1) * 0.9:      # forked deep
                continue
            if k >= T - 1 and T > 2 and abs(yy) < spread * 0.45:
                continue
            c.put(x, cy + yy + dy(x), 'B1' if kind == 'asp' and not cooked else tc)
    # fins
    if not cooked and kind != 'mini':
        if kind == 'perch':
            for i in range(int(L * .42), int(L * .78)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), FIN if i % 2 else BACK)
                if i % 2:
                    c.put(x, cy - math.ceil(hh) - 2 + dy(x), FIN)
            for i in (int(L * .35), int(L * .55)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy + math.ceil(hh) + 1 + dy(x), FIN)
        elif kind in ('trout', 'salmon', 'whitefish'):
            for i in range(int(L * .42), int(L * .6)):      # dorsal fin in the middle of the back
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), BACK)
                if int(L * .45) <= i < int(L * .55):
                    c.put(x, cy - math.ceil(hh) - 2 + dy(x), BACK)
            x = x0 + int(L * .18)                           # the little adipose fin near the tail
            c.put(x, cy - math.ceil(prof(.18)) - 1 + dy(x), BACK)
            for u in (.24, .5, .76):                        # anal, pelvic and pectoral fins
                x = x0 + int(L * u)
                c.put(x, cy + math.ceil(prof(u)) + 1 + dy(x), FIN)
        elif kind == 'eel':        # the long low fin on the back and under the tail half
            for i in range(0, int(L * .66)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), FIN)
                if i < L * .5:
                    c.put(x, cy + math.ceil(hh) + 1 + dy(x), SIDE)
            x = x0 + int(L * .82)
            c.put(x, cy + math.ceil(prof(.82)) + 1 + dy(x), FIN)
        elif kind == 'wels':       # a tiny dorsal far forward, the long anal fin under the whole rear half, broad pectorals
            for i in range(int(L * .64), int(L * .69)):
                for k2 in range(1, (2 + min(5, 2 * (i - int(L * .64)))) if big else 3):       # the big one's leans back, a point
                    c.put(x0 + i, cy - math.ceil(prof(i / (L - 1))) - k2 + dy(x0 + i), BACK)
            for i in range(0, int(L * .5)):
                x = x0 + i
                for k2 in range(1, 3 + 2 * big):
                    if k2 <= 1 + big or i % 3:
                        c.put(x, cy + math.ceil(prof(i / (L - 1))) + k2 + dy(x), FIN if k2 <= 1 + big else 'M')
            for n, i in enumerate(range(int(L * .7), int(L * .76))):
                x = x0 + i
                for k2 in range(1, 2 + n // 2 + big):
                    c.put(x, cy + math.ceil(prof(i / (L - 1))) + k2 + dy(x), FIN)
        elif kind in ('ide', 'asp'):   # one short, tall dorsal (the asp's stands up in a point) and three red or brown fins below
            a0, a1 = int(L * .42), int(L * .6)
            for i in range(a0, a1):
                x = x0 + i
                hh = prof(i / (L - 1))
                for k2 in range(1, (1 if kind == 'ide' else 2) + 1 + (i - a0) * 2 // (a1 - a0)):
                    c.put(x, cy - math.ceil(hh) - k2 + dy(x), 'B1' if kind == 'asp' else BACK)
            for u in ((.2, .24, .28, .5, .54, .74) if kind == 'ide' else (.2, .23, .26, .3, .5, .53, .74)):
                x = x0 + int(L * u)
                c.put(x, cy + math.ceil(prof(u)) + 1 + dy(x), FIN)
        elif kind == 'ruff':       # one long spiny dorsal, spotted, and the pelvic fins
            for i in range(int(L * .25), int(L * .82)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), 'K' if i % 3 == 0 else FIN)
                if i % 2 and i < L * .68:
                    c.put(x, cy - math.ceil(hh) - 2 + dy(x), FIN)
            for u in (.3, .62):
                x = x0 + int(L * u)
                c.put(x, cy + math.ceil(prof(u)) + 1 + dy(x), FIN)
        elif kind == 'bream':      # a short tall dorsal, a long anal fin under the rear half
            for i in range(int(L * .48), int(L * .62)):
                x = x0 + i
                hh = prof(i / (L - 1))
                for k2 in (1, 2):
                    c.put(x, cy - math.ceil(hh) - k2 + dy(x), FIN)
            for i in range(int(L * .1), int(L * .48)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy + math.ceil(hh) + 1 + dy(x), FIN)
            x = x0 + int(L * .62)
            c.put(x, cy + math.ceil(prof(.62)) + 1 + dy(x), FIN)
        elif kind == 'grayling':   # the flag: a tall, long dorsal, violet with red edge and spots
            a0, a1 = int(L * .3), int(L * .74)
            for i in range(a0, a1):
                x = x0 + i
                hh = prof(i / (L - 1))
                tall = 3 + int(3 * (i - a0) / max(1, a1 - a0 - 1))
                for k2 in range(1, tall + 1):
                    col = 'R' if k2 == tall else ('R' if (i * 2 + k2) % 5 == 0 else 'B2')
                    c.put(x, cy - math.ceil(hh) - k2 + dy(x), col)
            x = x0 + int(L * .16)
            c.put(x, cy - math.ceil(prof(.16)) - 1 + dy(x), BACK)
            for u in (.24, .5, .74):
                x = x0 + int(L * u)
                c.put(x, cy + math.ceil(prof(u)) + 1 + dy(x), 'B1' if u < .7 else FIN)
        elif kind == 'zander':     # spiny first dorsal (spotted), a gap, the soft second one
            for i in range(int(L * .5), int(L * .7)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), 'B1' if i % 2 else FIN)
                if i % 2 == 0:
                    c.put(x, cy - math.ceil(hh) - 2 + dy(x), FIN)
            for i in range(int(L * .22), int(L * .44)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), FIN)
            for u in (.2, .62):
                x = x0 + int(L * u)
                c.put(x, cy + math.ceil(prof(u)) + 1 + dy(x), FIN)
        else:
            for i in range(int(L * .12), int(L * .26)):
                x = x0 + i
                hh = prof(i / (L - 1))
                c.put(x, cy - math.ceil(hh) - 1 + dy(x), BACK)
                c.put(x, cy + math.ceil(hh) + 1 + dy(x), FIN)
            x = x0 + int(L * .55)
            c.put(x, cy + math.ceil(prof(.55)) + 1 + dy(x), FIN)
    c.outline('K')
    # eye + mouth after outline
    ex = x0 + int(L * (0.86 if kind == 'perch' else 0.8 if kind == 'ruff' else 0.87 if kind == 'zander' else 0.92 if kind == 'eel' else 0.9 if kind == 'wels' else 0.84))
    ey = cy - (1 if kind != 'mini' else 0)
    if kind != 'mini':
        eye = {'ruff': 'L', 'bream': 'Y', 'zander': 'S'}.get(kind, fc.get('eye', 'Y'))
        c.put(ex, ey + dy(ex), 'W' if cooked else eye)
        c.put(ex + 1, ey + dy(ex + 1), 'K')
        if kind == 'ruff' and not cooked:     # its big eye
            c.put(ex, ey - 1 + dy(ex), 'L')
        if kind == 'zander':                  # the long mouth with a fang
            for x in range(x0 + int(L * .9), x0 + L):
                c.put(x, cy + 1 + dy(x), 'K')
            if not cooked:
                c.put(x0 + L - 2, cy + 2 + dy(x0 + L - 2), 'W')
        if kind == 'asp':                     # the mouth goes far back and up
            for n, x in enumerate(range(x0 + int(L * .88), x0 + L + 1)):
                c.put(x, cy + 1 - n // 2 + dy(x), 'K')
        if kind == 'wels':                    # the wide mouth, two long barbels from the upper lip, two short ones under the chin
            for x in range(x0 + int(L * .87), x0 + L + 1):
                c.put(x, cy + 2 + dy(x), 'K')
            wx, wy = x0 + L, cy + dy(x0 + L)
            b = 'L' if not cooked else 'M'
            lip = ((0, 0), (1, -1), (2, -1), (3, 0), (3, 1), (3, 2), (2, 3), (2, 4), (1, 5))
            if big:
                lip = ((0, 0), (1, -1), (2, -2), (3, -3), (4, -3), (5, -3), (6, -2), (7, -1), (7, 0), (7, 1), (7, 2), (7, 3), (6, 4), (6, 5), (6, 6), (5, 7), (5, 8), (4, 9), (4, 10), (3, 11))
                for q in range(6):          # and the short ones, longer
                    c.put(wx - 8 - q // 2, wy + 7 + q, b)
                    c.put(wx - 14 - q // 2, wy + 8 + q, b)
            for ox, oy in lip:
                c.put(wx + ox, wy + oy, b)
            for ox, oy in () if big else ((-4, 5), (-5, 6), (-5, 7), (-7, 5), (-8, 6)):
                c.put(wx + ox, wy + oy, b)
        if kind == 'pike':
            for x in range(x0 + int(L * .86), x0 + L):
                c.put(x, cy + 1 + dy(x), 'K')
        gx = x0 + int(L * (0.84 if kind == 'eel' else 0.78 if kind == 'wels' else 0.76))
        c.put(gx, cy + dy(gx), BACK if not cooked else 'M')
        c.put(gx, cy + 1 + dy(gx), BACK if not cooked else 'M')
    a = c.a
    if flip:
        a = a[:, ::-1]
    return a


def trim(a):
    m = a[..., 3] > 0
    ys, xs = np.nonzero(m)
    return a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


# ------------------------------------------------------------- particles
def puff(c, x, y, r, col='S'):
    c.disc(x, y, r, col)


# ----------------------------------------------------------- animations
anims = {}   # name -> (cells list, fw, fh, ms per frame, loop)


def add(name, cells, ms, loop=True, anchor=None):
    anims[name] = dict(cells=[x.a if isinstance(x, Cell) else x for x in cells], ms=ms, loop=loop, anchor=anchor)


ANG = dict(anchor=[CX, FY])


def tween(a, b):
    """The pose halfway from a to b; what isn't a number (a tool, a splash) stays a's."""
    q = dict(a)
    for k in a:
        if k in b and isinstance(a[k], tuple):
            q[k] = tuple((x + y) / 2 for x, y in zip(a[k], b[k]))
        elif k in b and type(a[k]) is int:
            q[k] = math.floor((a[k] + b[k]) / 2 + .5)
    return q


def smooth(poses, loop=True):
    """Twice the frames: a pose halfway to the next one after each (Silver, Dec 29: "work on the animations"). Frame 2k is
    pose k, so game.c's timing stays; a one-shot strip ends on its last pose."""
    return [angler(q) for k, a in enumerate(poses) for q in (a, tween(a, poses[(k + 1) % len(poses)] if loop or k + 1 < len(poses) else a))]


# walk, run, ski and idle: STEPS frames a round
STEPS = 16

# idle: breathing (his hands follow a moment later) + blink + a breath puff that drifts off
PUFF = {14: ((7, -20, 'S'),), 15: ((7, -20, 'S'), (8, -21, 'W')), 0: ((8, -21, 'W'), (9, -21, 'S'), (9, -22, 'S')),
        1: ((9, -22, 'S'), (10, -23, 'S'), (11, -23, 'I')), 2: ((11, -23, 'I'), (12, -24, 'I'))}
idle = []
for k in range(STEPS):
    low = lambda k: 1 if 6 <= k % STEPS <= 11 else 0
    p = dict(bob=low(k), blink=k == 13, tail=1 if k in (6, 7, 8, 9) else 0,
             hand_b=(CX - 5, FY - 5 + low(k - 1)), hand_f=(CX + 5, FY - 5 + low(k - 1)))
    if k in PUFF:
        p['post'] = lambda c, puff=PUFF[k]: [c.put(CX + x, FY + y, col) for x, y, col in puff]
    idle.append(angler(p))
add('idle', idle, 1760 // STEPS, anchor=ANG['anchor'])

# walk: legs, counter-swinging arms, bob, scarf flapping
walk = []
for k in range(STEPS):
    ph = 2 * math.pi * k / STEPS
    fa = math.cos(ph) * 4.2
    fb = -fa
    # a foot lifts while it swings forward (x rising) and is planted while it moves back
    la = max(0, -math.sin(ph)) * 2.2
    lb = max(0, math.sin(ph)) * 2.2
    bob = 1 if abs(math.cos(ph)) > 0.9 else 0
    p = dict(bob=bob, foot_f=(CX + 1 + fa, FY - 1 - la), foot_b=(CX - 1 + fb, FY - 1 - lb),
             hand_f=(CX + 2 + fb * 0.8, FY - 7 + bob - abs(fb) * 0.3), hand_b=(CX - 2 + fa * 0.8, FY - 7 + bob - abs(fa) * 0.3),
             tail=k * 4 // STEPS % 2, lean=0)
    walk.append(angler(p))
add('walk', walk, 720 // STEPS, anchor=ANG['anchor'])

# run (Silver, Dec 23): from the angry bear. Leaning in, long strides with both feet off the ground
# between them, heels kicked up behind, bent arms pumping, the scarf streaming
run = []
for k in range(STEPS):
    ph = 2 * math.pi * k / STEPS
    air = 1 if k * 8 // STEPS % 4 in (1, 2) else 0           # the leap between two steps
    def foot(a):                                # a: this leg's phase; 0 = reaching ahead, pi = pushed off behind
        lift = max(0, -math.sin(a)) * 4.5 + max(0, -math.cos(a)) * 2   # swings through high, heel up behind
        return math.cos(a) * 6.5, lift + air
    (xf, lf), (xb, lb) = foot(ph), foot(ph + math.pi)
    sw = math.cos(ph) * 5
    run.append(angler(dict(bob=-air, lean=3, foot_f=(CX + 1 + xf, FY - 1 - lf), foot_b=(CX - 1 + xb, FY - 1 - lb),
                           hand_f=(CX + 6 - sw, FY - 11 - air - max(0, -sw) * 0.6), hand_b=(CX + 2 + sw, FY - 11 - air - max(0, sw) * 0.6),
                           bend_f=1, bend_b=1, tail=2 + k * 4 // STEPS % 2)))
add('run', run, 560 // STEPS, anchor=ANG['anchor'])

# chop: 16 frames, 75 ms; impact on frame 10 (game.c CHOP_LEAD). Pull the axe out, up, back over the shoulder,
# a short wait there, then the blow into the trunk, where it stays a moment. hand: the front one, on the handle.
CH_POSES = [
    dict(hand=(CX + 5, FY - 13), axe=-45, lean=0),
    dict(hand=(CX + 6, FY - 15), axe=-45, lean=0),
    dict(hand=(CX + 7, FY - 15), axe=-90, lean=0),
    dict(hand=(CX + 3, FY - 17), axe=-90, lean=0),
    dict(hand=(CX - 3, FY - 15), axe=-135, lean=-1, bend_f=-1),
    dict(hand=(CX - 3, FY - 15), axe=-135, lean=-1, bend_f=-1, bob=1),
    dict(hand=(CX - 4, FY - 14), axe=-135, lean=-1, bend_f=-1, bob=1),
    dict(hand=(CX - 4, FY - 15), axe=-135, lean=-2, bend_f=-1),
    dict(hand=(CX + 7, FY - 16), axe=-90, lean=1, swish=True),
    dict(hand=(CX + 6, FY - 14), axe=-45, lean=1),
    dict(hand=(CX + 4, FY - 11), axe=-45, lean=1, bob=1, bite=True),
    dict(hand=(CX + 4, FY - 11), axe=-45, lean=2, bob=1, bite=True),
    dict(hand=(CX + 4, FY - 11), axe=-45, lean=1, bob=1, bite=True),
    dict(hand=(CX + 4, FY - 11), axe=-45, lean=1, bob=1, bite=True),
    dict(hand=(CX + 4, FY - 11), axe=-45, lean=1, bite=True),
    dict(hand=(CX + 4, FY - 12), axe=-45, lean=0, bite=True),
]
CHIPS = {10: ((14, -21, 'O'), (15, -22, 'Y'), (12, -23, 'O'), (17, -20, 'W'), (16, -24, 'S')),
         11: ((13, -23, 'O'), (17, -23, 'Y'), (11, -25, 'O'), (18, -19, 'W'), (17, -26, 'S')),
         12: ((12, -26, 'O'), (18, -24, 'Y'), (10, -27, 'O'), (19, -18, 'S'), (17, -28, 'W')),
         13: ((11, -27, 'O'), (19, -22, 'Y'), (20, -15, 'S'))}
chop = []
for k, q in enumerate(CH_POSES):
    q = dict(q)
    ang, (hx, hy) = q.pop('axe'), q.pop('hand')
    ux, uy = AXE_DIR[ang]
    q.update(hand_f=(hx, hy), hand_b=(hx - ux * AXE_GAP, hy - uy * AXE_GAP), foot_f=(CX + 4, FY - 1), foot_b=(CX - 4, FY - 1),
             tool=axe_tool(ang, 8 if ang == -90 else 6, q.pop('bite', False)))
    if q.pop('swish', False):                                  # the blade's way over his head
        q['pre'] = lambda c: [c.put(CX + x, FY + y, lk('axe', ['I', 'S', 'W'])[i]) for x, y, i in
                              ((-9, -25, 0), (-8, -27, 0), (-6, -29, 0), (-5, -30, 1), (-3, -31, 1), (-2, -31, 1), (0, -31, 1), (1, -31, 2), (2, -31, 2), (3, -30, 2), (4, -30, 2))]
    q['tool_back' if ang == -135 else 'tool_mid'] = True       # over the shoulder it is behind him
    if k in CHIPS:
        q['post'] = lambda c, ch=CHIPS[k]: [c.put(CX + x, FY + y, col) for x, y, col in ch]
    chop.append(angler(q))
add('chop', chop, 75, anchor=ANG['anchor'])

# climb: back view, 4 poses
climb = []
for k in range(4):
    up = k in (0, 1)
    s = 1 if k % 2 == 0 else 0
    lh = FY - 30 if up else FY - 26
    rh = FY - 26 if up else FY - 30
    p = dict(back=True, hand_b=(CX - 4, lh + s), hand_f=(CX + 4, rh + s), bend_b=-1, bend_f=1,
             foot_b=(CX - 3, FY - 1 - (3 if not up else 0)), foot_f=(CX + 3, FY - 1 - (3 if up else 0)), bob=s)
    climb.append(p)
add('climb', smooth(climb), 75, anchor=ANG['anchor'])

# drill: 8 frames of cranking the auger + ice shavings
drill = []
for k in range(8):
    crank = [4, 3, 0, -3, -4, -3, 0, 3][k]
    down = 1 if k in (2, 3, 6, 7) else 0
    shav = [((CX + 6, FY + 1), (CX + 13, FY)), ((CX + 5, FY), (CX + 14, FY)), ((CX + 5, FY - 1), (CX + 14, FY + 1)), ((CX + 6, FY - 1), (CX + 13, FY)),
            ((CX + 7, FY), (CX + 12, FY - 1)), ((CX + 6, FY), (CX + 14, FY - 1)), ((CX + 4, FY), (CX + 15, FY)), ((CX + 4, FY + 1), (CX + 15, FY + 1))][k]
    p = dict(bob=down, hand_b=(CX + 6, FY - 17 + down), hand_f=(CX + 9 + crank, FY - 12 + down),
             foot_f=(CX + 4, FY - 1), foot_b=(CX - 3, FY - 1), tool=auger_tool(crank), tool_mid=True, lean=1,
             post=lambda c, sh=shav: [c.put(x, y, 'W') for (x, y) in sh] + [c.put(sh[0][0] - 1, sh[0][1] + 1, 'S')])
    drill.append(angler(p))
add('drill', drill, 55, anchor=ANG['anchor'])

# set line: crouch and lower the line (one-shot, 5 frames)
setl = []
for k in range(5):
    d = [0, 2, 4, 5, 5][k]
    p = dict(crouch=min(3, k + 1), foot_f=(CX + 5, FY - 1), foot_b=(CX - 4, FY - 1), lean=1 + (k > 1),
             hand_b=(CX + 3, FY - 15 + min(3, k + 1)), hand_f=(CX + 8, FY - 15 + d),
             tool=line_tool((CX + 13, FY + 7)) if k >= 1 else None)
    setl.append(p)
add('setline', smooth(setl, False), 60, loop=False, anchor=ANG['anchor'])

# pull: crouched hand-over-hand, 4 frames loop
pull = []
for k in range(4):
    hi = k in (0, 1)
    p = dict(crouch=3, foot_f=(CX + 5, FY - 1), foot_b=(CX - 4, FY - 1), lean=1 - (k == 1),
             hand_f=(CX + 7, FY - 20 if hi else FY - 13), hand_b=(CX + 5, FY - 13 if hi else FY - 20),
             tool=line_tool((CX + 13, FY + 7)), bob=k % 2)
    pull.append(p)
add('pull', smooth(pull), 65, anchor=ANG['anchor'])


# dig: one worm out of the compost pile (Silver, Dec 23: "a quick dig animation for each worm"). Stab the
# spade in, press, lever up a clod, toss it, and there it is, held up. 7 frames, one-shot (tune worm_ms).
RGB.setdefault('P', (0xc4, 0x78, 0x80))      # the worms' pink, as in the soil (ground_rich.py)


def dig_bits(bits, worm=0):
    def f(c):
        for x, y, col in bits:
            c.put(CX + x, FY + y, col)
        if worm:                             # the spade stands in the heap, the worm dangles from the front mitt
            c.thick([(CX + 14, FY - 17), (CX + 16, FY - 5)], 3, 'K')
            c.thick([(CX + 14, FY - 17), (CX + 16, FY - 5)], 1, 'O')
            x, y = round(c.hf[0]) + 1, round(c.hf[1]) + 2
            pts = [((0, 0), (1, 1), (1, 2), (0, 3), (0, 4), (1, 5)), ((0, 0), (0, 1), (-1, 2), (-1, 3), (0, 4), (1, 4))][worm - 1]
            for col, off in (('K', ((-1, 0), (1, 0), (0, 1))), ('P', ((0, 0),))):
                for dx, dy in pts:
                    for ox, oy in off:
                        c.put(x + dx + ox, y + dy + oy, col)
    return f


dig = []
for hb, hf, ang, cr, ln, clod, bits, worm in (
        ((-1, -13), (6, -11), 20, 0, 0, False, (), 0),
        ((2, -11), (8, -8), 34, 1, 2, False, ((17, -5, 'M'), (13, -4, 'M')), 0),
        ((4, -9), (9, -5), 36, 2, 3, False, ((19, -6, 'M'), (12, -5, 'O'), (15, -8, 'M'), (21, -3, 'G1')), 0),
        ((2, -9), (9, -10), 6, 2, 1, True, ((14, -3, 'M'), (19, -4, 'M')), 0),
        ((2, -12), (8, -15), -22, 1, 0, False, ((19, -24, 'M'), (20, -24, 'M'), (22, -21, 'M'), (17, -27, 'G1'), (24, -25, 'O'), (20, -23, 'M')), 0),
        ((-4, -6), (8, -20), 0, 0, 0, False, ((24, -12, 'M'), (21, -9, 'M')), 1),
        ((-4, -6), (8, -21), 0, 0, 0, False, (), 2)):
    at = lambda q: (CX + q[0], FY + q[1])
    dig.append(angler(dict(hand_b=at(hb), hand_f=at(hf), crouch=cr, lean=ln, foot_f=(CX + 4, FY - 1), foot_b=(CX - 4, FY - 1),
                           tool=None if worm else spade_tool(ang, 13, clod), post=dig_bits(bits, worm))))
add('dig', dig, 90, loop=False, anchor=ANG['anchor'])


# jig: sitting on the sled (game.c draws it under him) facing the hole, a short rod held out, the tip
# jigs (4 frames; the game steps them every 350 ms in time with the lure: low, mid, high, mid). The line
# drops to the hole at CX + 12 (game.c jig_start puts the angler 12 px from the hole).
def jig_rod(lift):
    def f(c, hb, hf):
        tip = (CX + 12, FY - 14 - lift)
        c.thick([(hf[0] + 1, hf[1]), tip], 1, 'O')
        c.line(CX + 12, tip[1] + 1, CX + 12, FY + 7, 'S')
    return f


jig = []
for k in range(4):
    lift = [0, 2, 4, 2][k]
    p = dict(crouch=4, lean=1, bob=1 if k == 0 else 0, foot_b=(CX + 5, FY - 1), foot_f=(CX + 7, FY - 1),
             hand_b=(CX + 6, FY - 10), hand_f=(CX + 8, FY - 11 - lift // 2), tool=jig_rod(lift))
    jig.append(angler(p))
add('jig', jig, 350, anchor=ANG['anchor'])


# Kirp (jigging) catch (Silver, Dec 18: jigging and the und each land a fish their own way). Still
# sitting on the sled: strike, the short rod bends hard toward the hole, reel, then lift it out.
# 6 frames, one-shot over the 1.04 s landing; the und keeps 'pull' (hand over hand).
def bent_rod(ang, bend, length=11, lift=0, splash=0):
    def f(c, hb, hf):
        x0, y0 = hf[0] + 1, hf[1]
        pts = []
        for i in range(length + 1):
            t = i / length
            a = math.radians(ang + bend * t * t)
            pts.append((x0 + i * math.cos(a), y0 + i * math.sin(a)))
        c.thick(pts, 1, 'O')
        tip = pts[-1]
        hole = (CX + 12, FY + 7 - lift)
        c.line(tip[0], tip[1] + 1, hole[0], hole[1], 'W')     # a taut line shows white
        for k in range(splash):
            c.put(CX + 9 + k * 3, FY + 4 - (k % 2), 'W' if k % 2 else 'S')
    return f


# While the fish is on, the first four are how hard it pulls (Dec 26), 0 lightly to 3 leaning back with all
# his weight. They have no rod: game.c draws it (draw_rod), bent as far as the pull meter is full. Their front
# hands are HOOK_HAND there.
jig_hook = []
JH = [   # (back hand, front hand, lean, bob, front foot, rod: angle, bend, line lift, splash)
    ((CX + 6, FY - 11), (CX + 9, FY - 15), 1, 0, 7, None),
    ((CX + 5, FY - 11), (CX + 8, FY - 14), 0, 0, 7, None),
    ((CX + 4, FY - 10), (CX + 7, FY - 13), -1, 0, 8, None),
    ((CX + 2, FY - 10), (CX + 5, FY - 13), -3, 1, 9, None),
    ((CX + 5, FY - 18), (CX + 7, FY - 21), 1, 0, 7, (-75, 65, 3, 2)),      # lift
    ((CX + 4, FY - 21), (CX + 6, FY - 24), 1, 0, 7, (-85, 50, 6, 3)),      # out of the hole
]
for hb, hf, lean, bob, foot, rod in JH:
    jig_hook.append(angler(dict(crouch=4, lean=lean, bob=bob, foot_b=(CX + 5, FY - 1), foot_f=(CX + foot, FY - 1),
                                hand_b=hb, hand_f=hf, tool=rod and bent_rod(rod[0], rod[1], lift=rod[2], splash=rod[3]))))
add('jig_hook', jig_hook, 173, loop=False, anchor=ANG['anchor'])


# Fish in hand (Silver: one shared animation for every species): 'hold' is the angler with the raised
# hand, and hang_<kind> is only that kind's fish (head up, wiggling) in the same place, cut to its box.
# game.c draws the fish over the angler. A hang's anchor is where its box sits in the 48x48 cell.
HOLD_POSES = [dict(hand_f=(CX + 10, FY - 24), hand_b=(CX - 4, FY - 17), lean=0, bob=k % 2,
                   foot_f=(CX + 3, FY - 1), foot_b=(CX - 3, FY - 1)) for k in range(4)]
add('hold', [angler(q) for q in HOLD_POSES], 160, anchor=ANG['anchor'])


def hold_with(fish4):
    """fish4: 4 RGBA pictures (head up). The angler holding each, as in the old hold_<kind>."""
    out = []
    for q, f in zip(HOLD_POSES, fish4):
        def post(c, f=f):
            hx, hy = round(c.hf[0]), round(c.hf[1])
            c.paste(f, hx - f.shape[1] // 2, hy - 1)
            c.rect(hx - 1, hy - 1, hx + 1, hy + 1, 'K'); c.rect(hx - 1, hy - 1, hx, hy, 'M')
        out.append(angler(dict(q, post=post)))
    return out


def hang_of(fish4):
    bare = anims['hold']['cells']
    full = [x.a for x in hold_with(fish4)]
    key = [np.where(f[..., 3:] > 0, np.array([255, 0, 255, 255], np.uint8), 0).astype(np.uint8) for f in fish4]
    mask = [x.a for x in hold_with(key)]      # a one-colour fish, so fish pixels that match the coat are kept too
    diff = [np.where((np.any(m != b, axis=2))[..., None], f, 0).astype(np.uint8) for f, m, b in zip(full, mask, bare)]
    m = np.any([d[..., 3] > 0 for d in diff], axis=0)
    ys, xs = np.nonzero(m)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return [d[y0:y1, x0:x1] for d in diff], [int(x0), int(y0)]


def hold_fish(kind):
    out = []
    for k in range(4):
        amp = [2, 0, -2, 0][k]
        out.append(trim(np.rot90(fish_img(kind, scale={'salmon': .55, 'asp': .72, 'eel': .52, 'wels': .5}.get(kind, 1.0), bend=lambda u, a=amp: a * (1 - u) ** 2), 1)))
    return out


def idea_fish(name):
    """The picked graphics idea for roach / burbot (art/ideas/chosen.json), its first 4 swim frames,
    head up. None when no idea is picked."""
    import os
    art = os.path.join(os.path.dirname(os.path.abspath(globals().get('__file__') or 'anim.py')), '..')
    try:
        iid = json.load(open(os.path.join(art, 'ideas', 'chosen.json'))).get(name)
        m = json.load(open(os.path.join(art, 'ideas', iid + '.json')))['anims'][name + '_swim']
        a = np.array(Image.open(os.path.join(art, 'ideas', iid + '.png')).convert('RGBA'))
    except (OSError, TypeError, KeyError, ValueError):
        return None
    return [trim(np.rot90(a[m['y']:m['y'] + m['h'], k * m['w']:(k + 1) * m['w']], 1)) for k in range(4)]


HANG_KINDS = ['perch', 'pike', 'trout', 'ruff', 'bream', 'zander', 'roach', 'burbot', 'grayling', 'salmon', 'whitefish', 'ide', 'asp', 'eel', 'wels']


def add_hangs():
    for kind in HANG_KINDS:
        fish4 = idea_fish(kind) if kind in ('roach', 'burbot') else hold_fish(kind)
        if fish4 is None:
            fish4 = hold_fish('perch' if kind == 'roach' else 'pike')
        cells, at = hang_of(fish4)
        add('hang_' + kind, cells, 160, anchor=at)


# cook: hold a pan into the firebox, fish flips. 8 frames loop
def cook_frames(burnt=False):
    out = []
    for k in range(8):
        shake = [0, 1, 0, 1, -2, -1, 0, 0][k]
        fly = [0, 0, 0, 0, 3, 6, 3, 0][k]

        def tool(c, hb, hf, k=k, shake=shake, fly=fly):
            x0, y0 = hf[0] + 1, hf[1]
            c.thick([(x0, y0), (x0 + 4, y0 + shake * 0.5)], 3, 'K')
            c.thick([(x0, y0), (x0 + 4, y0 + shake * 0.5)], 1, 'M')
            px, py = x0 + 5, round(y0 + shake * 0.5)
            fi = fish_img('mini', cooked='burnt' if burnt and k > 3 else 'brown' if k > 2 else 'raw')
            fi = trim(fi)
            if fly == 6:
                fi = trim(np.rot90(fi, 1 if k % 2 else 3))
            elif fly:
                fi = fi[::-1] if k == 6 else fi
            c.paste(fi, px + 1, py - fi.shape[0] - fly)
            c.rect(px - 1, py, px + 10, py + 2, 'K')
            c.rect(px, py, px + 9, py + 1, 'L')
            c.rect(px + 1, py + 1, px + 8, py + 1, 'B1')
            # sizzle / smoke
            col = 'B1' if burnt and k > 3 else 'S'
            for i, (dx, dy) in enumerate(((2, -4), (6, -6), (9, -3), (4, -8), (1, -7))):
                yy = py + dy - ((k + i * 3) % 6)
                if (k + i) % 3 != 0:
                    c.put(px + dx + ((k + i) % 2), yy, col)
                    if burnt and k > 3:
                        c.put(px + dx + 1, yy - 1, 'B2')
        p = dict(hand_f=(CX + 7, FY - 17 + (shake > 0)), hand_b=(CX + 4, FY - 15), lean=1,
                 foot_f=(CX + 4, FY - 1), foot_b=(CX - 3, FY - 1), tool=tool, bob=0)
        out.append(angler(p))
    return out


add('cook', cook_frames(False), 170, anchor=ANG['anchor'])
add('cook_burn', cook_frames(True), 170, anchor=ANG['anchor'])


# soup (Silver, Dec 20): a pot held over the fire, stirred with a ladle; it bubbles and steams,
# a fish tail turns in it. 8 frames loop.
def soup_frames():
    out = []
    for k in range(8):
        sx, sy = [(0, 0), (1, 0), (2, 1), (1, 1), (0, 1), (-1, 1), (-1, 0), (0, 0)][k]   # the stirring hand

        def pot(c, hb, hf, k=k):
            x0, y0 = CX + 10, FY - 16            # pot: x0..x0+10, rim at y0
            c.rect(x0, y0, x0 + 10, y0 + 7, 'K')
            c.rect(x0 + 1, y0 + 1, x0 + 9, y0 + 6, 'B1')
            c.rect(x0 + 1, y0 + 4, x0 + 9, y0 + 4, 'L')          # a shine band
            c.rect(x0 - 1, y0, x0 + 11, y0, 'K')                 # rim
            c.rect(x0 + 1, y0 + 1, x0 + 9, y0 + 1, 'Q1')         # the soup
            for i in range(3):                                   # bubbles
                bx = x0 + 2 + (k * 3 + i * 4) % 7
                if (k + i) % 2:
                    c.put(bx, y0 + 1, 'S')
            if k in (2, 3, 4):                                   # a fish tail turns over
                c.put(x0 + 3 + k, y0 - 1, 'O'); c.put(x0 + 4 + k, y0 - 2, 'O')
            c.rect(hb[0], hb[1], x0, y0 + 2, 'K')                # the back hand holds the handle
            for i, (dx, dy) in enumerate(((2, -3), (5, -5), (8, -3), (4, -8), (7, -9))):   # steam
                yy = y0 + dy - ((k + i * 3) % 6)
                if (k + i) % 3:
                    c.put(x0 + dx + ((k + i) % 2), yy, 'W' if i % 2 else 'S')

        def ladle(c, hb, hf, k=k):
            x, y = round(hf[0]), round(hf[1])
            c.thick([(x, y), (x + 4, y + 5)], 1, 'M')            # handle down into the pot
            c.put(x + 4, y + 6, 'L'); c.put(x + 5, y + 6, 'L')

        def tool(c, hb, hf, pot=pot, ladle=ladle):
            pot(c, hb, hf)
            ladle(c, hb, hf)
        p = dict(hand_f=(CX + 9 + sx, FY - 19 + sy), hand_b=(CX + 8, FY - 13), lean=1,
                 foot_f=(CX + 4, FY - 1), foot_b=(CX - 3, FY - 1), tool=tool, bob=0, blink=k == 5)
        out.append(angler(p))
    return out


add('soup', soup_frames(), 170, anchor=ANG['anchor'])


# distil (Silver, Dec 20): tip potatoes into the still, one, two, three, then a drop runs from
# its spout into a bottle in the back hand. 8 frames, one-shot (1.6 s).
def still_frames():
    SPUD = rows_to_rgba([".kkk.", "kooyk", "komok", "koook", ".kkk."], dict(k='K', m='M', o='O', y='Y'))
    out = []
    for k in range(8):
        if k < 6:                                    # three tosses, 2 frames each: lift, throw
            up = k % 2 == 0
            hf = (CX + 5, FY - 13) if up else (CX + 9, FY - 21)
        else:
            hf = (CX + 7, FY - 17)

        def post(c, k=k, hf=hf):
            if k < 6:
                if k % 2 == 0:
                    c.paste(SPUD, round(c.hf[0]) - 1, round(c.hf[1]) - 5)
                else:
                    c.paste(SPUD, CX + 12 + k // 2, FY - 28 + k)       # flying in
            if k >= 5:                                               # drops into the bottle
                bx, by = CX + 11, FY - 13
                c.rect(bx, by, bx + 3, by + 6, 'K'); c.rect(bx + 1, by + 1, bx + 2, by + 5, 'S')
                c.rect(bx + 1, by + 4 - (k - 5), bx + 2, by + 5, 'I')
                c.put(bx + 1, by - 1, 'K'); c.put(bx + 2, by - 1, 'K')
                c.put(bx + 2, by - 3 - (k % 2) * 2, 'I')             # the drip
        p = dict(hand_f=hf, hand_b=(CX + 9, FY - 14) if k >= 5 else (CX + 3, FY - 13), lean=1,
                 foot_f=(CX + 4, FY - 1), foot_b=(CX - 3, FY - 1), post=post, crouch=1 if k % 2 == 0 and k < 6 else 0)
        out.append(angler(p))
    return out


add('still', still_frames(), 200, loop=False, anchor=ANG['anchor'])


# smoke (Silver, Dec 20): reach up and hang the fish on the smokehouse hook by its tail, then
# fan the fire low down; smoke curls up past it. 8 frames, one-shot (2.7 s).
def smoke_frames():
    FISH = trim(np.rot90(fish_img('mini', cooked='raw'), 1))      # head down, hung by the tail
    out = []
    for k in range(8):
        hf = [(CX + 5, FY - 16), (CX + 7, FY - 24), (CX + 8, FY - 29), (CX + 8, FY - 29),
              (CX + 7, FY - 22), (CX + 8, FY - 12), (CX + 9, FY - 10), (CX + 8, FY - 12)][k]

        def post(c, k=k):
            hx, hy = CX + 11, FY - 37                                 # the hook
            c.put(hx, hy, 'K'); c.put(hx, hy + 1, 'L'); c.put(hx + 1, hy + 2, 'L')
            if k < 3:
                c.paste(FISH, round(c.hf[0]) - FISH.shape[1] // 2, round(c.hf[1]) - 2)
            else:
                c.paste(FISH, hx - FISH.shape[1] // 2 + 1, hy + 3)
            if k >= 4:                                                # smoke curling up
                for i in range(4):
                    yy = FY - 10 - ((k - 4) * 4 + i * 6) % 22
                    xx = hx + 2 + (1 if (yy // 3 + i) % 2 else -1)
                    c.put(xx, yy, 'L' if i % 2 else 'S')
        p = dict(hand_f=hf, hand_b=(CX + 2, FY - 14), lean=1, crouch=1 if k >= 5 else 0,
                 foot_f=(CX + 4, FY - 1), foot_b=(CX - 3, FY - 1), post=post)
        out.append(angler(p))
    return out


add('smoke_hang', smoke_frames(), 340, loop=False, anchor=ANG['anchor'])

# add a log: crouch, swing, toss (6 frames, one-shot)
LOG = trim(np.array(Image.open('out/i_log.png').convert('RGBA')))
logs = []
for k in range(6):
    cr = [1, 3, 3, 2, 1, 0][k]
    hand = [(CX + 3, FY - 12), (CX + 1, FY - 9), (CX + 6, FY - 14), (CX + 9, FY - 17), (CX + 8, FY - 16), (CX + 5, FY - 18)][k]

    def post(c, k=k, hand=hand):
        if k <= 2:
            c.paste(LOG, round(c.hf[0]) - 4, round(c.hf[1]) - 4)
        elif k == 3:
            c.paste(LOG, CX + 14, FY - 21)
        elif k == 4:
            c.paste(LOG, CX + 21, FY - 18)
            for x, y in ((CX + 24, FY - 22), (CX + 27, FY - 20)):
                c.put(x, y, 'Y')
        else:
            for x, y, col in ((CX + 25, FY - 24, 'Y'), (CX + 28, FY - 21, 'O'), (CX + 22, FY - 26, 'Y')):
                c.put(x, y, col)
    p = dict(crouch=cr, hand_f=hand, hand_b=(hand[0] - 3, hand[1] + 1), lean=1 + (k in (1, 2)),
             foot_f=(CX + 4, FY - 1), foot_b=(CX - 3, FY - 1), post=post)
    logs.append(p)
add('addlog', smooth(logs, False), 55, loop=False, anchor=ANG['anchor'])

# eat: hand to mouth with a cooked piece, chew (6 frames one-shot)
eat = []
COOKED = trim(fish_img('mini', cooked='brown'))
for k in range(6):
    hand = [(CX + 5, FY - 16), (CX + 6, FY - 21), (CX + 6, FY - 21), (CX + 6, FY - 21), (CX + 6, FY - 20), (CX + 5, FY - 16)][k]

    def post(c, k=k, hand=hand):
        if k < 5:
            piece = COOKED if k < 2 else COOKED[:, :max(3, COOKED.shape[1] - (k - 1) * 3)]
            c.paste(piece, round(c.hf[0]) - 1, round(c.hf[1]) - 4)
        if k in (2, 4):
            c.put(CX + 6, FY - 15, 'O'); c.put(CX + 8, FY - 13, 'O')
    p = dict(hand_f=hand, heady=1 if k in (2, 4) else 0, bob=1 if k in (3,) else 0,
             foot_f=(CX + 3, FY - 1), foot_b=(CX - 3, FY - 1), post=post)
    eat.append(p)
add('eat', smooth(eat, False), 80, loop=False, anchor=ANG['anchor'])


# shoot (Silver, Dec 18): side-on, bow in the front hand, draw the string to the chest, loose, follow
# through (7 frames, one-shot). The arrow leaves on frame 5; game.c flies it from there.
def bow_tool(bulge, draw, arrow):
    def f(c, hb, hf):
        bx, by = hf[0] + 1, hf[1]
        pts = [(bx + bulge * (1 - (t / 7) ** 2), by + t) for t in range(-7, 8)]
        c.thick(pts, 3, 'K')
        c.thick(pts, 1, 'O')
        c.put(bx, by - 7, 'Y'); c.put(bx, by + 7, 'Y')
        nx, ny = (hb[0] + 1, hb[1]) if draw else (bx - 1, by)
        c.line(bx, by - 6, nx, ny, 'W')
        c.line(bx, by + 6, nx, ny, 'W')
        if arrow:
            ax0, ax1 = round(nx), round(bx + 5)
            c.line(ax0, round(ny), ax1, round(ny), 'Y')
            c.put(ax1 + 1, round(ny), 'S'); c.put(ax1, round(ny) - 1, 'S'); c.put(ax1, round(ny) + 1, 'S')
            c.put(ax0, round(ny) - 1, 'R'); c.put(ax0 + 1, round(ny) - 1, 'R'); c.put(ax0, round(ny) + 1, 'R')
    return f


shoot = []
SH_POSES = [  # hand_f (bow), hand_b (string), bulge, drawn, arrow on the string, lean
    ((CX + 8, FY - 15), (CX + 5, FY - 14), 2, False, True, 0),
    ((CX + 9, FY - 16), (CX + 5, FY - 15), 2, True, True, 0),
    ((CX + 10, FY - 16), (CX + 3, FY - 16), 2, True, True, -1),
    ((CX + 11, FY - 16), (CX + 1, FY - 16), 3, True, True, -1),
    ((CX + 11, FY - 16), (CX - 1, FY - 16), 3, True, True, -1),
    ((CX + 11, FY - 16), (CX - 4, FY - 18), 1, False, False, -1),
    ((CX + 9, FY - 15), (CX - 1, FY - 12), 2, False, False, 0),
]
for k, (hf, hb, bulge, drawn, arrow, lean) in enumerate(SH_POSES):
    p = dict(hand_f=hf, hand_b=hb, lean=lean, foot_f=(CX + 4, FY - 1), foot_b=(CX - 4, FY - 1),
             tool=bow_tool(bulge, drawn, arrow), bend_b=-1)
    if k == 5:
        p['post'] = lambda c: [c.put(x, FY - 16, 'S') for x in (CX + 18, CX + 20, CX + 23)]
    shoot.append(angler(p))
add('shoot', shoot, 110, loop=False, anchor=ANG['anchor'])

# sit (Silver, Dec 18): on the little bench by the fire after standing still a moment; hips on the
# seat (5 px up), boots forward, mittens held out to the fire, rubbed now and then; breathing, a blink
sit = []
for k in range(8):
    rub = k in (2, 3)
    p = dict(crouch=3, lean=2, bob=1 if k in (4, 5, 6) else 0, blink=k == 7,
             foot_f=(CX + 6, FY - 1), foot_b=(CX + 4, FY - 1),
             hand_f=(CX + 10, FY - 11 + (1 if k == 3 else 0)), hand_b=(CX + 9 - (1 if rub else 0), FY - 10 - (1 if k == 2 else 0)))
    sit.append(angler(p))
add('sit', sit, 260, anchor=ANG['anchor'])

# sauna (Silver, Dec 27: "swap to sauna towel not in full clothes when sitting in sauna"): the same seat, bare but for a towel round
# the hips and his hat, hands on his knees. He breathes, blinks, and wipes his brow.
def bather(p):
    c = Cell(CW, CH)
    crouch, lean, bob = p['crouch'], p['lean'], p['bob']
    hipy, top = FY - 8 + crouch, FY - 27 + bob + crouch
    shy = top + 14
    hip_b, hip_f, sh_b, sh_f = (CX - 2, hipy), (CX + 1, hipy), (CX - 2 + lean, shy), (CX + 1 + lean, shy)

    def leg(hip, foot):
        kn, ft = ik(hip, foot, 4.5, 4.5, -1)
        c.limb([hip, kn, ft], 2, 'O')
        fx, fy = round(ft[0]), round(ft[1])
        c.rect(fx - 2, fy, fx + 4, fy + 1, 'K')
        c.rect(fx - 1, fy, fx + 3, fy, 'O')
        return kn

    def arm(sh, hand):
        el, hd = ik(sh, hand, p['arm'], p['arm'], 1)
        c.limb([sh, el, hd], 1, 'O')

    arm(sh_b, p['hand_b'])
    leg(hip_b, p['foot_b'])
    for y in range(shy - 2, hipy + 2):
        off = round(lean * (hipy - y) / max(1, hipy - shy))
        c.rect(CX - 5 + off, y, CX + 5 + off, y, 'K')
        c.rect(CX - 4 + off, y, CX + 4 + off, y, 'O')
    kn = leg(hip_f, p['foot_f'])
    c.rect(CX - 6, hipy - 2, round(kn[0]) + 1, hipy + 2, 'K')           # the towel: round the hips and over the thighs
    c.rect(CX - 5, hipy - 1, round(kn[0]), hipy + 1, 'W')
    c.rect(CX - 5, hipy + 1, round(kn[0]), hipy + 1, 'S')
    c.rect(round(kn[0]) - 1, hipy - 1, round(kn[0]) - 1, hipy + 1, 'R')
    head = (HEAD_BLINK if p.get('blink') else HEAD_R)[:11] + ['....KoooK.......']
    c.paste(rows_to_rgba(head, HL), CX - 8 + lean, top)
    arm(sh_f, p['hand_f'])
    return c


sauna = []
for k in range(8):
    wipe = k in (5, 6)
    sauna.append(bather(dict(crouch=3, lean=1, bob=1 if k in (2, 3, 4) else 0, blink=k in (1, 5, 6), foot_f=(CX + 6, FY - 1), foot_b=(CX + 4, FY - 1), arm=5.6 if wipe else 3.9,
                             hand_f=(CX + 3 + k % 2, FY - 18) if wipe else (CX + 9, FY - 7), hand_b=(CX + 9, FY - 8))))
add('sauna', sauna, 420, anchor=ANG['anchor'])

# pet (Silver, Dec 23: "petting the cat when sitting", "cat on the lap"): the same seat, the cat curled up
# on his knees, facing the fire. The front mitt goes from its head down its back, lifts and comes round again.
RGB.update(cK=(0x1a, 0x1c, 0x2c), cD=(0x4a, 0x4e, 0x5e), cG=(0x7a, 0x80, 0x90), cL=(0xb4, 0xba, 0xc4), cP=(0xe8, 0x9a, 0xa0))   # cat.py's
CAT_LEG = dict(K='cK', D='cD', G='cG', L='cL', P='cP')
LAP_CAT = [rows_to_rgba(r, CAT_LEG) for r in ([
    ".........K..K..",
    "........KGKKGK.",
    "..KKKKKKKGGGGK.",
    ".KGDGDGDGKGKGGK",
    "KGDGDGDGDGLPLK.",
    "KDGDGDGDGGKKK..",
    ".KDDDDDDLLKGK..",
    "..KKKKKKKKKDK..",
    "..........KGK..",
    "..........KK...",
], [
    "...............",
    ".........K..K..",
    "..KKKKKKKGKKGK.",
    ".KGDGDGDGGGGGK.",
    "KGDGDGDGDKGKGGK",
    "KDGDGDGDGGLPLK.",
    ".KDDDDDDLLKKK..",
    "..KKKKKKKKKDK..",
    "..........KKGK.",
    "...........KK..",
])]
pet = []
for k, (hx, hy, low, blink) in enumerate((
        (12, -12, 1, 0), (10, -11, 1, 0), (8, -10, 1, 0), (6, -10, 0, 0), (5, -9, 0, 0), (7, -11, 0, 0), (9, -13, 0, 1), (11, -13, 0, 0))):
    pet.append(angler(dict(crouch=3, lean=2, bob=1 if k in (3, 4, 5) else 0, blink=bool(blink),
                           foot_f=(CX + 6, FY - 1), foot_b=(CX + 4, FY - 1), hand_b=(CX + 7, FY - 5), hand_f=(CX + hx, FY + hy),
                           tool=lambda c, hb, hf, im=LAP_CAT[low]: c.paste(im, CX + 1, FY - 12), tool_mid=True)))
add('pet', pet, 210, anchor=ANG['anchor'])

# ski (Silver, Dec 18: skis of maple get their own animation): kick and glide, side-on. Body low and
# leaning in, the legs slide fore and aft on their skis (the back heel comes up on the kick), the
# arms swing with the poles: the forward one plants its pole, the back one pushes off and trails.
# Skis are two boards under the boots (row FY + 1 wood, FY + 2 its dark edge), the front tip
# turned up; game.c draws the same boards under a standing angler (draw_skis).
def ski_board(c, fx, near):
    x0, x1 = round(fx) - 11, round(fx) + 12
    top, edge = ('O', 'M') if near else ('M', 'K')
    for x in range(x0, x1 + 1):
        c.put(x, FY + 1, top); c.put(x, FY + 2, edge)
    c.put(x1 + 1, FY, top); c.put(x1 + 2, FY - 1, top); c.put(x1 + 2, FY, edge)


def ski_pole(c, hand, back):
    hx, hy = hand
    tx, ty = hx - 9 - back * 3, min(FY + 1, hy + 15 - back * 2)   # tip behind the hand; the trailing one lifts
    c.line(round(hx), round(hy), round(tx), round(ty), 'L')
    c.put(round(tx) - 1, round(ty) - 1, 'K'); c.put(round(tx) + 1, round(ty) - 1, 'K')   # basket


ski = []
for k in range(STEPS):
    ph = 2 * math.pi * k / STEPS
    sw = math.cos(ph) * 6                       # front leg forward at k 0, back at k 4
    lift_b = max(0, math.cos(ph)) * 1.5         # the leg furthest back kicks, heel up
    lift_f = max(0, -math.cos(ph)) * 1.5
    ff, fb = (CX + 2 + sw, FY - 1 - lift_f), (CX - 1 - sw, FY - 1 - lift_b)
    bob = 1 if k * 8 // STEPS % 4 in (1, 2) else 0
    hf = (CX + 4 - sw * 1.2, FY - 12 + bob - max(0, -sw) * 0.4)   # arms opposite the legs, the
    hb = (CX + 2 + sw * 1.2, FY - 12 + bob - max(0, sw) * 0.4)    # forward one a little higher

    def skis(c, hb_, hf_, ff=ff, fb=fb, sw=sw):
        ski_board(c, fb[0], False)
        ski_pole(c, hb_, 1 if sw > 2 else 0)
        ski_board(c, ff[0], True)

    def front_pole(c, sw=sw):
        ski_pole(c, c.hf, 1 if sw < -2 else 0)
    p = dict(crouch=1, lean=2, bob=bob, foot_f=ff, foot_b=fb, hand_f=hf, hand_b=hb,
             tool=skis, tool_back=True, post=front_pole, tail=1 + k * 4 // STEPS % 2)
    ski.append(angler(p))
add('ski', ski, 880 // STEPS, anchor=ANG['anchor'])


# ------------------------------------------------------------ fish rows
def fish_cells(kind, mode, n, scale=1.0):
    cells = []
    for k in range(n):
        ph = 2 * math.pi * k / n
        if kind == 'eel':       # the whole body winds, a wave going back along it
            amp = {'swim': 3.6, 'hooked': 4.2, 'flop': 4.4}[mode]
            fi = fish_img(kind, bend=lambda u, ph=ph: amp * (1 - .55 * u) * math.sin(ph + 2 * math.pi * 1.5 * u))
        elif mode == 'swim':
            fi = fish_img(kind, scale=scale, bend=lambda u, ph=ph: 1.6 * scale ** 2 * (1 - u) ** 2 * math.sin(ph))
        elif mode == 'hooked':
            fi = fish_img(kind, scale=scale, bend=lambda u, ph=ph: 3.2 * ((1 - u) ** 2 - 0.25) * math.sin(ph) + (1.5 * u * math.sin(ph + 1)))
        elif mode == 'flop':
            cv = [3, 0, -3, 0][k % 4]
            fi = fish_img(kind, bend=lambda u, cv=cv: cv * (2 * u - 1) ** 2 - cv / 2)
        cells.append(fi)
    w = max(x.shape[1] for x in cells) + 2
    h = max(x.shape[0] for x in cells) + (6 if mode == 'flop' else 2)
    out = []
    for k, fi in enumerate(cells):
        c = Cell(w, h)
        jump = [0, 3, 0, 1][k % 4] if mode == 'flop' else 0
        c.paste(fi, (w - fi.shape[1]) // 2, h - fi.shape[0] - jump - (1 if mode == 'flop' else 1))
        if mode == 'flop' and k % 4 == 0:
            c.put(2, h - 2, 'S'); c.put(w - 3, h - 3, 'W')
        out.append(c)
    return out, w, h


for kind in ('perch', 'pike', 'trout', 'ruff', 'bream', 'zander', 'grayling', 'salmon', 'whitefish', 'ide', 'asp', 'eel', 'wels'):
    cs, w, h = fish_cells(kind, 'swim', 8 if kind == 'eel' else 6)
    add(kind + '_swim', cs, 120, anchor=[w // 2, h // 2])
    cs, w, h = fish_cells(kind, 'hooked', 4)
    add(kind + '_hooked', cs, 90, anchor=[w // 2, h // 2])
    cs, w, h = fish_cells(kind, 'flop', 4)
    add(kind + '_flop', cs, 110, anchor=[w // 2, h - 1])

# the wels as it is in the river (Silver, Dec 26: even bigger, then a bit smaller: 1.45, was 1.75)
for mode, n, ms in (('swim', 6, 150), ('hooked', 4, 100)):
    cs, w, h = fish_cells('wels', mode, n, 1.45)
    add('wels_big_' + mode, cs, ms, anchor=[w // 2, h // 2])

# pack icons for the river trout (22x14 like the others, head left): raw and cooked.
# The smoked one is the cooked one browned by art/bunker.py's smoked_icon (art/scripts/trout_icons.py).
for name, ck in (('tr', None), ('tc', 'brown')):
    fi = trim(fish_img('trout', scale=.9, flip=True, cooked=ck))
    ic = np.zeros((14, 22, 4), np.uint8)
    ic[(14 - fi.shape[0]) // 2:(14 - fi.shape[0]) // 2 + fi.shape[0], (22 - fi.shape[1]) // 2:(22 - fi.shape[1]) // 2 + fi.shape[1]] = fi
    Image.fromarray(ic, 'RGBA').save('out/i_%s.png' % name)

# ------------------------------------------------------------ tree fall
TREE_W, TREE_H, PVX, PVY = 96, 72, 24, 66
for kind in ('spruce', 'birch', 'pine'):
    t = np.array(Image.open('out/tree_%s.png' % kind).convert('RGBA'))
    big = Image.fromarray(t).resize((128, 256), Image.NEAREST)
    cells = []
    for ang in (0, 3, 9, 20, 36, 56, 78, 92, 86, 90, 90, 90):
        canvas = Image.new('RGBA', (TREE_W * 4, TREE_H * 4), (0, 0, 0, 0))
        # pivot of tree at (16, 63) in sprite -> (64, 252) in big
        lift = int(round(12 * math.sin(math.radians(min(ang, 90)))))
        canvas.paste(big, (PVX * 4 - 64, (PVY - lift) * 4 - 252), big)
        r = canvas.rotate(-ang, resample=Image.NEAREST, center=(PVX * 4, (PVY - lift) * 4))
        small = np.array(r)[1::4, 1::4].copy()
        c = Cell(TREE_W, TREE_H)
        c.a[:] = small
        if ang >= 86:   # snow burst on landing
            k = len(cells)
            for i in range(14):
                x = PVX + 10 + (i * 37) % 54
                y = PVY - 2 - ((i * 13 + k * 3) % (5 + k))
                c.put(x, y, 'W' if i % 2 else 'S')
        cells.append(c)
    # fade out: sink into a snow puff
    for k in range(3):
        c = Cell(TREE_W, TREE_H)
        for i in range(30 - k * 9):
            x = PVX + 6 + (i * 29 + k * 7) % 60
            y = PVY - 1 - (i * 7 + k * 5) % (4 + 2 * k)
            c.put(x, y, 'W' if (i + k) % 3 else 'S')
        cells.append(c)
    add('fall_' + kind, cells, 110, loop=False, anchor=[PVX, PVY])

# ------------------------------------------------------------ fire + smoke
FIRE_W, FIRE_H = 20, 12
fire = []
for k in range(6):
    c = Cell(FIRE_W, FIRE_H)
    c.rect(0, 0, FIRE_W - 1, FIRE_H - 1, 'K')
    for y in range(FIRE_H):
        for x in range(FIRE_W):
            if 0.18 * (FIRE_H - y) / FIRE_H > BAYER[y % 4, x % 4]:
                c.put(x, y, 'M')
    ph = k * 2 * math.pi / 6
    for i, fx in enumerate((3, 7, 11, 15)):
        h = 6.5 + 3.0 * math.sin(ph + i * 1.9) + 1.2 * math.sin(2 * ph + i)
        sway = 1.2 * math.sin(ph * 1 + i * 2.3)
        for y in range(FIRE_H - 1, -1, -1):
            u = (FIRE_H - 1 - y) / h
            if u > 1:
                break
            half = 2.6 * (1 - u) ** 0.8 + 0.3
            cxp = fx + sway * u
            for x in range(int(cxp - half - 1), int(cxp + half + 2)):
                d = abs(x - cxp) / half
                if d > 1:
                    continue
                col = 'Y' if d < 0.45 and u < 0.65 else ('O' if d < 0.8 and u < 0.85 else 'R')
                c.put(x, y, col)
    for x in range(FIRE_W):   # coals
        c.put(x, FIRE_H - 1, 'Y' if (x + k) % 3 == 0 else 'O')
        if (x * 7 + k) % 4 == 0:
            c.put(x, FIRE_H - 2, 'R')
    for sx, sy in ((5 + k % 3, 3 - k % 3), (13 - k % 4, 2 + k % 2)):   # sparks
        c.put(sx, sy, 'Y')
    fire.append(c)
add('fire', fire, 120, anchor=[0, 0])
cold = Cell(FIRE_W, FIRE_H)
for y in range(FIRE_H):
    for x in range(FIRE_W):
        t = 1.4 - (FIRE_H - y) / FIRE_H * 1.2
        cold.put(x, y, 'B2' if t > BAYER[y % 4, x % 4] else 'K')
for x, y in ((6, 10), (7, 10), (12, 10), (13, 9)):
    cold.put(x, y, 'M')
add('fire_cold', [cold], 1000, anchor=[0, 0])

SM_W, SM_H = 20, 34
smoke = []
for k in range(16):
    c = Cell(SM_W, SM_H)
    for i in range(5):
        h = (i * 7 + k * 35 / 16) % 35
        y = SM_H - 2 - h
        x = 8 + 3.2 * math.sin(h / 6 + 0.6) + h * 0.12
        r = 1.0 + h * 0.07
        col = 'L' if h < 14 else ('B1' if h < 26 else 'B2')
        if h < 33:
            c.disc(x, y, r, col)
    smoke.append(c)
add('smoke', smoke, 110, anchor=[8, SM_H - 2])

# the worm on the hook (Silver, Dec 23: "should look like the compost worms and jiggling"): the two
# frames of the compost worm (compost.py worm.png) and both upside down, so the ends flip up and down
bait = []
for rows in (('..I...', '.PP...', 'P..P.P', '....P.'),
             ('..I...', '..I...', 'PPI.PP', '..PP..'),
             ('..I...', '..I.P.', 'P.IP.P', '.PP...'),
             ('..I...', '..PP..', 'PP..PP')):
    c = Cell(6, 6)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.':
                c.put(x, y, ch)
    bait.append(c)
add('bait', bait, 130, anchor=[2, 0])

# small catch for the pile on the sled (game.c stacks up to 3 like the logs)
PILE_LEG = {'k': 'K', 'd': 'G2', 'g': 'G1', 'y': 'Y', 'r': 'R', 'w': 'W', 's': 'S', 'm': 'M'}
add('pile_perch', [rows_to_rgba([
    "....rkrk....",
    "rk.kddddddk.",
    "rrkgdgdgggwk",
    "rk.kyyyyyyk.",
    "....r..r....",
], PILE_LEG)], 1000, loop=False, anchor=[0, 0])
add('pile_pike', [rows_to_rgba([
    "m...kdddddddkk..",
    "mkkdgygggygggwkk",
    "m...ksssssssskk.",
], PILE_LEG)], 1000, loop=False, anchor=[0, 0])

add('pile_trout', [rows_to_rgba([
    ".....dd.......",
    "m..kddddddddk.",
    "mmkokrokoookwk",
    "m..kyyyyyyykk.",
], dict(PILE_LEG, o='O'))], 1000, loop=False, anchor=[0, 0])

add('pile_ruff', [rows_to_rgba([
    "..ksks...",
    "lkdgdggwk",
    "..kssssk.",
], dict(PILE_LEG, l='L'))], 1000, loop=False, anchor=[0, 0])
add('pile_bream', [rows_to_rgba([
    "....kmmm....",
    "b..kmooook..",
    "bbkoyoyyywk.",
    "b..kssssk...",
], dict(PILE_LEG, o='O', b='B2'))], 1000, loop=False, anchor=[0, 0])
add('pile_zander', [rows_to_rgba([
    ".....s.s.d.....",
    "l..kdddddddddk.",
    "llkibibibiiiiwk",
    "l..ksssssssskk.",
], dict(PILE_LEG, l='L', i='I', b='B1'))], 1000, loop=False, anchor=[0, 0])
add('pile_roach', [rows_to_rgba([
    "...kk.....",
    "rrkssssswk",
    "r.kswssssk",
    "rrkssssrk.",
], PILE_LEG)], 1000, loop=False, anchor=[0, 0])
add('pile_burbot', [rows_to_rgba([
    "m..kddgdgdkk..",
    "mmkdgdddgddgwk",
    "m..kyyyyyyykk.",
], PILE_LEG)], 1000, loop=False, anchor=[0, 0])
add('pile_grayling', [rows_to_rgba([
    "....bbbr....",
    "m..kbbbbbk..",
    "mmkdlllklwk.",
    "m..ksssssk..",
], dict(PILE_LEG, b='B1', l='L'))], 1000, loop=False, anchor=[0, 0])
add('pile_salmon', [rows_to_rgba([
    ".....kbbbk......",
    "b..kkbbkbbbbkk..",
    "bbkiissiisssbwwk",
    "bbkssoossoosswk.",
    "b..kkwwwwwwkk...",
], dict(PILE_LEG, b='B1', i='I', o='O'))], 1000, loop=False, anchor=[0, 0])
add('pile_whitefish', [rows_to_rgba([
    ".....qq.......",
    "l..kqqqqqqqk..",
    "llkssississsk.",
    "l..kwwwwwwkk..",
], dict(PILE_LEG, l='L', i='I', q='Q1'))], 1000, loop=False, anchor=[0, 0])
add('pile_ide', [rows_to_rgba([
    ".....qqq.....",
    "r..kqqqqqqk..",
    "rrksysisyisyk",
    "r..krwwwwrk..",
], dict(PILE_LEG, i='L', q='B2'))], 1000, loop=False, anchor=[0, 0])
add('pile_asp', [rows_to_rgba([
    "b.....bb.......",
    ".b.kbbbbbbbkk..",
    "..bisisisissbkw",
    ".b.kswwwwwwwkk.",
    "b..m...m.......",
], dict(PILE_LEG, b='B1', i='I'))], 1000, loop=False, anchor=[0, 0])
add('pile_eel', [rows_to_rgba([
    "...gggg.........",
    ".kggggggkkgggkk.",
    "kgkmmmmmggggggwk",
    ".k.kyyyykmmmmmk.",
    "........kkyyyk..",
], dict(PILE_LEG, g='G2'))], 1000, loop=False, anchor=[0, 0])
add('pile_wels', [rows_to_rgba([
    ".........kkkk....",
    "b..kkkkbbbbbbbkl.",
    "bkbbgdgbbgdgbbwkl",
    "b.kkbbblllllllk.l",
    "....kkkkkkkkkl...",
], dict(PILE_LEG, b='B1', g='G2', l='L'))], 1000, loop=False, anchor=[0, 0])
add('eel_pack', [trim(fish_img('eel', scale=.6, bend=lambda u: 2.2 * math.sin(2 * math.pi * 1.4 * u)))], 1000, loop=False, anchor=[0, 0])
add('wels_pack', [trim(fish_img('wels', scale=.62))], 1000, loop=False, anchor=[0, 0])
add('salmon_pack', [trim(fish_img('salmon', scale=.64))], 1000, loop=False, anchor=[0, 0])   # fits a place in the pack
add_hangs()

# bark: strips off the old willow in the bog (Silver, Dec 25). One pull in 8 frames, game.c plays it three times and
# peels the trunk along (BARK_ROW): grip high up, pull the strip down with his weight, tear it off, put it by.
def bark_strip(pts, torn):
    """The strip: from the trunk down to the hand with its pale inside out, or torn off, hanging from the hand."""
    def f(c, hb, hf):
        p = [(round(hf[0]) + x, round(hf[1]) + y) for x, y in pts]
        c.thick(p, 3 if torn else 4, 'K')
        c.thick(p, 1, 'M')
        if not torn:
            for (x0, y0), (x1, y1) in zip(p, p[1:]):
                c.line(x0 - 1, y0, x1 - 1, y1, 'Y')
    return f


bark = []
for hf, hb, cr, ln, strip, torn in (
        ((8, -21), (6, -18), 0, 1, None, 0),
        ((7, -18), (5, -16), 0, 1, ((2, -3), (1, -2), (0, 0)), 0),
        ((6, -14), (4, -13), 0, 0, ((3, -5), (1, -4), (0, 0)), 0),
        ((5, -11), (3, -10), 1, -1, ((4, -6), (1, -4), (0, 0)), 0),
        ((5, -8), (2, -8), 2, -2, ((4, -6), (1, -4), (0, 0)), 0),
        ((4, -6), (1, -7), 3, -3, ((5, -5), (2, -4), (0, 0)), 0),
        ((6, -14), (0, -9), 0, -2, ((0, -2), (0, 1), (1, 5), (0, 9)), 1),
        ((3, -10), (-1, -8), 0, 0, ((0, -2), (0, 1), (-1, 4), (-3, 7)), 1)):
    q = dict(hand_f=(CX + hf[0], FY + hf[1]), hand_b=(CX + hb[0], FY + hb[1]), crouch=cr, lean=ln,
             foot_f=(CX + 4, FY - 1), foot_b=(CX - 4, FY - 1), tool_mid=True)
    if strip:
        q['tool'] = bark_strip(strip, torn)
    bark.append(angler(q))
add('bark', bark, 110, anchor=ANG['anchor'])

# dip (Silver, Dec 26: no rope): he kneels and pushes the bucket under by its handle, then lifts it out full.
# One-shot, 8 frames. The bucket is drawn by game.c (DIP_HAND, the same places as here): it goes behind the hand.
DIP = [(1, 1, 10, -10), (3, 2, 11, -7), (4, 3, 12, -4), (4, 3, 12, -3), (4, 3, 12, -3), (4, 3, 12, -5), (3, 2, 11, -8), (1, 1, 10, -11)]
dip = []
for cr, ln, hx, hy in DIP:
    dip.append(angler(dict(crouch=cr, lean=ln, foot_f=(CX + 5, FY - 1), foot_b=(CX - 4, FY - 1),
                           hand_f=(CX + hx, FY + hy), hand_b=(CX + 4 + ln // 2, FY - 7 + cr))))
add('dip', dip, 175, loop=False, anchor=ANG['anchor'])

# forge (Dec 30): the hammer comes up, waits, and falls on the iron on the anvil (16 px high, its middle 16 px ahead of
# him). The back hand holds the tongs. 6 frames, the blow lands on frame 4 (game.c FORGE_HIT).
def tongs(c):
    c.thick([(CX + 4, FY - 14), (CX + 13, FY - 17)], 3, 'K')
    c.line(CX + 4, FY - 14, CX + 13, FY - 17, 'I')


forge = []
for hf, ang, ln, bb, gl in (((8, -20), -30, 0, 0, 0), ((6, -24), -75, 0, 0, 0), ((3, -26), -110, -1, 0, 0),
                            ((8, -22), -20, 1, 0, 0), ((9, -20), 12, 1, 1, 1), ((9, -20), 6, 1, 1, 2)):
    forge.append(angler(dict(hand_f=(CX + hf[0], FY + hf[1]), hand_b=(CX + 4, FY - 14), lean=ln, bob=bb, foot_f=(CX + 4, FY - 1), foot_b=(CX - 4, FY - 1),
                             tool=hammer_tool(ang, gl), pre=tongs)))
add('forge', forge, 140, anchor=ANG['anchor'])

# --------------------------------------------------------------- pack it
ORDER = ['idle', 'walk', 'chop', 'climb', 'drill', 'setline', 'pull', 'jig', 'cook', 'cook_burn',
         'addlog', 'eat', 'perch_swim', 'pike_swim', 'perch_hooked', 'pike_hooked', 'perch_flop', 'pike_flop',
         'fall_spruce', 'fall_birch', 'fall_pine', 'fire', 'fire_cold', 'smoke', 'bait', 'pile_perch', 'pile_pike',
         # v12: river trout, added at the end so the older frames keep their place
         'trout_swim', 'trout_hooked', 'trout_flop', 'pile_trout',
         # Dec 18: the bow, sitting by the fire
         'shoot', 'sit',
         # Dec 18: skiing (Silver)
         'ski',
         # Dec 18 (Silver): kiisk, latikas, koha; the kirp catch; one fish-in-hand pose for every kind
         'ruff_swim', 'ruff_hooked', 'ruff_flop', 'pile_ruff', 'bream_swim', 'bream_hooked', 'bream_flop', 'pile_bream',
         'zander_swim', 'zander_hooked', 'zander_flop', 'pile_zander', 'pile_roach', 'pile_burbot', 'jig_hook', 'hold',
         'grayling_swim', 'grayling_hooked', 'grayling_flop', 'pile_grayling'] + ['hang_' + k for k in HANG_KINDS[:9]] + \
        ['soup', 'still', 'smoke_hang',   # Dec 20 (Silver): own animations for soup, puskar, smoking
         'salmon_swim', 'salmon_hooked', 'salmon_flop', 'pile_salmon', 'hang_salmon', 'salmon_pack',   # Dec 22 (Silver): lohe
         'run',   # Dec 23 (Silver)
         'dig',   # Dec 23 (Silver): a worm from the compost pile
         'pet',   # Dec 23 (Silver): the cat on his lap
         'whitefish_swim', 'whitefish_hooked', 'whitefish_flop', 'pile_whitefish', 'hang_whitefish',   # Dec 23 (Silver): siig
         'bark',   # Dec 25 (Silver): the willow's bark
         'ide_swim', 'ide_hooked', 'ide_flop', 'pile_ide', 'hang_ide', 'asp_swim', 'asp_hooked', 'asp_flop', 'pile_asp', 'hang_asp',   # Dec 26: the black river
         'eel_swim', 'eel_hooked', 'eel_flop', 'pile_eel', 'hang_eel',   # Dec 26 (Silver): angerjas, säga
         'wels_swim', 'wels_hooked', 'wels_flop', 'pile_wels', 'hang_wels', 'wels_pack', 'eel_pack', 'wels_big_swim', 'wels_big_hooked',
         'dip',   # Dec 26 (Silver): the bucket in the hole
         'sauna',
         'forge']   # Dec 30: at the anvil. sauna: Dec 27 (Silver): in a towel on the sauna's bench
y = 0
W = 0
meta = {}
for name in ORDER:
    a = anims[name]
    fh, fw = a['cells'][0].shape[:2]
    W = max(W, fw * len(a['cells']))
    meta[name] = dict(y=y, w=fw, h=fh, n=len(a['cells']), ms=a['ms'], loop=a['loop'], anchor=a['anchor'])
    y += fh + 1
atlas = np.zeros((y, W, 4), np.uint8)
for name in ORDER:
    m = meta[name]
    for i, cell in enumerate(anims[name]['cells']):
        atlas[m['y']:m['y'] + m['h'], i * m['w']:(i + 1) * m['w']] = cell
Image.fromarray(atlas, 'RGBA').save('out/anim_atlas.png')
json.dump(dict(w=W, h=y, anims=meta), open('out/anim_atlas.json', 'w'), indent=1)
if __name__ == '__main__':     # art/ideas.py runs this file too; only a direct run writes the preview
    bg = np.zeros((y, W, 3), np.uint8); bg[:] = (40, 52, 70)
    pv = Image.fromarray(bg); pv.paste(Image.fromarray(atlas, 'RGBA'), (0, 0), Image.fromarray(atlas, 'RGBA'))
    pv.resize((W * 3, y * 3), Image.NEAREST).save('/tmp/atlas_preview.png')
    print(W, y, {k: (v['n'], v['w'], v['h']) for k, v in meta.items()})
