import math, sys
import numpy as np
from pix import Canvas, P, BAYER, W, H

cv = Canvas(seed=11)
rng = cv.rng
HOR, SNOW_B, ICE_B = 40, 52, 64          # horizon, snow/ice edge, ice/water edge
HX0, HX1 = 118, 131                       # hole columns
BOT = lambda x: 204 + 3 * math.sin(x / 23) + 2 * math.sin(x / 7 + 1)

n1 = cv.noise(16, 3)
n2 = cv.noise(6, 5)

# --- sky -------------------------------------------------------------------
sky = ['s1', 's2', 's3', 's4', 's5', 's6', 's7', 's8', 's9']
for y in range(HOR):
    for x in range(W):
        d = math.hypot((x - 268) * 0.6, (y - HOR) * 1.6)
        t = (y / HOR) ** 1.25 * 6.6 + max(0, 1.6 - d / 34)
        cv.put(x, y, cv.ramp(x, y, sky, t))
for _ in range(28):
    x, y = rng.randrange(W), rng.randrange(0, 12)
    cv.put(x, y, 's6' if rng.random() < .7 else 'w1')

# --- far forest ------------------------------------------------------------
x = -3
while x < W + 4:
    cv.spruce(x, HOR + 1, rng.randint(5, 10), 'f3', 's6', None, tier=3)
    x += rng.randint(3, 6)
x = -2
while x < W + 4:
    h = rng.randint(9, 17)
    cv.spruce(x, HOR + 2, h, 'f1', 'f2', 'w3', tier=4)
    x += rng.randint(5, 9)
for xx in range(W):
    cv.put(xx, HOR, 'f0'); cv.put(xx, HOR + 1, 'f1')
# distant anglers and a tent on the far ice
for fx in (28, 34, 196, 205):
    cv.put(fx, HOR + 2, 's2'); cv.put(fx, HOR + 3, 's2')
for k in range(4):
    for dx in range(-k, k + 1):
        cv.put(252 + dx, HOR + 1 + k, 'h0' if dx < 1 else 'h1')

# --- snow plane --------------------------------------------------------------
snow = ['w4', 'w3', 'w2', 'w1', 'w0']
for y in range(HOR + 2, SNOW_B):
    for x in range(W):
        f = (y - HOR - 2) / (SNOW_B - HOR - 2)
        t = 1.3 + f * 2.4 + (n1[y, x] - .5) * 1.6 + 0.4 * math.sin(x / 19 + y * 0.3)
        c = cv.ramp(x, y, snow, t)
        if y == HOR + 2 and BAYER[y % 4, x % 4] < .5:
            c = 's6'
        cv.put(x, y, c)
for _ in range(40):
    x, y = rng.randrange(W), rng.randrange(HOR + 4, SNOW_B)
    cv.put(x, y, 'spark')
# footprints leading to the angler
for k, fx in enumerate(range(10, 84, 9)):
    fy = 48 + (k % 2)
    cv.put(fx, fy, 'w3'); cv.put(fx + 1, fy, 'w3')

# lantern glow on the snow
LX, LY = 84, 45
for y in range(HOR + 3, SNOW_B):
    for x in range(LX - 18, LX + 19):
        d = math.hypot(x - LX, (y - LY) * 1.7)
        if d < 18 and (1 - d / 18) * 0.85 > BAYER[y % 4, x % 4]:
            cv.put(x, y, 'glow' if d > 6 else 'y0')

# --- ice slab --------------------------------------------------------------
ice = ['i0', 'i1', 'i2', 'i3']
for x in range(W):
    cap = 1 + (1 if n2[SNOW_B, x] > .55 else 0)
    for y in range(SNOW_B - cap, SNOW_B + 1):
        cv.put(x, y, 'w0' if y == SNOW_B - cap else 'w1')
    under = ICE_B + (1 if n2[ICE_B, x] > .62 else 0)
    for y in range(SNOW_B + 1, under + 1):
        t = (y - SNOW_B) / (under - SNOW_B) * 2.7 + (n2[y, x] - .5) * 0.9
        if (y - SNOW_B) % 4 == 2 and n1[y, x] > .5:
            t -= 0.6
        cv.put(x, y, cv.ramp(x, y, ice, t))
    cv.put(x, under, 'i3')
for _ in range(36):
    x, y = rng.randrange(W), rng.randrange(SNOW_B + 3, ICE_B - 1)
    if HX0 - 2 < x < HX1 + 2:
        continue
    cv.put(x, y, 'w0'); cv.put(x - 1, y + 1, 'i0')
for sx in (40, 170, 236, 292):
    x, y = sx, SNOW_B + 2
    while y < ICE_B:
        cv.put(x, y, 'i3' if rng.random() < .6 else 'w2')
        x += rng.choice((-1, 0, 1)); y += 1

