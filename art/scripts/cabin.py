"""Cabin interior: the stove where fish are cooked. 320x240, 16 colours."""
import math
from pix import Canvas, BAYER, P
from fish import perch

FLOOR = 178


def cooked_perch(cv, mx, my, L, facing=-1, burnt=False):
    """Fried perch: draw a perch on a scratch canvas, then recolour to browns."""
    tmp = Canvas(w=80, h=40)
    tmp.a[:] = 255
    perch(tmp, 10, 20, L, facing=-1)
    m = {'G2': 'M', 'G1': 'O', 'Y': 'Y', 'S': 'Y', 'W': 'Y', 'O': 'R', 'R': 'M', 'K': 'K', 'Q3': 'K', 'I': 'O'}
    if burnt:
        m = {'G2': 'K', 'G1': 'M', 'Y': 'M', 'S': 'O', 'W': 'O', 'O': 'M', 'R': 'K', 'K': 'K', 'Q3': 'K', 'I': 'M'}
    inv = {tuple(int(c) for c in P[k]): k for k in ('G2', 'G1', 'Y', 'S', 'W', 'O', 'R', 'K', 'Q3', 'I', 'M')}
    for y in range(40):
        for x in range(80):
            t = tuple(int(c) for c in tmp.a[y, x])
            if t == (255, 255, 255):
                continue
            k = inv.get(t)
            if k is None:
                continue
            xx = mx + (x - 10) * (1 if facing == -1 else -1)
            cv.put(xx, my + y - 20, m.get(k, k))


