"""Replace the farmhouse + cellar with an underground bunker. Input out/world_woods.png (1280 wide)."""
import math
import numpy as np
from PIL import Image
from pix import Canvas, BAYER, P

HOR, SNOW_B = 40, 52
X0, X1 = 320, 526          # home section (old farm), lake starts at 534
RX0, RX1, RY0, RY1 = 350, 504, 74, 152   # room interior
HATCH = 456
PIPE = 377
import os
COLD = os.environ.get("COLD") == "1"
FLOOR = RY1

src = np.array(Image.open('src/world.png').convert('RGB'))
ww = np.array(Image.open('out/world_woods.png').convert('RGB'))
cv = Canvas(w=1280, seed=41)
cv.a[:] = ww
rng = cv.rng
n = cv.noise(6, 9)

# --- sky + forest wall over the home section
cv.a[:HOR + 2, X0:X1 + 8] = src[:HOR + 2, 214:214 + (X1 + 8 - X0)]
x = X0 - 4
while x < X1 + 6:
    cv.spruce(x, HOR + 10, rng.randint(26, 40), 'K', 'G2', 'W', tier=5)
    x += rng.randint(6, 10)
# snow ground
snow = ['w4', 'w3', 'w2', 'w0']
for y in range(HOR + 8, SNOW_B + 3):
    for x in range(X0, X1 + 8):
        f = (y - HOR - 8) / (SNOW_B - HOR - 5)
        cv.put(x, y, cv.ramp(x, y, snow, 0.9 + f * 1.9 + (n[y, x] - .5) * 1.4))
# soil (mirrored copy of the original soil columns left of the cellar)
for x in range(X0, X1 + 8):
    k = x - X0
    p = k % 252
    sx = p if p < 126 else 251 - p
    cv.a[SNOW_B + 3:, x] = src[SNOW_B + 3:, sx]
for x in range(X0, X1 + 8):
    cv.put(x, SNOW_B + 3, 'S')

# --- earth berm (snowy mound) over the bunker
for x in range(356, 500):
    h = 9 * math.sin(math.pi * (x - 356) / 144) ** 0.8
    for y in range(int(SNOW_B - h), SNOW_B + 3):
        t = (y - (SNOW_B - h)) / 6 + (n[y, x] - .5) * .8
        cv.put(x, y, cv.ramp(x, y, ['W', 'S', 'I'], t))
# stovepipe through the mound with a cap and smoke
for y in range(SNOW_B - 22, SNOW_B - 4):
    cv.put(PIPE - 1, y, 'K'); cv.put(PIPE, y, 'B1'); cv.put(PIPE + 1, y, 'B2'); cv.put(PIPE + 2, y, 'K')
for x in range(PIPE - 3, PIPE + 5):
    cv.put(x, SNOW_B - 23, 'K'); cv.put(x, SNOW_B - 24, 'S')
for k in range(0 if COLD else 10):
    sx = PIPE + 1 + int(4 * math.sin(k * 0.8)) + k // 2
    cv.disc(sx, SNOW_B - 27 - k * 3, 1.2 + k * 0.15, 'L' if k < 5 else 'B1')
# hatch: plank frame flush with the snow, lid propped open
for x in range(HATCH - 7, HATCH + 8):
    cv.put(x, SNOW_B - 1, 'K'); cv.put(x, SNOW_B, 'M')