# --- water -----------------------------------------------------------------
water = ['q0', 'q1', 'q2', 'q3', 'q4', 'q5']
XC = (HX0 + HX1) / 2
for y in range(ICE_B + 1, H):
    for x in range(W):
        f = (y - ICE_B) / 150
        t = f ** 0.9 * 5.2 + (n1[y, x] - .5) * 0.5
        hw = 7 + (y - ICE_B) * 0.3
        a = max(0, 1 - abs(x - XC) / hw) * max(0, 1 - (y - ICE_B) / 165)
        a *= 0.65 + 0.35 * math.sin((x - XC) / hw * 7 + y * 0.03)
        t -= a * 2.2
        cv.put(x, y, cv.ramp(x, y, water, t))
for _ in range(90):
    x, y = rng.randrange(W), rng.randrange(ICE_B + 4, 200)
    cv.put(x, y, 'q0' if y < 140 else 'q2')

# hole through the ice
for y in range(SNOW_B - 2, ICE_B + 1):
    for x in range(HX0, HX1 + 1):
        if x in (HX0, HX1):
            cv.put(x, y, 'i3')
        else:
            cv.put(x, y, 'q1' if y < SNOW_B + 2 else cv.ramp(x, y, ['q0', 'q1'], (y - SNOW_B) / 12))
for x in range(HX0 - 4, HX1 + 5):
    if rng.random() < .8:
        cv.put(x, SNOW_B - 2, 'w2' if rng.random() < .5 else 'w1')
    if x < HX0 or x > HX1:
        cv.put(x, SNOW_B - 3, 'w1' if rng.random() < .6 else 'w0')
cv.put(XC + 2, SNOW_B, 'i0'); cv.put(XC - 3, SNOW_B + 1, 'w2')

# --- bottom ----------------------------------------------------------------
mud = ['m0', 'm1', 'm2']
for x in range(W):
    b = int(BOT(x))
    for y in range(b, H):
        t = (y - b) / 10 * 2 + (n2[y, x] - .5) * 1.2
        c = cv.ramp(x, y, mud, t)
        if y == b and BAYER[y % 4, x % 4] < .5:
            c = 'q4'
        cv.put(x, y, c)
for sx, sy, r in ((44, 207, 3), (186, 206, 4), (192, 208, 2), (288, 208, 3)):
    for y in range(sy - r, sy + 2):
        for x in range(sx - r - 1, sx + r + 2):
            if ((x - sx) / (r + 1)) ** 2 + ((y - sy) / r) ** 2 <= 1:
                cv.put(x, y, 'st0' if (x - sx) + (y - sy) < -1 else 'st1')
# sunken branch
cv.line(212, 207, 246, 198, 'wd2'); cv.line(230, 202, 236, 194, 'wd2'); cv.line(246, 198, 252, 199, 'wd2')

