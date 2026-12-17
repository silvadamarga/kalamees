"""The side-scrolling world strip: farmhouse + cellar on the shore, then the frozen lake."""
import math, sys
from pix import Canvas, BAYER
from fish import perch

WW = 960
HOR, SNOW_B, ICE_B = 40, 52, 64
SHORE = 206                       # first lake column


def bot(x):
    """Lake-bottom y at column x (side view). Depth in metres = (bot - 64) / 23."""
    if x < SHORE:
        return ICE_B
    r = min(1.0, (x - SHORE) / 330)
    amp = min(1.0, (x - SHORE) / 120)
    y = 68 + 134 * (1 - (1 - r) ** 2) + amp * (10 * math.sin(x / 37) + 6 * math.sin(x / 13 + 1))
    if x > 820:
        y -= (x - 820) * 0.18
    return min(214, y)


def depth_m(x):
    return max(0.0, (bot(x) - ICE_B) / 23)


def build(seed=5, fish=True):
    cv = Canvas(w=WW, seed=seed)
    rng = cv.rng
    n1, n2 = cv.noise(16, 3), cv.noise(6, 5)

    # sky
    sky = ['s0', 's1', 's3', 's6', 's8', 's9']
    for y in range(HOR + 1):
        for x in range(WW):
            d = math.hypot((x - 880) * 0.5, (y - HOR) * 1.6)
            cv.put(x, y, cv.ramp(x, y, sky, 0.6 + (y / HOR) ** 1.3 * 4.0 + max(0, 1.3 - d / 40)))
    for _ in range(80):
        cv.put(rng.randrange(WW), rng.randrange(0, 12), 'L' if rng.random() < .75 else 'S')
    # far forest
    x = -3
    while x < WW + 4:
        cv.spruce(x, HOR + 1, rng.randint(5, 10), 'f3', 's6', None, tier=3)
        x += rng.randint(3, 6)
    x = -2
    while x < WW + 4:
        cv.spruce(x, HOR + 2, rng.randint(9, 17), 'f1', 'f2', 'w3', tier=4)
        x += rng.randint(5, 9)
    for xx in range(WW):
        cv.put(xx, HOR, 'f0'); cv.put(xx, HOR + 1, 'f1')
    # tall home forest behind the farm
    x = -4
    while x < 214:
        h = rng.randint(22, 36)
        cv.spruce(x, HOR + 6, h, 'K', 'G2', 'W', tier=5)
        x += rng.randint(6, 11)

    # snow plane (land + lake)
    snow = ['w4', 'w3', 'w2', 'w0']
    for y in range(HOR + 2, SNOW_B + 3):
        for x in range(WW):
            if x >= SHORE and y > SNOW_B - 1:
                continue
            f = (y - HOR - 2) / (SNOW_B - HOR - 2)
            t = 0.9 + f * 1.9 + (n1[y, x] - .5) * 1.4 + 0.4 * math.sin(x / 19 + y * 0.3)
            c = cv.ramp(x, y, snow, t)
            if y == HOR + 2 and BAYER[y % 4, x % 4] < .5:
                c = 'L'
            cv.put(x, y, c)
    for _ in range(130):
        cv.put(rng.randrange(WW), rng.randrange(HOR + 4, SNOW_B), 'W')

    # land cross-section (frozen soil)
    for x in range(SHORE):
        top = SNOW_B + 3
        for y in range(top, cv.h):
            t = (y - top) / 30 + (n2[y, x] - .5) * 1.0
            c = cv.ramp(x, y, ['M', 'K'], t)
            if y == top:
                c = 'S'
            cv.put(x, y, c)
    for sx, sy, r in ((30, 80, 4), (90, 100, 6), (150, 74, 3), (60, 140, 5), (170, 120, 4), (120, 170, 6), (20, 190, 5)):
        for y in range(sy - r, sy + r + 1):
            for x in range(sx - r - 2, sx + r + 3):
                if ((x - sx) / (r + 2)) ** 2 + ((y - sy) / r) ** 2 <= 1:
                    cv.put(x, y, 'L' if (y - sy) < -r / 3 else 'B2')
    for rx in (44, 110):
        x, y = rx, SNOW_B + 4
        for _ in range(30):
            cv.put(x, y, 'M' if (x + y) % 3 else 'O')
            x += rng.choice((-1, 0, 1)); y += 1

    # ice slab
    ice = ['i0', 'i1', 'i3']
    for x in range(SHORE, WW):
        cap = 1 + (1 if n2[SNOW_B, x] > .55 else 0)
        for y in range(SNOW_B - cap, SNOW_B + 1):
            cv.put(x, y, 'W' if y == SNOW_B - cap else 'S')
        under = ICE_B + (1 if n2[ICE_B, x] > .62 else 0)
        for y in range(SNOW_B + 1, under + 1):
            t = (y - SNOW_B) / (under - SNOW_B) * 1.9 + (n2[y, x] - .5) * 0.8
            if (y - SNOW_B) % 4 == 2 and n1[y, x] > .5:
                t -= 0.6
            cv.put(x, y, cv.ramp(x, y, ice, t))
        cv.put(x, under, 'B2')
    for _ in range(110):
        x, y = rng.randrange(SHORE + 2, WW), rng.randrange(SNOW_B + 3, ICE_B - 1)
        cv.put(x, y, 'W'); cv.put(x - 1, y + 1, 'S')
    for sx in range(240, WW, 67):
        x, y = sx + rng.randint(-15, 15), SNOW_B + 2
        while y < ICE_B:
            cv.put(x, y, 'B2' if rng.random() < .6 else 'S')
            x += rng.choice((-1, 0, 1)); y += 1

    # water + bottom
    water = ['qL', 'q0', 'q2', 'q4']
    for x in range(SHORE, WW):
        b = int(bot(x))
        for y in range(ICE_B + 1, cv.h):
            if y < b:
                f = (y - ICE_B) / 150
                cv.put(x, y, cv.ramp(x, y, water, 1.0 + f ** 0.9 * 2.15 + (n1[y, x] - .5) * 0.15))
            else:
                t = (y - b) / 14 + (n2[y, x] - .5) * 0.9
                c = cv.ramp(x, y, ['M', 'K'], t)
                if y == b and BAYER[y % 4, x % 4] < .5:
                    c = 'Q3'
                cv.put(x, y, c)
    for _ in range(260):
        x = rng.randrange(SHORE + 4, WW)
        y = rng.randrange(ICE_B + 4, int(bot(x)) - 2) if bot(x) > ICE_B + 8 else None
        if y:
            cv.put(x, y, 'Q1' if y < 140 else 'Q2')
    # stones, sunken log, weeds
    for sx in (300, 352, 470, 610, 628, 760, 905):
        sy, r = int(bot(sx)) + 1, rng.randint(2, 4)
        for y in range(sy - r, sy + 2):
            for x in range(sx - r - 1, sx + r + 2):
                if ((x - sx) / (r + 1)) ** 2 + ((y - sy) / r) ** 2 <= 1:
                    cv.put(x, y, 'L' if (x - sx) + (y - sy) < -1 else 'B2')
    lx0, lx1 = 660, 720
    cv.line(lx0, bot(lx0) - 1, lx1, bot(lx1) - 7, 'M')
    cv.line(lx0, bot(lx0), lx1, bot(lx1) - 6, 'K')
    cv.line(690, bot(690) - 4, 698, bot(690) - 14, 'M')

    def weed(bx, h, ph, amp=3):
        b = int(bot(bx))
        h = min(h, b - ICE_B - 3)
        for k in range(max(0, h)):
            t = k / max(1, h)
            x = bx + amp * math.sin(t * 3.2 + ph) * t
            y = b - k
            cv.put(x, y, 'G2'); cv.put(x + 1, y, 'K')
            if k % 4 == 2 and k < h - 2:
                side = 1 if (k // 4) % 2 else -1
                for s in range(1, 4 if t < .6 else 3):
                    cv.put(x + side * s + (1 if side > 0 else 0), y - (s // 2), 'G1' if s < 2 else 'G2')
    for bx in list(range(214, 430, 9)) + [520, 531, 590, 742, 751, 880, 892, 930, 941]:
        weed(bx, rng.randint(6, 30 if bx < 430 else 22), rng.random() * 6)

    # frozen reeds by the shore
    for rx in range(SHORE + 4, 272, 3):
        h = rng.randint(8, 22)
        base = rng.randint(SNOW_B - 6, SNOW_B - 1)
        lean = rng.choice((-1, 0, 0, 1))
        for k in range(h):
            cv.put(rx + (lean if k > h * .6 else 0), base - k, 'O' if k % 3 else 'M')
        cv.put(rx + lean, base - h, 'M'); cv.put(rx + lean, base - h - 1, 'M')

    # --- farmhouse ---
    HX0, HX1, HB = 18, 128, 50
    for y in range(22, HB + 1):
        for x in range(HX0, HX1 + 1):
            band = (y - 22) % 4
            c = 'K' if band == 3 else ('O' if band == 0 and BAYER[y % 4, x % 4] < .35 else 'M')
            cv.put(x, y, c)
        if (y - 22) % 4 != 3:
            for x in (HX0 - 2, HX0 - 1, HX1 + 1, HX1 + 2):
                cv.put(x, y, 'O' if (y - 22) % 4 == 1 else 'M')
    for y in range(6, 23):
        f = (y - 6) / 16
        x0, x1 = int(HX0 - 6 + (1 - f) * 10), int(HX1 + 6 - (1 - f) * 10)
        for x in range(x0, x1 + 1):
            cv.put(x, y, cv.ramp(x, y, ['W', 'S', 'I'], f * 1.6 + (n2[y, x] - .5) * .6))
    for x in range(HX0 - 6, HX1 + 7):
        cv.put(x, 23, 'B2'); cv.put(x, 24, 'K')
        if rng.random() < .35:
            for k in range(rng.randint(1, 3)):
                cv.put(x, 25 + k, 'I' if k else 'S')
    for wx in (34, 92):
        for y in range(29, 41):
            for x in range(wx - 1, wx + 13):
                edge = x in (wx - 1, wx + 12) or y in (29, 40)
                c = 'S' if edge else ('M' if x in (wx + 5, wx + 6) or y == 34 else 'Y')
                cv.put(x, y, c)
        for x in range(wx - 2, wx + 14):
            cv.put(x, 41, 'W')
        for y in range(HB - 1, SNOW_B + 2):
            for x in range(wx - 4, wx + 16):
                if BAYER[y % 4, x % 4] < .45:
                    cv.put(x, y, 'Y')
    for y in range(31, HB + 1):
        for x in range(62, 74):
            cv.put(x, y, 'K' if x in (62, 73) or y == 31 else ('M' if (x - 62) % 3 else 'K'))
    cv.put(71, 41, 'Y')
    for y in range(0, 14):
        for x in range(102, 109):
            cv.put(x, y, 'B2' if x < 105 else 'K')
    for k, (sx, sy, r) in enumerate(((104, -2, 2), (99, -6, 3))):
        cv.disc(sx, sy + 4, r, 'L')
    # lantern by the door
    cv.sprite(76, 40, ['.kk.', 'kyyk', 'kYyk', 'kkkk'], {'k': 'K', 'y': 'Y', 'Y': 'W'})

    # --- root cellar ---
    CX0, CX1 = 140, 194
    for y in range(26, SNOW_B + 1):
        for x in range(CX0, CX1 + 1):
            e = ((x - (CX0 + CX1) / 2) / ((CX1 - CX0) / 2)) ** 2 + ((y - SNOW_B) / 26) ** 2
            if e <= 1:
                cv.put(x, y, cv.ramp(x, y, ['W', 'S', 'I'], e * 1.4 + (x - CX0) / 90))
    for y in range(36, SNOW_B + 1):
        for x in range(152, 183):
            st = ((x // 5) + (y // 3)) % 2
            cv.put(x, y, 'L' if st and (x % 5) and (y % 3) else 'B2')
    for y in range(39, SNOW_B + 1):
        for x in range(160, 175):
            cv.put(x, y, 'K' if x in (160, 174) or y == 39 else ('M' if (x - 160) % 4 else 'K'))
    for x in range(156, 179):
        cv.put(x, 35, 'M'); cv.put(x, 34, 'W')
    cv.put(171, 46, 'Y')

    # footprints from the door to the lake
    for k, fx in enumerate(range(80, 330, 8)):
        fy = 49 + (k % 2) - (1 if fx > SHORE else 0)
        cv.put(fx, fy, 'I'); cv.put(fx + 1, fy, 'I')

    # another angler's tent far out
    TX = 782
    for k in range(14):
        for dx in range(-k, k + 1):
            cv.put(TX + dx, 34 + k, 'R' if dx < k * 0.3 else 'M')
    for x in range(TX - 16, TX + 17):
        cv.put(x, 48, 'I')
    cv.put(TX + 2, 44, 'Y')

    if fish:
        for (mx, my, L, f) in ((470, 150, 18, 1), (492, 156, 16, -1), (520, 148, 18, 1), (604, 170, 20, -1),
                               (690, 180, 22, 1), (850, 160, 18, -1), (330, 110, 14, 1)):
            if my < bot(mx) - 6:
                perch(cv, mx, my, L, facing=f, dim=True)
    return cv


def draw_hole(cv, hx):
    """A drilled hole at column hx (centre)."""
    for y in range(SNOW_B - 3, ICE_B + 1):
        for x in range(hx - 6, hx + 6):
            if x in (hx - 6, hx + 5):
                cv.put(x, y, 'B2' if y > SNOW_B - 2 else 'S')
            else:
                cv.put(x, y, cv.ramp(x, y, ['Q1', 'Q2'], (y - SNOW_B) / 10))
    for x in range(hx - 5, hx + 5):
        cv.put(x, SNOW_B - 2, 'Q1')
    cv.put(hx - 2, SNOW_B - 2, 'S')
    for dx, h in ((-9, 1), (-8, 2), (-7, 2), (6, 2), (7, 2), (8, 1)):
        for k in range(h):
            cv.put(hx + dx, SNOW_B - 3 - k, 'W' if k == h - 1 else 'S')
    # faint light below
    for y in range(ICE_B + 1, ICE_B + 40):
        hw = 4 + (y - ICE_B) * 0.25
        for x in range(int(hx - hw), int(hx + hw) + 1):
            a = (1 - abs(x - hx) / hw) * (1 - (y - ICE_B) / 40)
            if a * 0.8 > BAYER[y % 4, x % 4] and y < bot(x):
                cv.put(x, y, 'Q1')


if __name__ == '__main__':
    cv = build(fish='--nofish' not in sys.argv)
    cv.save(sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'out/world.png')