for y in range(SNOW_B - 14, SNOW_B - 1):
    for x in range(HATCH + 7, HATCH + 10):
        cv.put(x - (y - SNOW_B + 14) // 4 + 3, y, 'O' if x == HATCH + 8 else 'M')
# small woodpile at the hatch, and the sled path
for k, (lx, ly) in enumerate(((476, 48), (482, 48), (488, 48), (479, 44), (485, 44))):
    cv.disc(lx, ly, 2.6, 'K'); cv.disc(lx, ly, 1.9, 'M'); cv.put(lx, ly, 'Y')

# --- the bunker room, cut away
# outer shoring: log ceiling (end-on) and plank walls
for y in range(RY0 - 8, RY1 + 6):
    for x in range(RX0 - 6, RX1 + 7):
        cv.put(x, y, 'K')
for k, lx in enumerate(range(RX0 - 4, RX1 + 5, 7)):  # ceiling logs, end-on
    cv.disc(lx + 3, RY0 - 4, 3.4, 'M'); cv.disc(lx + 3, RY0 - 4, 2.2, 'O'); cv.put(lx + 3, RY0 - 4, 'Y')
for y in range(RY0, RY1):
    for x in range(RX0, RX1):
        band = (y - RY0) % 9
        c = 'M'
        if band == 8:
            c = 'K'
        elif band == 0 and BAYER[y % 4, x % 4] < .4:
            c = 'O'
        if (x - RX0) % 38 in (0, 1, 2):        # upright posts
            c = 'O' if (x - RX0) % 38 == 1 else 'K'
        cv.put(x, y, c)
for y in range(RY1, RY1 + 4):
    for x in range(RX0 - 2, RX1 + 2):
        cv.put(x, y, 'K' if y == RY1 or (x * 5 + y) % 23 == 0 else ('O' if y == RY1 + 1 else 'M'))

# shaft from the hatch down to the room, with a ladder
for y in range(SNOW_B + 1, RY0):
    for x in range(HATCH - 6, HATCH + 7):
        cv.put(x, y, 'K' if x in (HATCH - 6, HATCH + 6) else 'B2')
for y in range(SNOW_B + 1, RY1):
    cv.put(HATCH - 4, y, 'O'); cv.put(HATCH + 4, y, 'O')
    if y % 5 == 0:
        for x in range(HATCH - 3, HATCH + 4):
            cv.put(x, y, 'O')
    if y % 5 == 1:
        for x in range(HATCH - 3, HATCH + 4):
            cv.put(x, y, 'M')
# night sky glimpse at the top of the shaft
for x in range(HATCH - 5, HATCH + 6):
    cv.put(x, SNOW_B + 1, 'B1')

# stove: small brick stove with the iron top and the pipe up through the ceiling
SX0, SX1, ST = 360, 394, 124
for y in range(RY0 - 8, ST):
    cv.put(PIPE - 1, y, 'K'); cv.put(PIPE, y, 'B1'); cv.put(PIPE + 1, y, 'B2'); cv.put(PIPE + 2, y, 'K')
for y in range(SNOW_B + 3, RY0 - 8):
    cv.put(PIPE - 1, y, 'K'); cv.put(PIPE, y, 'B1'); cv.put(PIPE + 1, y, 'B2'); cv.put(PIPE + 2, y, 'K')
for y in range(ST, FLOOR):
    for x in range(SX0, SX1):
        brick = ((y - ST) % 5 == 4) or ((x - SX0 + ((y - ST) // 5) * 4) % 8 == 0)
        c = 'K' if x in (SX0, SX1 - 1) else ('M' if brick else ('R' if (x + y) % 7 else 'O'))
        cv.put(x, y, c)
for x in range(SX0 - 2, SX1 + 2):
    cv.put(x, ST - 1, 'K'); cv.put(x, ST - 2, 'B2')
# firebox glow
for y in range(ST + 10, ST + 22):
    for x in range(SX0 + 7, SX1 - 7):
        t = 3.0 - (ST + 22 - y) / 12 * 2.2 + 0.5 * math.sin(x / 2.0 + y / 3)
        cv.put(x, y, cv.ramp(x, y, ['K', 'B2', 'B1'] if COLD else ['K', 'R', 'O', 'Y'], t * (0.5 if COLD else 1)))
# pan
for x in range(366, 390):
    cv.put(x, ST - 3, 'K'); cv.put(x, ST - 4, 'L')
cv.line(390, ST - 4, 398, ST - 7, 'K')
# warm light pool on the floor and walls
for y in range(RY0, FLOOR):
    for x in range(RX0, RX1):
        d = math.hypot((x - 377) * 0.6, (y - (ST + 16)) * 0.9)
        if not COLD and 18 < d < 48 and (48 - d) / 70 > BAYER[y % 4, x % 4]:
            if tuple(cv.a[y, x]) == tuple(P['M']):
                cv.put(x, y, 'O')

# woodbox with logs
for y in range(FLOOR - 12, FLOOR):
    for x in range(398, 420):
        cv.put(x, y, 'K' if x in (398, 419) or y == FLOOR - 12 else 'M')
for k, lx in enumerate((402, 408, 414, 405, 411)):
    ly = FLOOR - 15 if k < 3 else FLOOR - 19
    cv.disc(lx, ly, 2.6, 'K'); cv.disc(lx, ly, 1.9, 'M'); cv.put(lx, ly, 'Y')

# shelf with jars + hanging lantern + dried fish
for x in range(400, 444):
    cv.put(x, 98, 'O'); cv.put(x, 99, 'K')
for jx, col in ((403, 'R'), (411, 'Y'), (419, 'G1'), (427, 'R'), (435, 'Y')):
    for y in range(90, 98):
        for x in range(jx, jx + 6):
            cv.put(x, y, 'S' if y < 92 else ('I' if x in (jx, jx + 5) else col))
cv.line(426, RY0, 426, 80, 'K')
cv.sprite(424, 80, ['.kk.', 'kyyk', 'kWyk', 'kkkk'], {'k': 'K', 'y': 'Y', 'W': 'W'})
for y in range(76, 96):
    for x in range(412, 440):
        d = math.hypot(x - 426, y - 83)
        if 3 < d < 12 and (12 - d) / 18 > BAYER[y % 4, x % 4] and tuple(cv.a[y, x]) == tuple(P['M']):
            cv.put(x, y, 'O')
for k, fx in enumerate(range(360, 396, 9)):
    cv.line(fx, RY0, fx, RY0 + 3, 'S')
    for y in range(RY0 + 4, RY0 + 14):
        w = int(2 * math.sin(math.pi * (y - RY0 - 4) / 10)) + 1
        for x in range(fx - w, fx + w + 1):
            cv.put(x, y, 'Y' if x == fx - w else ('O' if abs(x - fx) < w else 'M'))

# bunk bed with a red blanket and pillow
BX0, BX1 = 468, 502
for y in range(FLOOR - 16, FLOOR):
    for x in range(BX0, BX1):
        if y < FLOOR - 10:
            c = 'W' if x < BX0 + 7 else ('R' if (x // 3 + y // 2) % 2 else 'M')
            if y == FLOOR - 16:
                c = 'K'
        elif y == FLOOR - 10:
            c = 'O'
        else:
            c = 'K' if x in (BX0, BX0 + 1, BX1 - 2, BX1 - 1) else 'M'
        cv.put(x, y, c)
# tally of days on the wall above the bunk
for y in range(84, 104):
    for x in range(474, 498):
        cv.put(x, y, 'S' if BAYER[y % 4, x % 4] > .2 else 'W')
for k in range(4):
    cv.line(477 + k * 4, 88, 477 + k * 4, 99, 'K')
cv.line(475, 97, 492, 90, 'K')

cv.save('out/world_v4_cold.png' if COLD else 'out/world_v4.png')
Image.open('out/world_v4.png').crop((300, 0, 560, 170)).resize((780, 510), Image.NEAREST).save('/tmp/bk.png')
