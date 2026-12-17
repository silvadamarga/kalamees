"""Northern pike from a real body profile, 16-colour palette."""
import math
from pix import BAYER

DIM = {'Y': 'G1', 'S': 'I', 'G1': 'G2', 'R': 'M', 'O': 'R', 'W': 'S', 'G2': 'Q3', 'K': 'Q3'}


def _top(u, Hd):
    # long flat duck-bill snout, flat head, straight back, dips to the tail stalk
    if u <= 0.22:
        return -Hd * (0.12 + 0.30 * (u / 0.22) ** 0.8)
    if u <= 0.62:
        return -Hd * (0.42 + 0.08 * math.sin(math.pi * (u - 0.22) / 0.8))
    return -Hd * (0.46 - 0.26 * min(1, (u - 0.62) / 0.26) ** 1.2)


def _bot(u, Hd):
    if u <= 0.2:
        return Hd * (0.10 + 0.30 * (u / 0.2) ** 0.7)
    if u <= 0.6:
        return Hd * (0.40 + 0.08 * math.sin(math.pi * (u - 0.2) / 0.8))
    return Hd * (0.44 - 0.24 * min(1, (u - 0.6) / 0.28) ** 1.2)


def pike(cv, mx, my, L, facing=-1, dim=False):
    """(mx, my) = snout tip. facing=-1: head points left."""
    Hd = L * 0.17
    sgn = 1 if facing == -1 else -1
    px = {}

    def setp(lx, y, c):
        px[(int(round(mx + sgn * lx)), int(round(y)))] = c

    big = L >= 60
    n = int(round(L))
    for i in range(n + 1):
        u = i / L
        if u > 0.88:
            continue
        t, b = my + _top(u, Hd), my + _bot(u, Hd)
        y0, y1 = int(math.floor(t + 0.5)), int(math.floor(b + 0.5))
        for y in range(y0, y1 + 1):
            v = (y - t) / max(1.0, b - t)
            vv = v + BAYER[y % 4, i % 4] * 0.14 - 0.07
            c = 'G2' if vv < 0.2 else 'G1' if vv < 0.62 else 'S' if vv < 0.8 else 'W'
            # pale bean-shaped spots in loose rows on the flanks
            if u > 0.2 and 0.18 < v < 0.68:
                row = int(v * 5)
                ph = 0.5 * (row % 2)
                cell = (u * L / (2.4 if not big else 3.2)) + ph
                fx = cell - math.floor(cell)
                fy = (v * 5) - row
                hsh = ((int(cell) * 73856093) ^ (row * 19349663)) % 97 / 97.0
                cx_, cy_ = 0.5 + (hsh - 0.5) * 0.3, 0.5 + ((hsh * 7) % 1 - 0.5) * 0.3
                rr = 0.22 + 0.12 * ((hsh * 13) % 1)
                if ((fx - cx_) / 1.3) ** 2 + (fy - cy_) ** 2 < rr * rr and hsh > 0.15:
                    c = 'Y' if v < 0.5 else 'S'
            # gill cover curve
            if abs(u - (0.2 + 0.03 * math.sin(math.pi * v))) * L < 0.55 and 0.2 < v < 0.92:
                c = 'G2'
            # mouth line along the long snout
            if u < 0.17 and abs(y - (my + Hd * 0.06)) < 0.6:
                c = 'K'
            # pectoral fin
            if 0.21 < u < 0.29 and 0.6 < v < 0.82 and (u - 0.21) * 2.2 < (0.82 - v):
                c = 'O'
            setp(i, y, c)
        # dorsal fin, far back above the anal fin
        if 0.68 <= u <= 0.82:
            f = (u - 0.68) / 0.14
            fh = Hd * 0.42 * math.sin(math.pi * min(1, f * 1.15)) + 0.5
            for k in range(1, int(round(fh)) + 1):
                c = 'G1' if k < fh - 1 else 'O'
                if big and (i + k) % 3 == 0:
                    c = 'G2'
                setp(i, t - k + 0.5, c)
        # anal fin
        if 0.7 <= u <= 0.82:
            fh = Hd * 0.38 * math.sin(math.pi * (u - 0.7) / 0.12) + 0.5
            for k in range(1, int(round(fh)) + 1):
                c = 'O' if k < fh - 1 else 'R'
                if big and (i + k) % 3 == 0:
                    c = 'M'
                setp(i, b + k - 0.5, c)
        # pelvic fin mid-body
        if 0.48 <= u <= 0.56:
            fh = Hd * 0.34 * (1 - (u - 0.48) / 0.08) + 0.6
            for k in range(1, int(round(fh)) + 1):
                setp(i, b + k - 0.5, 'O' if k < fh - 0.5 else 'R')
    # tail: broad, shallow fork, orange-red with dark speckles
    cy = my + (_top(0.87, Hd) + _bot(0.87, Hd)) / 2
    for i in range(int(L * 0.86), int(L * 1.04) + 1):
        u = i / L
        s = min(1, max(0, (u - 0.86) / 0.18))
        e = Hd * (0.2 + 0.36 * s)
        notch = Hd * 0.32 * max(0, (s - 0.55) / 0.45)
        for yy in range(int(-e), int(e) + 1):
            if abs(yy) < notch:
                continue
            c = 'O' if abs(yy) < e - 1 else 'R'
            if s < 0.35:
                c = 'G2' if abs(yy) >= e - 1 else 'G1'
            if (i * 3 + yy * 5) % 7 == 0 and s > 0.3:
                c = 'M'
            setp(i, cy + yy, c)
    # eye: high on the head, gold iris
    ex, ey = 0.14 * L, my - Hd * 0.2
    setp(ex, ey, 'K')
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        setp(ex + dx, ey + dy, 'Y')
    if big:
        setp(ex + 1, ey + 1, 'K')
        setp(ex - 1, ey - 1, 'W')
    keys = set(px)
    for (x, y) in list(keys):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = (x + dx, y + dy)
            if q not in keys:
                cv.put(q[0], q[1], 'Q3')
    for (x, y), c in px.items():
        cv.put(x, y, DIM.get(c, c) if dim else c)
