import numpy as np
from PIL import Image
from pix import Canvas, P
from fish import perch
from pike import pike
from cabin import cooked_perch

KEY = (255, 0, 255)


def tile(draw, w=22, h=14, name=''):
    cv = Canvas(w=w, h=h)
    cv.a[:] = KEY
    draw(cv)
    a = cv.a
    rgba = np.zeros((h, w, 4), np.uint8)
    rgba[..., :3] = a
    rgba[..., 3] = np.where((a == KEY).all(-1), 0, 255)
    Image.fromarray(rgba, 'RGBA').save('out/i_%s.png' % name)


def cooked_pike(cv, mx, my, L):
    tmp = Canvas(w=40, h=20); tmp.a[:] = KEY
    pike(tmp, 2, 10, L)
    m = {'G2': 'M', 'G1': 'O', 'Y': 'Y', 'S': 'Y', 'W': 'Y', 'O': 'R', 'R': 'M', 'K': 'K', 'Q3': 'K', 'M': 'K'}
    inv = {tuple(int(c) for c in P[k]): k for k in m}
    for y in range(20):
        for x in range(40):
            k = inv.get(tuple(int(c) for c in tmp.a[y, x]))
            if k:
                cv.put(mx + x - 2, my + y - 10, m[k])


tile(lambda cv: perch(cv, 2, 7, 17), name='perch_raw')
tile(lambda cv: cooked_perch(cv, 2, 7, 17), name='perch_cooked')
tile(lambda cv: cooked_perch(cv, 2, 7, 17, burnt=True), name='burnt')
tile(lambda cv: pike(cv, 1, 7, 20), name='pike_raw')
tile(lambda cv: cooked_pike(cv, 1, 7, 20), name='pike_cooked')


def heart(cv):
    rows = ['.KK.KK.', 'KRRKRRK', 'KRYRRRK', 'KRRRRRK', '.KRRRK.', '..KRK..', '...K...']
    cv.sprite(0, 0, rows, {'K': 'K', 'R': 'R', 'Y': 'O'})


def heart_empty(cv):
    rows = ['.KK.KK.', 'KBBKBBK', 'KBBBBBK', 'KBBBBBK', '.KBBBK.', '..KBK..', '...K...']
    cv.sprite(0, 0, rows, {'K': 'K', 'B': 'B1'})


def bowl(cv):
    rows = ['.Y.Y.Y..', '..Y.Y...', 'KKKKKKKK', 'KOOOOOOK', '.KOOOOK.', '..KKKK..']
    cv.sprite(0, 0, rows, {'K': 'K', 'O': 'O', 'Y': 'S'})


def log(cv):
    rows = ['..KKKKKKKKK.', '.KMMMMMMMMKYK', 'KMOMMMOMMMKOYK', 'KMMMOMMMMOKYOK', '.KMMMMMMMMKOK', '..KKKKKKKKKK']
    cv.sprite(0, 0, rows, {'K': 'K', 'M': 'M', 'O': 'O', 'Y': 'Y'})


tile(heart, 7, 7, 'heart')
tile(heart_empty, 7, 7, 'heart_empty')
tile(bowl, 8, 6, 'food')
tile(log, 14, 6, 'log')
print('icons ok')
