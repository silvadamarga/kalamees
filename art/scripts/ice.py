"""Ice screen v3: lines set in three holes, one tip-up flag is up, a pike takes the bait."""
import math
import numpy as np
from PIL import Image
from pix import Canvas, BAYER, P
from world import draw_hole, SNOW_B, ICE_B
from pike import pike
from fish import perch

TIPUP_LEG = {'w': 'O', 'm': 'M', 'k': 'K', 'r': 'R', 'o': 'O', 's': 'S', 'i': 'I', 'y': 'Y'}


def tipup(cv, hx, up):
    y = SNOW_B - 3
    for x in range(hx - 11, hx + 12):
        cv.put(x, y, 'O'); cv.put(x, y + 1, 'M')
    for k in range(1, 10):
        cv.put(hx, y - k, 'M'); cv.put(hx + 1, y - k, 'O' if k < 9 else 'M')
    cv.put(hx - 1, y - 6, 'K'); cv.put(hx + 2, y - 6, 'K')   # spool
    cv.put(hx - 1, y - 5, 'B1'); cv.put(hx + 2, y - 5, 'B1')
    if up:
        for k in range(10, 26):
            cv.put(hx + (1 if k > 18 else 0), y - k, 'S' if k % 2 else 'I')
        for yy in range(y - 26, y - 20):
            for xx in range(hx + 2, hx + 10):
                cv.put(xx + (1 if yy < y - 23 else 0) * 0, yy, 'R' if (yy - (y - 26)) < 4 or xx < hx + 8 else 'O')
            cv.put(hx + 2, yy, 'M')
    else:
        for k in range(2, 13):
            cv.put(hx + k, y - 1, 'I' if k % 2 else 'S')
        for yy in range(y - 3, y - 1):
            for xx in range(hx + 9, hx + 14):
                cv.put(xx, yy, 'R')
    # line into the water
    for yy in range(SNOW_B + 1, ICE_B + 60):
        if yy % 3:
            cv.put(hx, yy, 'S' if yy < ICE_B else 'I')


def paste(cv, path, x0, y0, flip=False):
    im = Image.open(path).convert('RGBA')
    if flip:
        im = im.transpose(Image.FLIP_LEFT_RIGHT)
    a = np.array(im)
    for y in range(a.shape[0]):
        for x in range(a.shape[1]):
            if a[y, x, 3] > 128:
                cv.put(x0 + x, y0 + y, a[y, x, :3])


def build(off=360):
    cv = Canvas(seed=3)
    w = np.array(Image.open('src/world.png').convert('RGB'))
    cv.a[:] = w[:, off:off + 320]
    holes = [(70, False), (170, True), (262, False)]
    for hx, up in holes:
        draw_hole(cv, hx)
    for hx, up in holes:
        tipup(cv, hx, up)
    # bait perch on each line
    for hx, up in holes:
        perch(cv, hx - 5, ICE_B + 62, 11, facing=-1, dim=not up)
    # the pike striking under the raised flag
    pike(cv, 176, ICE_B + 66, 64, facing=-1)
    # bubbles
    for k in range(6):
        cv.put(168 - k, ICE_B + 54 - k * 4, 'S')
    # angler walking toward the flag
    paste(cv, 'src/player_r.png', 128, SNOW_B - 29)
    return cv


if __name__ == '__main__':
    import sys
    cv = build()
    cv.save(sys.argv[1] if len(sys.argv) > 1 else 'out/ice_lines.png')