def build(cold=False):
    cv = Canvas(seed=11)
    rng = cv.rng
    n = cv.noise(8, 4)
    # log wall
    for y in range(FLOOR):
        for x in range(320):
            band = y % 10
            if band == 9:
                c = 'K'
            elif band == 0:
                c = 'O' if BAYER[y % 4, x % 4] < .3 else 'M'
            elif band in (7, 8):
                c = 'K' if BAYER[y % 4, x % 4] < .35 else 'M'
            else:
                c = 'M'
            if band in (2, 3, 4) and n[y, x] > .7 and BAYER[y % 4, x % 4] < .5:
                c = 'O'
            cv.put(x, y, c)
    # moss caulk between logs
    for y in range(9, FLOOR, 10):
        for x in range(320):
            if (x * 7 + y) % 11 < 3:
                cv.put(x, y, 'G2')
    # ceiling beam
    for y in range(0, 12):
        for x in range(320):
            cv.put(x, y, 'K' if y > 9 else ('M' if y % 3 else 'K'))
    # floor planks
    for y in range(FLOOR, 240):
        for x in range(320):
            c = 'M'
            if (x + (y // 12) * 23) % 46 == 0:
                c = 'K'
            if (y - FLOOR) % 12 == 0:
                c = 'K'
            elif (y - FLOOR) % 12 == 1 and BAYER[y % 4, x % 4] < .4:
                c = 'O'
            cv.put(x, y, c)
    for x in range(320):
        cv.put(x, FLOOR - 1, 'K')
        cv.put(x, FLOOR, 'K')

    # window, left
    WX0, WX1, WY0, WY1 = 22, 92, 40, 112
    for y in range(WY0 - 4, WY1 + 5):
        for x in range(WX0 - 4, WX1 + 5):
            cv.put(x, y, 'O' if (x + y) % 5 else 'M')
    for y in range(WY0, WY1):
        for x in range(WX0, WX1):
            t = (y - WY0) / (WY1 - WY0) * 2.2
            cv.put(x, y, cv.ramp(x, y, ['K', 'B2', 'B1'], t))
    for _ in range(18):
        cv.put(rng.randrange(WX0, WX1), rng.randrange(WY0, WY0 + 30), 'S')
    cv.disc(76, 54, 6, 'S'); cv.disc(78, 52, 5, 'W')
    # spruces + snow outside
    for sx in (30, 44, 58, 85):
        cv.spruce(sx, WY1 - 10, rng.randint(14, 24), 'K', 'B2', 'S', tier=4)
    for y in range(WY1 - 12, WY1):
        for x in range(WX0, WX1):
            cv.put(x, y, cv.ramp(x, y, ['I', 'S', 'W'], (y - (WY1 - 12)) / 6))
    # frost in the corners
    for y in range(WY0, WY1):
        for x in range(WX0, WX1):
            d = min(math.hypot(x - WX0, y - WY0), math.hypot(x - WX1, y - WY1), math.hypot(x - WX0, y - WY1), math.hypot(x - WX1, y - WY0))
            if d < (30 if cold else 14) and ((30 if cold else 14) - d) / (30 if cold else 14) > BAYER[y % 4, x % 4] * 1.4:
                cv.put(x, y, 'S' if d > (14 if cold else 6) else 'W')
    # window cross + sill
    for y in range(WY0, WY1):
        cv.put(56, y, 'M'); cv.put(57, y, 'O')
    for x in range(WX0, WX1):
        cv.put(x, 76, 'M'); cv.put(x, 77, 'O')
    for y in range(WY1 + 4, WY1 + 8):
        for x in range(WX0 - 8, WX1 + 9):
            cv.put(x, y, 'O' if y == WY1 + 4 else ('M' if y < WY1 + 7 else 'K'))

    # shelf with jars, a lantern
    for x in range(14, 112):
        cv.put(x, 132, 'O'); cv.put(x, 133, 'M'); cv.put(x, 134, 'K')
    for jx, col in ((20, 'R'), (32, 'Y'), (44, 'G1'), (56, 'R')):
        for y in range(120, 132):
            for x in range(jx, jx + 9):
                edge = x in (jx, jx + 8)
                c = 'S' if (y < 122) else ('I' if edge else col)
                if x == jx + 2 and y > 123:
                    c = 'W'
                cv.put(x, y, c)
        for x in range(jx + 1, jx + 8):
            cv.put(x, 119, 'M')
    cv.sprite(80, 116, ['..kk..', '.kyyk.', 'kyWWyk', 'kyWWyk', '.kyyk.', 'kkkkkk'], {'k': 'K', 'y': 'Y', 'W': 'W'})
    for y in range(110, 150):
        for x in range(64, 104):
            d = math.hypot(x - 83, y - 124)
            if 6 < d < 20 and (20 - d) / 30 > BAYER[y % 4, x % 4] and tuple(cv.a[y, x]) == tuple(P['M']):
                cv.put(x, y, 'O')

    # dried fish on a string
    for x in range(14, 112):
        cv.put(x, 18 + int(3 * math.sin((x - 14) / 98 * math.pi)), 'S')
    for k, fx in enumerate(range(26, 106, 16)):
        top = 18 + int(3 * math.sin((fx - 14) / 98 * math.pi))
        tmp = Canvas(w=30, h=30)
        cooked_perch(cv, fx + 3, top + 4, 13, facing=-1) if False else None
        for y in range(top + 1, top + 14):
            w = int(3 * math.sin(math.pi * (y - top) / 14)) + 1
            for x in range(fx - w, fx + w + 1):
                cv.put(x, y, 'Y' if x == fx - w + 1 else ('O' if abs(x - fx) < w else 'M'))
        cv.put(fx, top + 14, 'M'); cv.put(fx - 1, top + 15, 'M'); cv.put(fx + 1, top + 15, 'M')

    # --- stove: whitewashed masonry with an iron top ---
    SX0, SX1, ST = 140, 250, 104
    # chimney
    for y in range(0, ST - 8):
        for x in range(176, 214):
            c = cv.ramp(x, y, ['W', 'S', 'I'], (x - 176) / 38 * 2.0 + (0.4 if (y // 6 + (x // 12)) % 2 else 0) * 0)
            if y % 12 == 11 or (x - 176 + (y // 12) * 9) % 19 == 0:
                c = 'I'
            cv.put(x, y, c)
    for y in range(ST - 8, ST):
        for x in range(170, 220):
            cv.put(x, y, 'S' if y > ST - 7 else 'I')
    # body
    for y in range(ST, FLOOR):
        for x in range(SX0, SX1):
            t = (x - SX0) / (SX1 - SX0) * 1.8 + (n[y, x] - .5) * .5
            c = cv.ramp(x, y, ['W', 'S', 'I'], t)
            if (y - ST) % 14 == 13 or (x - SX0 + ((y - ST) // 14) * 11) % 22 == 0:
                c = 'S' if c == 'W' else 'I'
            if x in (SX0, SX1 - 1):
                c = 'I'
            cv.put(x, y, c)
    # iron top plate + rings
    for y in range(ST - 4, ST + 2):
        for x in range(SX0 - 4, SX1 + 4):
            cv.put(x, y, 'K' if y in (ST - 4, ST + 1) else 'B2')
    for x in range(SX0 - 2, SX1 + 2, 3):
        cv.put(x, ST - 3, 'B1')
    # firebox door, open with fire
    FX0, FX1, FY0, FY1 = 158, 196, 130, 160
    for y in range(FY0 - 3, FY1 + 3):
        for x in range(FX0 - 3, FX1 + 3):
            cv.put(x, y, 'K' if (y in (FY0 - 3, FY1 + 2) or x in (FX0 - 3, FX1 + 2)) else 'B2')
    for y in range(FY0, FY1):
        for x in range(FX0, FX1):
            t = 3.2 - (FY1 - y) / (FY1 - FY0) * 2.4 + 0.6 * math.sin(x / 3.0 + y / 5) - abs(x - (FX0 + FX1) / 2) / 14
            cv.put(x, y, cv.ramp(x, y, ['K', 'B2', 'L'], t * 0.5) if cold else cv.ramp(x, y, ['K', 'R', 'O', 'Y'], t))
    for lx in range(FX0 + 2, FX1 - 4, 9):
        for x in range(lx, lx + 7):
            cv.put(x, FY1 - 2, 'M'); cv.put(x, FY1 - 3, 'K')
    # the swung-open door
    for y in range(FY0 - 2, FY1 + 2):
        for x in range(FX1 + 4, FX1 + 12):
            cv.put(x, y, 'K' if x in (FX1 + 4, FX1 + 11) else 'B2')
    cv.put(FX1 + 9, (FY0 + FY1) // 2, 'L')
    # glow on the floor
    for y in (range(0) if cold else range(FLOOR, 232)):
        for x in range(110, 260):
            d = math.hypot((x - 177) * 0.5, (y - FLOOR) * 1.6)
            if d < 40 and (40 - d) / 60 > BAYER[y % 4, x % 4]:
                c = tuple(cv.a[y, x])
                cv.put(x, y, 'O' if c == tuple(P['M']) else 'M')
    # ash door + feet
    for y in range(166, 174):
        for x in range(214, 236):
            cv.put(x, y, 'K' if y in (166, 173) or x in (214, 235) else 'B2')

    # frying pan with two perch frying
    PY = ST - 6
    for x in range(146, 214):
        for y in range(PY - 6, PY + 1):
            e = ((x - 180) / 34) ** 2
            if e <= 1:
                cv.put(x, y, 'L' if y == PY - 6 else ('K' if y == PY or abs(x - 180) > 31 else 'B1' if y == PY - 5 else 'B2'))
    for x in range(214, 244):
        cv.put(x, PY - 4 - (x - 214) // 6, 'K')
        cv.put(x, PY - 3 - (x - 214) // 6, 'B2')
    if not cold:
        cooked_perch(cv, 152, PY - 9, 26, facing=-1)
        cooked_perch(cv, 207, PY - 11, 22, facing=1)
    # steam
    for k, sx in enumerate(() if cold else (160, 176, 196)):
        for y in range(PY - 46, PY - 14):
            x = sx + 3 * math.sin((y + k * 7) / 5)
            if BAYER[y % 4, int(x) % 4] < 0.55 - (PY - 14 - y) / 80:
                cv.put(x, y, 'S' if y > PY - 30 else 'L')

    # woodpile right of the stove
    for k, (lx, ly) in enumerate(((262, 168), (276, 168), (290, 168), (304, 168), (269, 156), (283, 156), (297, 156), (276, 144), (290, 144))):
        for y in range(ly - 6, ly + 7):
            for x in range(lx - 7, lx + 8):
                d = math.hypot(x - lx, y - ly)
                if d <= 6.5:
                    c = 'M' if d > 5.5 else ('Y' if d < 1.5 else ('O' if int(d) % 2 else 'Y'))
                    if d > 6:
                        c = 'K'
                    cv.put(x, y, c)
    # axe leaning
    cv.line(254, 176, 262, 132, 'O'); cv.line(255, 176, 263, 132, 'M')
    for y in range(128, 138):
        for x in range(258, 270):
            if (x - 258) + (y - 128) * 0.6 < 9 and y - 128 < 8 and x >= 260 + (y - 128) // 3:
                cv.put(x, y, 'S' if x < 263 else 'I')

    # bucket + rod by the door, bottom-left
    for y in range(156, FLOOR):
        w = 11 + (y - 156) // 7
        for x in range(46 - w, 46 + w):
            cv.put(x, y, 'K' if x in (46 - w, 46 + w - 1) or y == 156 else ('S' if x < 40 else 'I'))
    for x in range(36, 57):
        cv.put(x, 151 + int(abs(x - 46) * 0.3), 'K')
    cv.line(122, 176, 128, 120, 'K'); cv.line(123, 176, 129, 120, 'B2'); cv.line(128, 120, 130, 104, 'Y')
    # tally calendar: days survived
    for y in range(36, 96):
        for x in range(262, 306):
            c = 'W' if BAYER[y % 4, x % 4] > .15 else 'S'
            if y < 46:
                c = 'R'
            if x in (262, 305) or y == 95:
                c = 'I'
            cv.put(x, y, c)
    cv.put(283, 34, 'K'); cv.put(283, 35, 'K')
    for k in range(4):
        x = 268 + k * 5
        for y in range(54, 66):
            cv.put(x, y, 'K')
    cv.line(265, 64, 287, 55, 'K')
    for k in range(2):
        x = 292 + k * 5
        for y in range(54, 66):
            cv.put(x, y, 'K')
    for x in range(268, 300):
        if x % 3:
            cv.put(x, 76, 'I'); cv.put(x, 84, 'I')
    if cold:
        inv = {tuple(int(c) for c in P[k]): k for k in P if len(k) <= 2}
        dk = {'O': 'M', 'M': 'B2', 'Y': 'O', 'W': 'S', 'S': 'I', 'R': 'M', 'G1': 'G2', 'I': 'B1'}
        for y in range(240):
            for x in range(320):
                if 22 <= x < 92 and 40 <= y < 112:
                    continue
                k = inv.get(tuple(int(c) for c in cv.a[y, x]))
                if k in dk and BAYER[y % 4, x % 4] < 0.75:
                    cv.put(x, y, dk[k])
    return cv


if __name__ == '__main__':
    import sys
    build().save('out/cabin.png')
    build(cold=True).save('out/starved.png')
