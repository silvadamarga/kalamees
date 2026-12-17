"""Perch drawn from a real body profile, 16-colour palette."""
import math
from pix import BAYER

DIM = {'Y': 'G1', 'S': 'I', 'G1': 'G2', 'R': 'M', 'O': 'R', 'W': 'S', 'G2': 'Q3', 'K': 'Q3'}


def _top(u, Hd):
    # mouth -> steep hump behind the head -> slim tail stalk
    if u <= 0.32:
        return -Hd * (0.06 + 0.44 * math.sin(math.pi / 2 * u / 0.32) ** 0.85)
    return -Hd * (0.12 + 0.38 * math.cos(math.pi / 2 * min(1, (u - 0.32) / 0.54)))


def _bot(u, Hd):
    if u <= 0.42:
        return Hd * (0.10 + 0.34 * math.sin(math.pi / 2 * u / 0.42) ** 0.9)
    return Hd * (0.11 + 0.33 * math.cos(math.pi / 2 * min(1, (u - 0.42) / 0.44)))


def perch(cv, mx, my, L, facing=-1, dim=False):
    """(mx, my) = mouth tip. facing=-1: head points left."""
    Hd = L * 0.31
    sgn = 1 if facing == -1 else -1
    px = {}

    def setp(lx, y, c):
        px[(int(round(mx + sgn * lx)), int(round(y)))] = c

    n = int(round(L))
    for i in range(n + 1):
        u = i / L
        if u <= 0.87:
            t, b = my + _top(u, Hd), my + _bot(u, Hd)
            y0, y1 = int(math.floor(t + 0.5)), int(math.floor(b + 0.5))
            for y in range(y0, y1 + 1):
                v = (y - t) / max(1.0, b - t)
                d = BAYER[y % 4, i % 4] * 0.14 - 0.07
                vv = v + d
                c = 'G2' if vv < 0.16 else 'G1' if vv < 0.44 else 'Y' if vv < 0.72 else 'S'
                if u < 0.2 and 0.3 < vv < 0.72:
                    c = 'Y' if (i + y) % 2 else 'G1'     # bronze cheek
                # tapering vertical bars, slanted back toward the belly
                if u > 0.25:
                    for k, s in enumerate((0.31, 0.40, 0.49, 0.58, 0.67, 0.76)):
                        end = 0.66 if k % 2 == 0 else 0.52
                        width = (0.9 - 0.6 * v) * (L / 26)
                        if v < end and abs(u + (v - 0.2) * 0.05 - s) * L < width:
                            c = 'G2'
                # gill cover edge
                if abs(u - (0.21 - 0.05 * abs(v - 0.5))) * L < 0.55 and 0.15 < v < 0.9:
                    c = 'G2'
                # pectoral fin
                if 0.23 < u < 0.34 and 0.5 < v < 0.66 and (u - 0.23) < (0.66 - v) * 0.7:
                    c = 'O'
                # mouth line
                if u < 0.09 and abs(y - (my + Hd * 0.03)) < 0.6:
                    c = 'G2'
                if v > 0.88 and u > 0.12:
                    c = 'S'
                setp(i, y, c)
            # spiny first dorsal with the black spot at its rear base
            if 0.3 <= u <= 0.56:
                f = (u - 0.3) / 0.26
                fh = Hd * 0.42 * min(1, f * 4) * (1 - 0.35 * f)
                for k in range(1, int(round(fh)) + 1):
                    c = 'G1' if (i % 2 == 0 and k >= fh - 1) else 'G2'
                    if f > 0.78 and k <= 2:
                        c = 'K'
                    setp(i, t - k + 0.5, c)
            # soft second dorsal
            if 0.59 <= u <= 0.75:
                fh = Hd * 0.3 * math.sin(math.pi * (u - 0.59) / 0.16)
                for k in range(1, int(round(fh)) + 1):
                    setp(i, t - k + 0.5, 'G1' if k == 1 else 'G2')
            # red pelvic fin, angled back
            if 0.27 <= u <= 0.37:
                fh = Hd * 0.42 * (1 - (u - 0.27) / 0.1) + 1
                for k in range(1, int(round(fh)) + 1):
                    setp(i, b + k - 0.5, 'R' if k < fh - 0.5 else 'O')
            # red anal fin
            if 0.66 <= u <= 0.77:
                fh = Hd * 0.3 * math.sin(math.pi * (u - 0.66) / 0.11) + 0.5
                for k in range(1, int(round(fh)) + 1):
                    setp(i, b + k - 0.5, 'R')
    # forked tail
    cy = my + (_top(0.86, Hd) + _bot(0.86, Hd)) / 2
    for i in range(int(L * 0.85), int(L * 1.06) + 1):
        u = i / L
        s = min(1, max(0, (u - 0.85) / 0.2))
        e = Hd * (0.13 + 0.5 * s)
        if s > 0.85:
            e -= Hd * (s - 0.85) * 1.6
        notch = Hd * 0.5 * max(0, (s - 0.4) / 0.6)
        for yy in range(int(-e), int(e) + 1):
            if abs(yy) < notch:
                continue
            c = 'G1' if yy < 0 else 'O'
            if abs(yy) >= e - 1:
                c = 'O' if yy < 0 else 'R'
            setp(i, cy + yy, c)
    # eye: gold iris, black pupil, a glint
    ex, ey = 0.11 * L, my + Hd * (-0.14)
    setp(ex, ey, 'K')
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        setp(ex + dx, ey + dy, 'Y')
    if L >= 26:
        setp(ex - 1, ey - 1, 'W')
    # selective dark outline
    keys = set(px)
    for (x, y) in list(keys):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = (x + dx, y + dy)
            if q not in keys:
                cv.put(q[0], q[1], 'Q3')
    for (x, y), c in px.items():
        cv.put(x, y, DIM.get(c, c) if dim else c)
