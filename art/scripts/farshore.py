"""Extend the live world strip (960 wide) with a wooded far shore: 1120x240."""
import math
import numpy as np
from PIL import Image
from pix import Canvas, BAYER, P

W2 = 1120
src = np.array(Image.open('src/world.png').convert('RGB'))
cv = Canvas(w=W2, seed=21)
cv.a[:, :960] = src
cv.a[:, 960:] = src[:, 800:960]
rng = cv.rng
n = cv.noise(7, 8)
SNOW_B, ICE_B = 52, 64


def bank(x):
    # lake bottom rising steeply to the far shore
    t = min(1, max(0, (x - 930) / 80))
    return 182 - (182 - ICE_B) * (t * t * (3 - 2 * t))


LAND = 1004
for x in range(930, W2):
    b = int(bank(x))
    for y in range(ICE_B + 1, 240):
        if y >= b:
            t = (y - b) / 14 + (n[y, x] - .5) * 0.9
            c = cv.ramp(x, y, ['M', 'K'], t)
            if y == b and BAYER[y % 4, x % 4] < .5:
                c = 'Q3'
            cv.put(x, y, c)
# land: replace ice slab with frozen soil, snow surface on top
for x in range(LAND, W2):
    top = SNOW_B + 3
    for y in range(SNOW_B - 1, 240):
        if y < top:
            c = 'W' if y == SNOW_B - 1 else 'S'
        else:
            t = (y - top) / 30 + (n[y, x] - .5) * 1.0
            c = cv.ramp(x, y, ['M', 'K'], t)
            if y == top:
                c = 'S'
        cv.put(x, y, c)
# soft shoreline transition
for x in range(LAND - 6, LAND):
    for y in range(SNOW_B - 1, SNOW_B + 3):
        cv.put(x, y, 'S')
# tall spruce forest on the far shore
x = LAND + 6
while x < W2 + 6:
    h = rng.randint(26, 40)
    cv.spruce(x, SNOW_B - 1, h, 'K', 'G2', 'W', tier=5)
    x += rng.randint(8, 13)
# snow drift in front of the trees
for x in range(LAND, W2):
    hgt = 2 + int(2 * math.sin(x / 9))
    for y in range(SNOW_B - 1 - hgt, SNOW_B):
        cv.put(x, y, 'S' if y > SNOW_B - 1 - hgt else 'W')
# frozen reeds at the shoreline
for rx in range(LAND - 26, LAND + 2, 3):
    h = rng.randint(8, 18)
    base = rng.randint(SNOW_B - 5, SNOW_B - 1)
    for k in range(h):
        cv.put(rx, base - k, 'O' if k % 3 else 'M')
# deadfall: a fallen spruce trunk lying on the snow
for x in range(1030, 1072):
    y = SNOW_B - 4 - (x - 1030) * 0.08
    cv.put(x, y, 'O'); cv.put(x, y + 1, 'M'); cv.put(x, y + 2, 'M'); cv.put(x, y + 3, 'K')
    if x % 7 == 0:
        cv.put(x, y - 1, 'W')
    if x % 9 == 3:
        cv.line(x, y, x + 3, y - 5, 'M')
for y in range(int(SNOW_B - 8), SNOW_B):
    for x in range(1026, 1032):
        d = math.hypot(x - 1029, y - (SNOW_B - 5))
        if d < 3.6:
            cv.put(x, y, 'Y' if d < 1.2 else ('O' if d < 2.6 else 'M'))
# chopping stump with the axe stuck in
for y in range(SNOW_B - 7, SNOW_B):
    for x in range(1080, 1090):
        cv.put(x, y, 'O' if y == SNOW_B - 7 else ('M' if x not in (1080, 1089) else 'K'))
cv.line(1086, SNOW_B - 8, 1093, SNOW_B - 16, 'O')
for y in range(SNOW_B - 10, SNOW_B - 6):
    for x in range(1081, 1087):
        cv.put(x, y, 'S' if x < 1084 else 'I')
# a neat stack of split logs (riit)
for row, (y0, n_) in enumerate(((SNOW_B - 4, 5), (SNOW_B - 10, 4), (SNOW_B - 16, 3))):
    for k in range(n_):
        lx, ly = 1098 + row * 3 + k * 6, y0
        for y in range(ly - 3, ly + 3):
            for x in range(lx - 3, lx + 3):
                d = math.hypot(x - lx + .5, y - ly + .5)
                if d <= 3:
                    cv.put(x, y, 'K' if d > 2.6 else ('M' if d > 1.8 else 'Y'))
# remove the far tent copy if any duplicated into the new section (tent was at 782 only), fine
cv.save('out/world_wide.png')
Image.open('out/world_wide.png').crop((800, 0, 1120, 120)).resize((960, 360), Image.NEAREST).save('/tmp/fs.png')
