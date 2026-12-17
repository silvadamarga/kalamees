import math
import numpy as np
from PIL import Image
from pix import Canvas, BAYER, P
from pike import pike
from ice import paste


def key_of(cv):
    inv = {tuple(int(c) for c in P[k]): k for k in ('K','B2','B1','L','I','S','W','O','Q3','Q2','Q1','G2','G1','M','R','Y')}
    return inv


def pike_catch():
    cv = Canvas(seed=9)
    w = np.array(Image.open('src/world.png').convert('RGB'))
    cv.a[:62] = w[:62, 560:880]
    n = cv.noise(10, 2)
    for y in range(52, 240):
        for x in range(320):
            t = 0.6 + (y - 52) / 188 * 2.2 + (n[y, x] - .5) * 1.2
            cv.put(x, y, cv.ramp(x, y, ['B1', 'I', 'S'], 2.4 - t * 0.6))
    rng = cv.rng
    for _ in range(160):
        cv.put(rng.randrange(320), rng.randrange(60, 240), 'W')
    # the hole, bottom-left, seen from above-ish (ellipse)
    for y in range(176, 222):
        for x in range(10, 110):
            e = ((x - 60) / 48) ** 2 + ((y - 199) / 20) ** 2
            if e <= 1:
                cv.put(x, y, 'S' if e > .8 else cv.ramp(x, y, ['Q1', 'Q2', 'Q3'], (1 - e) * 2.6))
    # ruler
    RY = 150
    for y in range(RY, RY + 12):
        for x in range(24, 300):
            c = 'Y' if y < RY + 10 else 'M'
            if y == RY:
                c = 'O'
            cv.put(x, y, c)
    for k, x in enumerate(range(28, 298, 3)):
        h = 6 if k % 10 == 0 else (4 if k % 5 == 0 else 2)
        for y in range(RY + 1, RY + 1 + h):
            cv.put(x, y, 'M')
    pike(cv, 30, 116, 250, facing=-1)
    # shadow under the fish on the snow
    return cv


def starved():
    cv = Canvas(seed=13)
    w = np.array(Image.open('src/world.png').convert('RGB'))
    cv.a[:] = w[:, 0:320]
    inv = key_of(cv)
    dark = {'Y': 'B2', 'O': 'M', 'W': 'S', 'S': 'I', 'I': 'L', 'L': 'B1', 'R': 'M', 'G1': 'G2'}
    for y in range(240):
        for x in range(320):
            k = inv.get(tuple(int(c) for c in cv.a[y, x]))
            if k in dark and not (x > 130 and k in ('Y', 'O') and False):
                cv.put(x, y, dark[k])
    # drifts burying the doorstep and the sled
    rng = cv.rng
    for x in range(320):
        h = 6 + 5 * math.sin(x / 23) + 3 * math.sin(x / 7 + 1)
        for y in range(int(52 - h), 56):
            cv.put(x, y, 'S' if y > 52 - h + 1 else 'W')
    # the sled, half buried, by the cellar
    for y in range(44, 50):
        for x in range(196, 214):
            if (x + y) % 2 == 0:
                cv.put(x, y, 'M')
    # snowfall
    for _ in range(420):
        x, y = rng.randrange(320), rng.randrange(240)
        cv.put(x, y, 'W' if rng.random() < .6 else 'S')
    return cv


if __name__ == '__main__':
    pike_catch().save('out/pike_catch.png')
    for f in ('pike_catch', 'starved'):
        Image.open('out/%s.png' % f).resize((960, 720), Image.NEAREST).save('/tmp/%s.png' % f)
