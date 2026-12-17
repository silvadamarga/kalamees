"""Woods west of the farm: a 320px strip prepended to the world (new world 1280 wide), plus tree/axe/log sprites."""
import math
import numpy as np
from PIL import Image
from pix import Canvas, BAYER, P

KEY = (255, 0, 255)
HOR, SNOW_B = 40, 52


def rgba_save(cv, path):
    a = cv.a
    out = np.zeros(a.shape[:2] + (4,), np.uint8); out[..., :3] = a
    out[..., 3] = np.where((a == KEY).all(-1), 0, 255)
    Image.fromarray(out, 'RGBA').save(path)


def strip():
    src = np.array(Image.open('src/world.png').convert('RGB'))
    cv = Canvas(w=320, seed=31)
    rng = cv.rng
    n1, n2 = cv.noise(16, 3), cv.noise(6, 5)
    cv.a[:HOR + 2] = src[:HOR + 2, 214:534]
    # dense dark forest wall
    for layer, (lo, hi, step, dark, light) in enumerate(((24, 34, (5, 8), 'B2', 'B1'), (30, 44, (7, 11), 'K', 'G2'))):
        x = -4
        while x < 324:
            cv.spruce(x, HOR + 8 + layer * 2, rng.randint(lo, hi), dark, light, 'W' if layer else 'S', tier=5)
            x += rng.randint(*step)
    # snow ground
    snow = ['w4', 'w3', 'w2', 'w0']
    for y in range(HOR + 6, SNOW_B + 3):
        for x in range(320):
            f = (y - HOR - 6) / (SNOW_B - HOR - 3)
            if y < HOR + 10 and BAYER[y % 4, x % 4] > f * 2:
                continue
            t = 0.9 + f * 1.9 + (n1[y, x] - .5) * 1.4 + 0.4 * math.sin(x / 19 + y * 0.3)
            cv.put(x, y, cv.ramp(x, y, snow, t))
    for _ in range(50):
        cv.put(rng.randrange(320), rng.randrange(HOR + 10, SNOW_B), 'W')
    # soil: mirrored copy of the old strip's soil left of the cellar, so the seam is invisible
    for x in range(320):
        k = 319 - x
        p = k % 252
        sx = p if p < 126 else 251 - p
        cv.a[SNOW_B + 3:, x] = src[SNOW_B + 3:, sx]
    # blend the seam into the old strip's first column rows
    cv.quantize()
    world = np.concatenate([cv.a, src], axis=1)
    Image.fromarray(world).save('out/world_woods.png')
    return world