# weeds
def weed(bx, h, ph, amp=3):
    b = int(BOT(bx))
    for k in range(h):
        t = k / h
        x = bx + amp * math.sin(t * 3.2 + ph) * t
        y = b - k
        cv.put(x, y, 'g1')
        cv.put(x + 1, y, 'g2')
        if k % 4 == 2 and k < h - 2:
            side = 1 if (k // 4) % 2 else -1
            for s in range(1, 3 + (1 if t < .6 else 0)):
                cv.put(x + side * s + (1 if side > 0 else 0), y - (s // 2), 'g0' if s < 2 else 'g1')
for bx, h, ph in ((26, 34, 0), (32, 22, 1.5), (40, 14, 2), (238, 40, 2.5), (247, 28, .3), (262, 18, 1), (300, 30, 1.8), (306, 16, .6), (152, 12, .9)):
    weed(bx, h, ph)

# --- flasher ---------------------------------------------------------------
FX, FY, FR = 282, 102, 28
for y in range(FY - FR - 1, FY + FR + 2):
    for x in range(FX - FR - 1, FX + FR + 2):
        d = math.hypot(x - FX, y - FY)
        if d > FR + .5:
            continue
        ang = (math.degrees(math.atan2(x - FX, -(y - FY))) + 360) % 360
        if d > FR - 1.5:
            c = 'c0' if 200 < ang or ang < 20 else 'c1'
        elif d > FR - 3:
            c = 's2'
        else:
            c = 's0'
            if 15 < d < 22:
                c = 's1'
                m = ang / 360 * 8.0
                if m < 0.15 or m > 7.95:
                    c = 'w0'
                elif 3.92 < m < 4.06:
                    c = 'fg'
                elif 4.12 < m < 4.32:
                    c = 'r0'
                elif 4.32 <= m < 4.5:
                    c = 'o0'
                elif 4.5 <= m < 4.6:
                    c = 'y0'
                elif 5.95 < m < 6.12:
                    c = 'g0'
                elif 6.12 <= m < 6.5:
                    c = 'r0'
                elif m >= 6.5 and m < 6.62:
                    c = 'o0'
            if 23 < d < 24.5 and abs(((ang / 45) % 1) - .5) > .46:
                c = 'c1'
        cv.put(x, y, c)
for dx in (-1, 0, 1):
    for dy in (-1, 0, 1):
        cv.put(FX + dx, FY + dy, 'c1')
cv.put(FX - 1, FY - 1, 'c0')

# depth ruler
for m in range(0, 7):
    y = ICE_B + 23 * m
    cv.line(0, y, 3 if m % 2 else 5, y, 'w4')
    if m < 6:
        cv.put(0, y + 11, 'w4'); cv.put(1, y + 11, 'w4')

# --- fish ------------------------------------------------------------------
cv.perch(80, 186, 16, facing=1, dim=0.45)
cv.perch(128, 146, 22, facing=-1)
cv.perch(117, 161, 20, facing=1)
cv.perch(141, 171, 24, facing=-1, dim=0.12)
# interest marker over the nearest perch
for j, row in enumerate(['.kk.', 'kyyk', 'kyyk', 'kyyk', '.kk.', '....', '.kk.', 'kyyk', '.kk.']):
    for i, ch in enumerate(row):
        if ch != '.':
            cv.put(132 + i, 129 + j, 'y0' if ch == 'y' else 's0')

# --- line + lure -----------------------------------------------------------
TIPX, TIPY = 125, 42
for y in range(TIPY, 150):
    if y > ICE_B or y < SNOW_B - 3:
        cv.put(TIPX, y, 'i1' if y > ICE_B else 'w3')
cv.put(124, 150, 'y0'); cv.put(125, 150, 'y0'); cv.put(126, 150, 'y1')
cv.put(124, 151, 'y0'); cv.put(125, 151, 'y1'); cv.put(126, 151, 'y1')
cv.put(124, 149, 'spark')
for k, (dx, dy) in enumerate(((0, 2), (1, 3), (1, 4), (0, 5), (-1, 6), (-1, 7))):
    cv.put(125 + dx, 150 + dy, 'r0' if k % 2 == 0 else 'r1')
for bx, by in ((122, 142), (127, 136), (124, 128)):
    cv.put(bx, by, 'q0'); cv.put(bx + 1, by - 1, 'i0')

# --- lantern ---------------------------------------------------------------
cv.sprite(81, 40, [
    '..kk..',
    '.k..k.',
    'kkkkkk',
    'kyYyyk',
    'kyyYyk',
    'kyyyyk',
    'kkkkkk',
], {'k': 's0', 'y': 'y0', 'Y': 'spark'})

# --- angler ----------------------------------------------------------------
ANG = [
    "........ww..........",
    ".......wWWw.........",
    "......KhhhhK........",
    ".....KhhhhhhK.......",
    "....KhhhhhhhhK......",
    "....KHHHHHHHHK......",
    "....KsssssssssK.....",
    "....KssssssKssK.....",
    "....KSssssssssssK...",
    "....KSSsssssssK.....",
    "....KSSSSsssK.......",
    "...KoooooooooK......",
    "..KOOoooooooOK......",
    "..KJjjjjjjjjJK......",
    "..KJjjjjjjjjjJK.....",
    "..KJjjjjjjjjjLJK....",
    "..KJjjjjjjDDDDDDDK..",
    "..KJjjjjjjjJKKKKggK.",
    "..KJjjjjjjjJK...KggK",
    "..KJJjjjjjjJK....KK.",
    "..KDJJJJJJJJDK......",
    "..KPPPPPPPPPPPPPK...",
    "..KPPPPPPPPPPPPPPK..",
    ".KcccccccccccKPPPK..",
    ".KCCCCCCCCCCCKPPPK..",
    "..KrrrrrrrRRK.KPPK..",
    "..KrrrrrrrRRK.KPPK..",
    "..KrwrrrrrRRK.KPPK..",
    "..KrrrrrrrRRK.KbbbK.",
    "..KrrrrrrrRRK.KbbbbK",
    "...KKKKKKKKK..KKKKK.",
]
AX, AY = 94, SNOW_B - 3 - len(ANG) + 1
# shadow
for x in range(AX - 6, AX + 18):
    if BAYER[(SNOW_B - 3) % 4, x % 4] < .7:
        cv.put(x, SNOW_B - 3, 'w3')
cv.sprite(AX, AY, ANG, {
    'K': 's0', 'h': 'h0', 'H': 'h1', 'w': 'w0', 'W': 'w2', 's': 'k0', 'S': 'k1',
    'o': 'o0', 'O': 'o1', 'J': 'j1', 'j': 'j0', 'L': 'j0', 'D': 'j2', 'P': 'jp',
    'c': 'c0', 'C': 'c1', 'r': 'h0', 'R': 'h1', 'b': 's1', 'g': 'wd'})
# rod
cv.line(AX + 19, AY + 17, TIPX, TIPY, 's0')
cv.put(AX + 20, AY + 18, 'c1')

cv.save(sys.argv[1] if len(sys.argv) > 1 else 'out/ice_jig.png')
