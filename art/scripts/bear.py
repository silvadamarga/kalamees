#!/usr/bin/env python3
"""The cave bear, a boss (Silver, Dec 18: "a real boss that looks like a bear, not a sheep; it runs
in bounds, hind paws then front paws").

Drawn from a small rig instead of ellipses: a torso traced through key points (low rump, the big
shoulder hump of a brown bear, a thick neck), a heavy head with a dished face, short round ears
and a long muzzle, and four thick legs posed by their paws (two-bone IK; plantigrade hind feet,
long front claws). Everything is drawn 4x and brought down by majority, then shaded (frosted
hump, dark belly and far legs), given shaggy tufts and outlined.

Frames (cell 96 x 72, anchor (48, 71) = bottom middle, faces right):
  bear_walk.png  6  slow lumbering walk (lateral sequence, head swinging low)
  bear_run.png   6  the bound/rotary gallop: hinds land, push, stretched in the air, fronts
                    land, gather, gathered in the air
  bear_stand.png 2  breathing, head low
  bear_swipe.png 3  rears up on its hind legs roaring, paws high; swipes down; drops back
  bear_dead.png  1  on its side
Run: python3 art/scripts/bear.py   (writes art/png/bear_*.png, preview /tmp/bear_preview.png)
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
PAL = {'K': '0b1020', 'D': '2e1c14', 'M': '4a2f22', 'P': '7a4a2a', 'U': 'a8683a', 'T': 'c79a62',
       'W': 'f4f8fd', 'S': 'c3d4ea', 'R': 'd9573a', 'Y': 'f2c46a', 'O': 'eba06a'}
W, H, S = 96, 72, 4          # cell, supersampling
GY = 70                      # the bottom row a paw stands on
YO = GY - 62                 # the four-legged key points were laid out for GY 62
# labels drawn into the 4x canvas
BG, FAR, BODY, HEAD, NEAR, MUZ, EAR = range(7)
EYES = []                    # (column, row) of the eye per frame, in drawing order, for game.c


def rot(p, c, a):
    s, co = math.sin(a), math.cos(a)
    x, y = p[0] - c[0], p[1] - c[1]
    return (c[0] + x * co - y * s, c[1] + x * s + y * co)


def spline(pts, n=6, closed=True):
    """Catmull-Rom through pts."""
    out = []
    m = len(pts)
    rng = range(m) if closed else range(m - 1)
    for i in rng:
        p0, p1, p2, p3 = pts[(i - 1) % m], pts[i], pts[(i + 1) % m], pts[(i + 2) % m]
        if not closed:
            p0 = pts[max(i - 1, 0)]; p3 = pts[min(i + 2, m - 1)]
        for k in range(n):
            t = k / n
            t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * ((2 * p1[j]) + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t3) for j in (0, 1)))
    if not closed:
        out.append(pts[-1])
    return out


def ik(a, p, l1, l2, bend):
    """Middle joint of a two-bone limb from a to p; bend +1/-1 picks the side."""
    dx, dy = p[0] - a[0], p[1] - a[1]
    d = max(1e-3, min(l1 + l2 - 0.01, math.hypot(dx, dy)))
    ca = (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)
    ang = math.atan2(dy, dx) + bend * math.acos(max(-1, min(1, ca)))
    return (a[0] + l1 * math.cos(ang), a[1] + l1 * math.sin(ang))


class Canvas:
    def __init__(self):
        self.im = Image.new('L', (W * S, H * S), BG)
        self.d = ImageDraw.Draw(self.im)

    def poly(self, pts, lab):
        self.d.polygon([(x * S, y * S) for x, y in pts], fill=lab)

    def ell(self, c, rx, ry, lab):
        self.d.ellipse([(c[0] - rx) * S, (c[1] - ry) * S, (c[0] + rx) * S, (c[1] + ry) * S], fill=lab)

    def limb(self, pts, widths, lab):
        """A thick tapered limb through pts with a width at each point."""
        for (a, b), (wa, wb) in zip(zip(pts, pts[1:]), zip(widths, widths[1:])):
            ang = math.atan2(b[1] - a[1], b[0] - a[0]) + math.pi / 2
            ox, oy = math.cos(ang), math.sin(ang)
            self.poly([(a[0] + ox * wa / 2, a[1] + oy * wa / 2), (b[0] + ox * wb / 2, b[1] + oy * wb / 2),
                       (b[0] - ox * wb / 2, b[1] - oy * wb / 2), (a[0] - ox * wa / 2, a[1] - oy * wa / 2)], lab)
        for p, w in zip(pts, widths):
            self.ell(p, w / 2, w / 2, lab)

    def down(self):
        a = np.array(self.im).reshape(H, S, W, S).transpose(0, 2, 1, 3).reshape(H, W, S * S)
        out = np.zeros((H, W), np.uint8)
        for y in range(H):
            for x in range(W):
                v = a[y, x]
                fg = v[v != BG]
                if len(fg) >= S * S // 2:
                    out[y, x] = np.bincount(fg).argmax()
        return out


def bear(pose, k=0, n=1):
    """pose: walk/run/stand/rear/swipe/drop/dead, frame k of n."""
    c = Canvas()
    t = k / n
    # ---- the body's pose -----------------------------------------------------------------
    bx, by = 0.0, 0.0            # whole body offset
    spine = 0.0                  # + stretches the hips back, - gathers them in
    arch = 0.0                   # + arches the back up
    head_dy, head_rot, jaw = 0.0, 0.0, 0.0
    rear = 0.0                   # angle the front end rises about the hips (radians)
    paws = {}                    # leg -> (x, y) of the paw, before the body offset for planted ones
    FR, FL, HR, HL = 'FR', 'FL', 'HR', 'HL'   # R = near (right side shows), L = far
    rest = {FR: 64, FL: 60, HR: 33, HL: 29}
    if pose == 'walk':
        by = 0.6 * math.sin(4 * math.pi * t)
        head_dy = 1.5 + 1.2 * math.sin(2 * math.pi * t)       # head swings low
        for leg, off in ((HL, 0.0), (FL, 0.25), (HR, 0.5), (FR, 0.75)):
            u = (t + off) % 1.0
            if u < 0.62:                                      # stance: paw slides back
                px = rest[leg] + 7 - 14 * (u / 0.62); py = GY
            else:                                             # swing: lifted, forward
                v = (u - 0.62) / 0.38
                px = rest[leg] - 7 + 14 * v; py = GY - 5 * math.sin(math.pi * v)
            paws[leg] = (px, py)
    elif pose == 'stand':
        by = 0.5 * k; head_dy = 2 + 0.5 * k
        paws = {FR: (65, GY), FL: (60, GY), HR: (34, GY), HL: (29, GY)}
    elif pose == 'run':
        # rotary gallop (vanat.ahc.umn.edu): hind, hind, stretched in the air, front, front, gathered in the air
        K = [  # bx,  by, spine, arch, head_dy, FR,         FL,         HR,         HL
            (0, -1, -6, 3, 3, (60, 52), (56, 50), (44, GY), (41, GY)),        # hinds land under the belly
            (2, -2, -1, 1, 2, (72, 50), (68, 52), (30, GY), (35, GY)),        # hinds push, fronts reach
            (3, -5, 6, -2, 0, (84, 53), (80, 55), (14, 56), (18, 54)),        # stretched out in the air
            (2, -2, 4, -1, 3, (74, GY), (80, 58), (22, 52), (26, 50)),        # front paw lands
            (0, 0, -2, 2, 5, (62, GY), (66, GY), (36, 52), (32, 54)),         # the other front, hinds swing in
            (-1, -4, -5, 4, 3, (63, 56), (59, 55), (41, 57), (37, 56)),       # gathered in the air
        ]
        bx, by, spine, arch, head_dy, a, b, cc, d = K[k]
        sh = lambda p: (p[0], p[1] if p[1] == GY else p[1] + YO)
        paws = {FR: sh(a), FL: sh(b), HR: sh(cc), HL: sh(d)}
        jaw = 1.0
    elif pose in ('rear', 'swipe', 'drop'):
        rear = {'rear': 1.15, 'swipe': 0.85, 'drop': 0.45}[pose]
        head_rot = {'rear': -0.45, 'swipe': -0.2, 'drop': 0.1}[pose]
        jaw = {'rear': 3.5, 'swipe': 3.0, 'drop': 1.5}[pose]
        paws = {HR: (40, GY), HL: (35, GY)}
        bx = -6
    elif pose == 'dead':
        pass
    if pose == 'dead':
        return dead_bear()
    # ---- key points of a bear standing, facing right ------------------------------------------
    if rear:                            # up on the hind legs: its own key points (Silver: a real boss)
        lean = {'rear': 0.0, 'swipe': 7.0, 'drop': 12.0}[pose]
        dn = {'rear': 0.0, 'swipe': 3.0, 'drop': 9.0}[pose]
        hip = (36, GY - 14)
        sho = (50 + lean, GY - 46 + dn)
        back = [(25, GY - 5), (21, GY - 17), (24, GY - 30), (29 + lean * 0.4, GY - 42 + dn * 0.4), (36 + lean * 0.8, GY - 51 + dn * 0.8),
                (45 + lean, GY - 56 + dn)]
        belly = [(59 + lean, GY - 48 + dn), (61 + lean * 0.7, GY - 36 + dn * 0.6), (59 + lean * 0.3, GY - 23), (53, GY - 11), (44, GY - 4)]
        head_c = (54 + lean, GY - 57 + dn)
        rear = 0.0                      # no rotation: the points are already up
        upright = True
    else:
        upright = False
        hip = (30 - spine, 34 + YO)
        sho = (60, 31 + YO)
        back = [(14 - spine, 33), (17 - spine, 25 - arch * 0.3), (27 - spine, 20 - arch * 0.6), (42, 21 - arch),
                (52, 16 - arch * 0.6), (60, 13), (68, 17), (74, 22)]
        belly = [(76, 33), (71, 41), (63, 45), (50, 45), (38, 44 + arch * 0.3), (28 - spine, 43), (18 - spine, 40)]
        back = [(x, y + YO) for x, y in back]
        belly = [(x, y + YO) for x, y in belly]
        head_c = (81, 28 + YO + head_dy)

    def lift(p):                        # rear up: the front end turns about the hips
        if not rear:
            return p
        return rot(p, hip, -rear * max(0.0, min(1.0, (p[0] - hip[0] + 6) / 20)))

    back = [lift(p) for p in back]
    belly = [lift(p) for p in belly]
    sho = lift(sho)
    hc = lift(head_c)
    hip_l = hip

    def off(p):
        return (p[0] + bx, p[1] + by)

    torso = [off(p) for p in spline(back + belly, 5)]
    rear = 1.0 if upright else rear

    # ---- legs -------------------------------------------------------------------------------
    def front_leg(base, paw, lab, wide):
        if rear:                                   # paws raised to strike
            el = ik(base, paw, 11, 11, 1)
            c.limb([base, el, paw], [wide + 3, wide + 1, wide], lab)
            c.ell(paw, 4, 3.5, lab)
            return paw
        wrist = (paw[0] - 1.5, paw[1] - 3)
        el = ik(base, wrist, 13, 13, 1)           # the elbow points back
        c.limb([base, el, wrist], [wide + 3, wide, wide - 1], lab)
        c.poly([(wrist[0] - 3, wrist[1] - 1), (wrist[0] + 3, wrist[1] - 1), (paw[0] + 4.5, paw[1]), (paw[0] - 3.5, paw[1])], lab)
        c.ell((paw[0] + 0.5, paw[1] - 1.5), 4, 2, lab)
        return paw

    def hind_leg(base, paw, lab, wide):
        if upright:                                # sitting back on big haunches, the foot flat in front
            c.ell(base, wide * 0.9 + 1, wide * 0.8 + 1, lab)
            c.poly([(base[0] - 4, base[1] + 4), (base[0] + 5, base[1] + 3), (paw[0] + 9, GY - 2), (paw[0] + 9, GY), (base[0] - 5, GY)], lab)
            return paw
        hock = (paw[0] - 4, paw[1] - 6)
        knee = ik(base, hock, 12, 11, -1)         # the knee forward, the hock back
        c.limb([base, knee, hock], [wide + 5, wide + 1, wide - 1], lab)
        c.poly([(hock[0] - 3, hock[1] - 1), (hock[0] + 2, hock[1] - 2), (paw[0] + 4, paw[1] - 1), (paw[0] + 4, paw[1]),
                (hock[0] - 2.5, paw[1])], lab)
        return paw

    sho_far = off((sho[0] - 3, sho[1] + 1)); sho_near = off(sho)
    hip_far = off((hip_l[0] - 3, hip_l[1] + 1)); hip_near = off(hip_l)
    pw = {}
    for leg, p in paws.items():
        pw[leg] = (p[0] + bx, p[1]) if p[1] >= GY - 0.01 else (p[0] + bx, p[1] + by)
    raised = None
    if rear:
        hx, hy = hc[0] + bx, hc[1] + by
        if pose == 'rear':                         # paws up and out, claws spread
            raised = {'FR': (hx + 19, hy + 3), 'FL': (hx + 3, hy - 10)}
        elif pose == 'swipe':                      # the near paw rakes down and forward
            raised = {'FR': (hx + 21, hy + 24), 'FL': (hx + 11, hy - 5)}
        else:                                      # coming back down on all fours
            raised = {'FR': (hx + 17, hy + 34), 'FL': (hx + 13, hy + 30)}
        pw.update(raised)
    hind_leg(hip_far, pw[HL], FAR, 8)
    front_leg(sho_far, pw[FL], FAR, 8)
    c.poly(torso, BODY)
    # head: skull, dished face, muzzle, round ears
    hx, hy = hc[0] + bx, hc[1] + by

    def hp(x, y):                  # head-space point (head centre 0,0, facing right) -> canvas
        return rot((hx + x, hy + y), (hx, hy), head_rot)

    neck = off((sho[0] + 2, sho[1] - 6)) if upright else off(lift((68, 22 + YO)))
    c.limb([neck, (hx - 3, hy + 1)], [16, 13], BODY)     # thick neck
    c.ell((hx, hy), 10, 8.5, HEAD)
    muz = [hp(5, -5.5), hp(9, -4.0), hp(17.5, -2.4), hp(18.5, 0.6), hp(17, 2.8 + jaw * 0.3), hp(7, 5.5)]   # the dish: brow, dip, long muzzle
    c.poly(muz, MUZ)
    if jaw:
        c.poly([hp(6, 3), hp(16, 3 + jaw), hp(15, 5.5 + jaw), hp(5, 6.5)], MUZ)
    for ex in (-6.5, -1):
        c.ell(hp(ex, -8.5), 3.1, 2.9, EAR)
    hind_leg(hip_near, pw[HR], NEAR, 9)
    front_leg(sho_near, pw[FR], NEAR, 9)
    lab = c.down()
    return finish(lab, pose, hp, jaw, pw, rear)


def finish(lab, pose, hp, jaw, pw, rear):
    upright_lab = pose in ('rear', 'swipe', 'drop')
    out = np.full((H, W), '', object)
    m = lab != BG
    # top edge distance per column (for the frosted hump) and bottom edge (dark belly)
    for y in range(H):
        for x in range(W):
            L = lab[y, x]
            if not L:
                continue
            above = y - 1 >= 0 and lab[y - 1, x] == BG
            two = y - 2 >= 0 and lab[y - 2, x] == BG
            below = y + 1 < H and lab[y + 1, x] == BG
            if L == FAR:
                col = 'D'
            elif L in (BODY, HEAD, EAR):
                col = 'P'
                if above or two:
                    col = 'T' if (above and (x + y) % 3 == 0) else 'U'
                elif below or (y + 2 < H and lab[y + 2, x] == BG):
                    col = 'M'
                elif L == HEAD and any(0 <= x + dx < W and 0 <= y + dy < H and lab[y + dy, x + dx] == BODY for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (2, 0), (-2, 0))):
                    col = 'M'                                  # where the head meets the neck
                elif (y + (x // 6) % 3) % 7 == 0 and (x + y // 3) % 4 < 2:
                    col = 'M'                                  # fur texture: short strokes (cheap to store)
                if L == EAR:
                    col = 'M'
            elif L == MUZ:
                col = 'U' if not below else 'P'
            else:                                              # near legs: a dark line where they cross the body
                if any(0 <= x + dx < W and lab[y, x + dx] in (BODY, HEAD, FAR) for dx in (1, -1)) and (y > GY - 30 or upright_lab):
                    out[y, x] = 'D'
                    continue
                left = x - 1 >= 0 and lab[y, x - 1] == BG
                col = 'M' if left else ('U' if (x + 1 < W and lab[y, x + 1] == BG and y < 50) else 'P')
            out[y, x] = col
    # shaggy tufts along the back and under the belly
    for y in range(1, H - 1):
        for x in range(1, W - 1):
            if lab[y, x] == BODY and lab[y - 1, x] == BG and (x * 3) % 4 == 0:
                out[y - 1, x] = 'U'
            if lab[y, x] == BODY and lab[y + 1, x] == BG and y < GY - 6 and x % 3 == 0:
                out[y + 1, x] = 'M'
    # outline
    m2 = out != ''
    o = out.copy()
    for y in range(H):
        for x in range(W):
            if m2[y, x]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if 0 <= x + dx < W and 0 <= y + dy < H and m2[y + dy, x + dx]:
                    o[y, x] = 'K'
                    break
    out = o

    def put(p, col):
        x, y = int(round(p[0])), int(round(p[1]))
        if 0 <= x < W and 0 <= y < H:
            out[y, x] = col

    # face: ember eye under a heavy brow, black nose, mouth, fangs
    ex, ey = hp(5, -2.8)
    if pose != 'dead':
        EYES.append((int(round(ex)), int(round(ey))))
    put((ex - 1, ey - 1), 'K'); put((ex, ey - 1.2), 'K'); put((ex + 1, ey - 1.4), 'K'); put((ex + 2, ey - 1.4), 'K')
    put((ex, ey), 'Y'); put((ex + 1, ey), 'Y'); put((ex, ey + 1), 'R')
    put(hp(18, -1.5), 'K'); put(hp(18.5, -0.5), 'K'); put(hp(17.5, -0.5), 'K'); put(hp(17.5, -1.5), 'K')
    for x in range(8, 17):
        put(hp(x, 2.6 + (jaw * 0.6 if x > 9 else 0)), 'K' if not jaw else 'R')
    if jaw:
        for x in range(9, 16):
            put(hp(x, 3.4 + jaw * 0.6), 'R')
        put(hp(15, 2.0), 'W'); put(hp(11, 2.2), 'W'); put(hp(14, 4 + jaw), 'W'); put(hp(10, 4 + jaw * 0.8), 'W')
    else:
        put(hp(15, 3.4), 'W'); put(hp(11, 3.4), 'W')
    for ear in (-6.5, -1):
        put(hp(ear + 0.5, -8.5), 'D')
    # claws: near front paw (and raised paws)
    if 'FR' in pw:
        px_, py_ = pw['FR']
        if rear:
            for i in range(3):
                put((px_ + 2 + i * 0.5, py_ - 3 + i * 2), 'W'); put((px_ + 3 + i * 0.5, py_ - 2 + i * 2), 'S')
        else:
            for i in range(3):
                put((px_ + 4 + (i % 2), py_ - 1 - i * 0.6), 'W')
    if rear and 'FL' in pw:
        px_, py_ = pw['FL']
        for i in range(3):
            put((px_ + 2 + i * 0.5, py_ - 3 + i * 2), 'S')
    return out


def dead_bear():
    c = Canvas()
    torso = spline([(14, 54 + YO), (22, 47 + YO), (40, 45 + YO), (58, 46 + YO), (70, 50 + YO), (74, 56 + YO), (62, 61 + YO), (40, 62 + YO), (20, 61 + YO)], 5)
    c.poly(torso, BODY)
    c.ell((78, 55 + YO), 9, 7, HEAD)
    c.poly([(82, 52 + YO), (94, 56 + YO), (93, 61 + YO), (80, 61 + YO)], MUZ)
    c.ell((73, 48 + YO), 3, 3, EAR)
    for x0 in (24, 36, 52, 62):
        c.limb([(x0, 58 + YO), (x0 + 10, 60 + YO)], [7, 5], NEAR)
    lab = c.down()
    hp = lambda x, y: (78 + x, 55 + YO + y)
    out = finish(lab, 'dead', hp, 0, {}, 0)
    # shut eye instead of the ember one
    for (x, y) in ((82, 52 + YO), (83, 52 + YO), (82, 53 + YO)):
        out[y, x] = 'K' if (x, y) != (82, 53 + YO) else 'M'
    return out


def rgba(g):
    a = np.zeros((H, W, 4), np.uint8)
    for y in range(H):
        for x in range(W):
            if g[y, x]:
                h = PAL[g[y, x]]
                a[y, x] = [int(h[i:i + 2], 16) for i in (0, 2, 4)] + [255]
    return a


def strip(frames, name):
    a = np.concatenate([rgba(f) for f in frames], axis=1)
    Image.fromarray(a).save(os.path.join(PNG, name))
    return a


if __name__ == '__main__':
    rows = [strip([bear('walk', k, 6) for k in range(6)], 'bear_walk.png'),
            strip([bear('run', k, 6) for k in range(6)], 'bear_run.png'),
            strip([bear('stand', k, 2) for k in range(2)], 'bear_stand.png'),
            strip([bear('rear'), bear('swipe'), bear('drop')], 'bear_swipe.png'),
            strip([dead_bear()], 'bear_dead.png')]
    Wd = max(r.shape[1] for r in rows)
    bg = np.zeros((sum(r.shape[0] + 4 for r in rows), Wd, 4), np.uint8); bg[..., :3] = (45, 46, 66); bg[..., 3] = 255
    y = 0
    pv = Image.fromarray(bg)
    for r in rows:
        im = Image.fromarray(r)
        pv.paste(im, (0, y), im)
        y += r.shape[0] + 4
    pv.resize((pv.width * 3, pv.height * 3), Image.NEAREST).save('/tmp/bear_preview.png')
    print('bear frames written (96x72 cells, anchor 48,71)')
    print('eyes walk, run, stand, swipe:', ', '.join('{%d, %d}' % e for e in EYES))