def tree(kind):
    """Choppable tree sprite, base centre at (16, 63) of a 32x64 canvas."""
    cv = Canvas(w=32, h=64, seed={'spruce': 1, 'birch': 2, 'pine': 3}[kind]); cv.a[:] = KEY
    rng = cv.rng
    if kind == 'spruce':
        for y in range(52, 64):
            cv.put(15, y, 'M'); cv.put(16, y, 'M'); cv.put(17, y, 'K')
        cv.spruce(16, 58, 56, 'G2', 'G1', 'W', tier=6)
        for y in range(2, 58):  # dark edge so it reads against the forest wall
            row = [x for x in range(32) if tuple(cv.a[y, x]) != KEY]
            if row:
                cv.put(row[0], y, 'K')
    elif kind == 'birch':
        for y in range(18, 64):
            for x in (14, 15, 16, 17):
                c = 'W' if x < 16 else 'S'
                if (y * 7 + x * 3) % 11 == 0 or (y % 9 == 4 and x != 17):
                    c = 'K'
                cv.put(x, y, c)
        for k, (bx, by, d) in enumerate(((14, 30, -1), (17, 26, 1), (14, 22, -1), (17, 36, 1))):
            for s in range(7):
                cv.put(bx + d * s, by - s // 2, 'M' if s > 2 else 'S')
        # sparse yellow-brown winter crown with snow
        for _ in range(160):
            a = rng.random() * math.pi; r = rng.random() ** .5
            x = 16 + math.cos(a) * r * 13; y = 20 - math.sin(a) * r * 18
            cv.put(x, y, rng.choice(['M', 'M', 'O', 'K']))
        for _ in range(30):
            a = rng.random() * math.pi; r = 0.6 + rng.random() * .4
            cv.put(16 + math.cos(a) * r * 12, 19 - math.sin(a) * r * 17, 'W')
    else:  # pine: tall orange trunk, umbrella crown
        for y in range(16, 64):
            for x in (14, 15, 16, 17):
                cv.put(x, y, 'O' if x == 15 else ('R' if x == 14 and y % 5 == 0 else ('M' if x == 17 else 'O' if (x + y) % 3 else 'M')))
        for cx, cy, rx, ry in ((16, 12, 14, 6), (9, 18, 7, 4), (23, 17, 7, 4)):
            for y in range(cy - ry, cy + ry + 1):
                for x in range(cx - rx, cx + rx + 1):
                    e = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
                    if e <= 1:
                        c = 'W' if y < cy - ry * 0.5 and BAYER[y % 4, x % 4] < .6 else ('G1' if e < .4 and y < cy else 'G2')
                        if e > .85:
                            c = 'K'
                        cv.put(x, y, c)
    # snow at the base
    for x in range(9, 24):
        cv.put(x, 63, 'S')
    return cv


def stump():
    cv = Canvas(w=16, h=8); cv.a[:] = KEY
    for y in range(2, 8):
        for x in range(4, 12):
            cv.put(x, y, 'K' if x in (4, 11) else ('O' if y == 2 else 'M'))
    for x in range(5, 11):
        cv.put(x, 1, 'Y' if 6 < x < 9 else 'O')
    for x in range(2, 14):
        cv.put(x, 7, 'S')
    cv.put(7, 0, 'W'); cv.put(8, 0, 'W')
    return cv


def chop_frames():
    base = np.array(Image.open('src/player_r.png').convert('RGBA'))
    out = []
    for up in (True, False):
        cv = Canvas(w=30, h=30); cv.a[:] = KEY
        for y in range(28):
            for x in range(16):
                if base[y, x, 3] > 128:
                    cv.put(x + 2, y + 2, base[y, x, :3])
        if up:  # axe raised over the shoulder
            cv.line(14, 14, 20, 2, 'O'); cv.line(15, 14, 21, 2, 'M')
            for y in range(0, 6):
                for x in range(19, 25):
                    if x - 19 >= y - 1 and y < 5:
                        cv.put(x, y, 'S' if y < 3 else 'I')
        else:  # axe swung down and out
            cv.line(14, 16, 26, 20, 'O'); cv.line(14, 17, 26, 21, 'M')
            for y in range(16, 26):
                for x in range(25, 29):
                    if 17 <= y <= 24:
                        cv.put(x, y, 'S' if x < 27 else 'I')
            for (x, y) in ((29, 18), (29, 22), (28, 15)):
                cv.put(x, y, 'Y')  # chips flying
        out.append(cv)
    return out


def flame():
    cv = Canvas(w=7, h=8); cv.a[:] = KEY
    cv.sprite(0, 0, ['...K...', '..KRK..', '.KRRK..', '.KROYK.', 'KROYYRK', 'KROYYRK', '.KROOK.', '..KKK..'],
              {'K': 'K', 'R': 'R', 'O': 'O', 'Y': 'Y'})
    return cv


def flame_out():
    cv = Canvas(w=7, h=8); cv.a[:] = KEY
    cv.sprite(0, 0, ['...K...', '..KBK..', '.KBBK..', '.KBLLK.', 'KBLLLBK', 'KBLLLBK', '.KBBBK.', '..KKK..'],
              {'K': 'K', 'B': 'B1', 'L': 'L'})
    return cv


if __name__ == '__main__':
    w = strip()
    for k in ('spruce', 'birch', 'pine'):
        rgba_save(tree(k), 'out/tree_%s.png' % k)
    rgba_save(stump(), 'out/stump.png')
    up, down = chop_frames()
    rgba_save(up, 'out/chop_up.png'); rgba_save(down, 'out/chop_down.png')
    rgba_save(flame(), 'out/flame.png'); rgba_save(flame_out(), 'out/flame_out.png')
    # preview: woods with trees placed
    from ice import paste
    cv = Canvas(w=440, seed=1)
    cv.a[:] = w[:, :440]
    TREES = [(40, 'pine'), (82, 'spruce'), (122, 'birch'), (166, 'spruce'), (206, 'birch'), (250, 'spruce'), (290, 'spruce')]
    for x, k in TREES:
        paste(cv, 'out/tree_%s.png' % k, x - 16, SNOW_B - 63 + 2)
    paste(cv, 'out/stump.png', 206 - 8, SNOW_B - 7 + 2)
    paste(cv, 'out/chop_up.png', 100, SNOW_B - 29 + 2 - 2)
    cv.save('out/woods_preview.png')
    Image.open('out/woods_preview.png').crop((0, 0, 440, 120)).resize((1320, 360), Image.NEAREST).save('/tmp/wp.png')
    print('ok')
