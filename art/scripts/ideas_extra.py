"""Graphics ideas drawn by hand (called by art/ideas.py): idle pose, fire, smoke, bait, NPCs, new fish.

ideas(A) gets the namespace of art/scripts/anim.py (default look) and returns idea dicts:
{id, slot, title, note, bg, anims: {name: {cells, ms, loop, anchor}}}. Ideas meant for the game use the
game's animation name and cell size (idle 48x48, fire 20x12, smoke 20x34, bait 6x6); NPCs and new
fish have names of their own and are preview only.
"""
import math


def ideas(A):
    Cell, BAYER = A['Cell'], A['BAYER']
    out = []

    def anim(cells, ms, anchor, loop=True):
        return dict(cells=cells, ms=ms, loop=loop, anchor=list(anchor))

    # ------------------------------------------------------------ idle: warming up
    angler, CX, FY = A['angler'], A['CX'], A['FY']

    def snow(pts):
        return lambda c: [c.put(x, y, col) for x, y, col in pts]

    apart = dict(hand_b=(CX - 1, FY - 12), hand_f=(CX + 10, FY - 14))
    clap = dict(hand_b=(CX + 6, FY - 15), hand_f=(CX + 7, FY - 15))
    rub = dict(hand_b=(CX + 3, FY - 11), hand_f=(CX + 5, FY - 11))
    clap_snow = [(CX + 6, FY - 19, 'W'), (CX + 9, FY - 19, 'S'), (CX + 11, FY - 16, 'W'), (CX + 10, FY - 12, 'S')]
    breath = [(CX + 9, FY - 22, 'S'), (CX + 10, FY - 23, 'S'), (CX + 11, FY - 23, 'I')]
    poses = [
        dict(apart),
        dict(clap, bob=1, post=snow(clap_snow)),
        dict(apart, tail=1),
        dict(clap, bob=1, post=snow(clap_snow + breath)),
        dict(rub, foot_f=(CX + 4, FY - 4), tail=1),
        dict(rub, bob=1, foot_f=(CX + 3, FY - 1), post=snow([(CX + 7, FY - 1, 'W'), (CX + 8, FY - 2, 'S'), (CX + 6, FY - 3, 'S')])),
        dict(rub, foot_b=(CX - 3, FY - 4), blink=True),
        dict(rub, bob=1, foot_b=(CX - 3, FY - 1), post=snow([(CX - 7, FY - 1, 'W'), (CX - 8, FY - 2, 'S'), (CX - 6, FY - 3, 'S')])),
    ]
    out.append(dict(id='idle_warmup', slot='idle', title='Warming up',
                    note='Claps the mitts twice and stamps both feet; snow flies off.',
                    anims={'idle': anim([angler(p) for p in poses], 220, [20, 40])}))

    # ------------------------------------------------------------ fire
    FW, FH = 20, 12

    def firebox(c, glow):
        c.rect(0, 0, FW - 1, FH - 1, 'K')
        for y in range(FH):
            for x in range(FW):
                if glow * (FH - y) / FH > BAYER[y % 4, x % 4]:
                    c.put(x, y, 'M')

    def tongue(c, fx, h, sway, width=2.6):
        for y in range(FH - 1, -1, -1):
            u = (FH - 1 - y) / h
            if u > 1:
                break
            half = width * (1 - u) ** 0.8 + 0.3
            cx = fx + sway * u * u
            for x in range(int(cx - half - 1), int(cx + half + 2)):
                d = abs(x - cx) / half
                if d <= 1:
                    c.put(x, y, 'Y' if d < 0.45 and u < 0.7 else 'O' if d < 0.8 and u < 0.88 else 'R')

    tall = []
    for k in range(8):
        c = Cell(FW, FH)
        firebox(c, 0.3)
        ph = k * 2 * math.pi / 8
        for i, fx in enumerate((2.5, 6, 10, 14, 17.5)):
            h = 9.5 + 2.5 * math.sin(ph + i * 2.1) + 1.0 * math.sin(2 * ph + i * 1.3)
            tongue(c, fx, h, 2.0 * math.sin(ph + i * 1.7), 2.2)
        for x in range(FW):
            c.put(x, FH - 1, 'Y' if (x + k) % 2 else 'O')
        for sx, sy in ((4 + k % 5, 1 + k % 2), (15 - k % 4, (k * 3) % 4), (9 + (k * 2) % 3, 0)):
            c.put(sx, sy, 'Y')
        tall.append(c)
    out.append(dict(id='fire_tall', slot='fire', title='Tall flames', bg='bunker',
                    note='Five tongues that fill the firebox, white-hot at the root, more sparks.',
                    anims={'fire': anim(tall, 110, [0, 0])}))

    embers = []
    for k in range(6):
        c = Cell(FW, FH)
        firebox(c, 0.12)
        ph = k * 2 * math.pi / 6
        for i, fx in enumerate((4, 10, 16)):                 # small licking flames
            h = 3.2 + 1.6 * math.sin(ph + i * 2.4)
            tongue(c, fx, h, 0.8 * math.sin(ph + i), 1.6)
        for x in range(FW):                                   # heap of logs/coals, pulsing
            top = FH - 3 + (1 if x in (0, 1, FW - 2, FW - 1) else 0)
            for y in range(top, FH):
                v = (x * 5 + y * 3 + k * 7) % 11
                glow = 0.5 + 0.5 * math.sin(ph + x * 0.9 + y)
                c.put(x, y, 'Y' if v == 0 and glow > 0.5 else 'O' if glow > 0.55 else 'R' if v % 3 else 'M')
        c.put(5 + k % 3, 4 - k % 2, 'O')
        embers.append(c)
    out.append(dict(id='fire_embers', slot='fire', title='Low embers', bg='bunker',
                    note='A bed of pulsing coals with small flames: a quieter, cosier stove.',
                    anims={'fire': anim(embers, 160, [0, 0])}))

    # ------------------------------------------------------------ smoke: thin wisps
    SW, SH = 20, 34
    wisps = []
    for k in range(16):
        c = Cell(SW, SH)
        for h in range(0, 33):
            if (h - k * 2) % 12 in (9, 10, 11) and h > 3:     # gaps travel up: the wisp breaks into puffs
                continue
            x = 8 + 2.6 * math.sin(h / 4.2 - k * 2 * math.pi / 16) * min(1, h / 8) + h * 0.15
            col = 'S' if h < 6 else 'L' if h < 15 else 'B1' if h < 25 else 'B2'
            y = SH - 2 - h
            c.put(x, y, col)
            if h < 12:
                c.put(x + 1, y, col)
        wisps.append(c)
    out.append(dict(id='smoke_wisps', slot='smoke', title='Thin wisps',
                    note='One thin curling thread of smoke that breaks up as it rises.',
                    anims={'smoke': anim(wisps, 110, [8, 32])}))

    # ------------------------------------------------------------ bait
    spoon = []
    for k in range(4):
        c = Cell(6, 6)
        c.put(2, 0, 'L')
        if k in (1, 3):                                      # edge on
            c.rect(2, 1, 2, 5, 'I')
            c.put(2, 2 if k == 1 else 4, 'W')
        else:
            c.rect(1, 2, 3, 4, 'S' if k == 0 else 'W')
            c.put(2, 1, 'I'); c.put(2, 5, 'I')
            c.put(1, 2, 'W' if k == 0 else 'Y')
            c.put(3, 4, 'I')
        spoon.append(c)
    out.append(dict(id='bait_spoon', slot='bait', title='Spoon lure', bg='water',
                    note='A small silver spoon that turns and flashes.',
                    anims={'bait': anim(spoon, 160, [2, 0])}))

    jig = []
    for k in range(4):
        c = Cell(6, 6)
        d = [0, 1, 1, 0][k]
        c.rect(2, 0, 2, d, 'I')
        c.put(2, 1 + d, 'R')                                 # bead
        c.rect(1, 2 + d, 3, 3 + d, 'L')                      # lead head
        c.put(3, 2 + d, 'Y')                                 # eye
        c.put(1 + (k % 2), 4 + d if d == 0 else 5, 'G1')     # tail wiggles
        jig.append(c)
    out.append(dict(id='bait_jig', slot='bait', title='Jig with a red bead', bg='water',
                    note='Lead jig head with a red bead and a little green tail, bobbing.',
                    anims={'bait': anim(jig, 160, [2, 0])}))

    # ------------------------------------------------------------ NPC: neighbour on a bucket
    rgba = A['rows_to_rgba']
    NEIGH_HEAD = [
        "....KKKK....",
        "...KYYYYK...",
        "..KYYYYYYK..",
        "..KrrrrrrK..",
        "..KMooooooK.",
        "..KMoooKooK.",
        "..KMooooooooK",
        "..KMMooooooK",
        "...KMMoooK..",
    ]
    HL = {'K': 'K', 'Y': 'Y', 'r': 'R', 'M': 'M', 'o': 'O'}
    neigh = []
    for k in range(8):
        c = Cell(48, 48)
        g = 40                                               # ground row
        lift = [0, 0, -3, -1, 0, 0, -2, 0][k]                # rod tip jigs
        # hole and bucket
        c.rect(36, g + 1, 44, g + 2, 'K'); c.rect(37, g + 1, 43, g + 1, 'Q2')
        c.rect(14, g - 9, 24, g, 'K')
        c.rect(15, g - 8, 23, g - 1, 'G1'); c.rect(15, g - 8, 16, g - 1, 'G2')
        c.rect(14, g - 10, 24, g - 9, 'K'); c.rect(15, g - 9, 23, g - 9, 'S')
        # legs: thigh forward, shin down; felt boots
        c.limb([(20, g - 12), (27, g - 12), (28, g - 2)], 3, 'B2')
        c.rect(26, g - 1, 31, g, 'K'); c.rect(27, g - 1, 30, g - 1, 'L')
        # coat (brown, fur collar)
        bob = 1 if k in (2, 3) else 0
        for y in range(g - 23 + bob, g - 9):
            for x in range(15, 26):
                c.put(x, y, 'K')
        for y in range(g - 22 + bob, g - 10):
            for x in range(16, 25):
                c.put(x, y, 'K' if x == 16 else 'O' if x in (23, 24) else 'M')   # shade, sheepskin front edge
        c.rect(16, g - 22 + bob, 24, g - 21 + bob, 'S')      # sheepskin collar
        # arm to the rod
        hand = (29, g - 15 + bob + (1 if lift < -1 else 0))
        c.limb([(22, g - 19 + bob), (25, g - 14 + bob), hand], 2, 'M')
        c.rect(hand[0] - 1, hand[1] - 1, hand[0] + 1, hand[1] + 1, 'K'); c.put(hand[0], hand[1], 'R')
        tip = (40, g - 17 + lift)
        c.thick([hand, tip], 1, 'M')
        c.line(tip[0], tip[1], 40, g + 1, 'S')
        c.paste(rgba(NEIGH_HEAD, HL), 15, g - 32 + bob)
        if k == 5:                                           # breath
            c.put(29, g - 27, 'S'); c.put(30, g - 28, 'S'); c.put(31, g - 28, 'I')
        neigh.append(c)
    out.append(dict(id='npc_neighbour', slot='neighbour', title='Neighbour on a bucket', bg='snow',
                    note='Another ice fisher sits on an upturned bucket and jigs a short rod; mustard hat, sheepskin coat.',
                    anims={'neighbour_jig': anim(neigh, 180, [20, 40])}))

    # ------------------------------------------------------------ NPC: fox
    fox = []
    for k in range(6):
        c = Cell(40, 24)
        ph = 2 * math.pi * k / 6
        b = round(0.8 * math.sin(2 * ph))                    # body bob
        # legs (behind first), trot: diagonal pairs
        for i, (hx, side) in enumerate(((13, 0), (25, 1))):
            for j, dx in enumerate((-1, 1)):
                sw = 2.5 * math.sin(ph + math.pi * ((i + j) % 2))
                col = 'K' if j == 0 else 'M'
                c.thick([(hx + dx, 14 + b), (hx + dx + sw * 0.4, 18 + b), (hx + dx + sw, 21)], 1, col)
        # tail: bushy, curving up behind
        for t in range(12):
            u = t / 11
            x = 8 - 7 * u
            y = 11 + b - 4 * math.sin(u * 2.2) + 1.2 * math.sin(ph + u * 3)
            c.disc(x, y, 1.6 + 1.2 * math.sin(u * math.pi), 'W' if u > 0.8 else 'O')
        # body
        for x in range(8, 30):
            u = (x - 8) / 21
            hh = 3.2 + 0.6 * math.sin(u * math.pi)
            for y in range(int(-hh), int(hh) + 1):
                c.put(x, 11 + b + y, 'W' if y >= hh - 1.2 and 0.2 < u < 0.85 else 'R' if y < -hh + 1.2 else 'O')
        # head, snout, ears
        c.disc(31, 8 + b, 3.2, 'O')
        for i in range(5):
            c.put(34 + i, 9 + b, 'O'); c.put(34 + i, 10 + b, 'W' if i < 4 else 'O')
            if i < 3:
                c.put(34 + i, 8 + b, 'O')
        for ex in (29, 32):
            c.put(ex, 4 + b, 'O'); c.put(ex, 3 + b, 'K'); c.put(ex + 1, 4 + b, 'K')
        c.outline('K')
        c.put(39, 9 + b, 'K')                                # nose
        c.put(33, 7 + b, 'K')                                # eye
        fox.append(c)
    out.append(dict(id='npc_fox', slot='fox', title='Fox', bg='snow',
                    note='A red fox trots along the shore, bushy white-tipped tail.',
                    anims={'fox_trot': anim(fox, 100, [20, 22])}))

    # ------------------------------------------------------------ NPC: raven
    raven = []
    # frames: crouch, hop up, hop up high, land, peck down, peck up
    poses = [(0, 1, 0), (-3, 0, 0), (-4, 0, 0), (0, 1, 0), (0, 0, 1), (0, 0, 0)]
    for k, (hop, squat, peck) in enumerate(poses):
        c = Cell(24, 20)
        g = 18
        by = g - 6 + hop + squat
        # tail wedge
        for i in range(5):
            c.put(4 + i, by - 1 + i // 2, 'B2'); c.put(4 + i, by + i // 2, 'K')
        # body
        for x in range(7, 17):
            u = (x - 7) / 9
            hh = 2.6 * math.sin(math.pi * (0.15 + 0.75 * u)) + 0.6
            for y in range(int(-hh), int(hh) + 1):
                c.put(x, by + y, 'B2' if y < 0 and (x + y) % 3 == 0 else 'K')
        c.thick([(8, by - 2), (14, by - 2)], 1, 'B1')        # wing sheen
        # head and beak
        hx, hy = (18, by + 2) if peck else (17, by - 3)
        c.disc(hx, hy, 2.2, 'K')
        bx = hx + 3
        if peck:
            c.put(bx, hy + 1, 'K'); c.put(bx + 1, hy + 2, 'B1'); c.put(bx, hy + 2, 'K')
        else:
            c.put(bx, hy, 'K'); c.put(bx + 1, hy, 'B1'); c.put(bx, hy + 1, 'K')
        c.put(hx, hy - 1, 'L')                               # eye glint
        # legs
        if hop:
            c.put(11, by + 3, 'K'); c.put(12, by + 4, 'K'); c.put(13, by + 4, 'K')
        else:
            for lx in (11, 13):
                c.rect(lx, by + 3, lx, g - 1, 'K')
                c.put(lx + 1, g - 1, 'K')
        if peck:
            c.put(hx + 5, g - 1, 'W'); c.put(hx + 4, g - 2, 'S')
        if k == 3:
            c.put(6, g, 'S'); c.put(17, g, 'S')
        raven.append(c)
    out.append(dict(id='npc_raven', slot='raven', title='Raven', bg='snow',
                    note='A raven hops about and pecks at the snow near the holes.',
                    anims={'raven_hop': anim(raven, 150, [12, 18])}))

    # ------------------------------------------------------------ new fish
    def fish(w, h, L, prof, colour, fins, eye, ph, extra=None, amp=1.8):
        c = Cell(w, h)
        cy, x0 = h // 2, w - L - 2
        bend = lambda u: amp * (1 - u) ** 2 * math.sin(ph)
        for i in range(L):
            u = i / (L - 1)
            hh = prof(u)
            dy = round(bend(u))
            for y in range(math.floor(-hh), math.ceil(hh) + 1):
                if abs(y) > hh + 0.3:
                    continue
                c.put(x0 + i, cy + y + dy, colour(i, y, (y + hh) / (2 * hh), u))
        fins(c, x0, cy, bend)
        c.outline('K')
        eye(c, x0, cy, bend)
        if extra:
            extra(c, x0, cy, bend)
        return c

    def burbot_prof(u):                                      # thick flat head, long tapering body
        hh = 1.0 + 2.6 * min(1, u / 0.8) ** 0.9
        if u > 0.86:
            hh *= 0.55 + 0.45 * math.sqrt(max(0, 1 - ((u - 0.86) / 0.16) ** 2))
        return max(0.8, hh)

    def burbot_col(i, y, f, u):
        if f > 0.74:
            return 'Y' if u > 0.3 else 'O'                   # pale belly
        m = math.sin(i * 1.1 + y * 0.7) + math.sin(i * 0.55 - y * 1.3)
        return 'M' if m > 0.6 else 'G2' if m < -0.7 else 'G1'

    def burbot_fins(c, x0, cy, bend):
        for i in range(0, 28):                               # long second dorsal, short first, long anal fin
            u = i / 27
            dy = round(bend(u))
            hh = burbot_prof(u)
            if 0.06 < u < 0.5 or 0.56 < u < 0.64:
                c.put(x0 + i, cy - math.ceil(hh) - 1 + dy, 'G2')
            if 0.06 < u < 0.46:
                c.put(x0 + i, cy + math.ceil(hh) + 1 + dy, 'G2')
        for y in range(-2, 3):                               # rounded tail
            c.put(x0 - 1, cy + y + round(bend(0)), 'G2')
        for y in range(-1, 2):
            c.put(x0 - 2, cy + y + round(bend(0)), 'G2')

    def burbot_eye(c, x0, cy, bend):
        ex = x0 + 24
        c.put(ex, cy - 2, 'Y'); c.put(ex + 1, cy - 2, 'K')
        for x in range(x0 + 25, x0 + 28):                    # wide mouth
            c.put(x, cy, 'K')
        c.put(x0 + 25, cy + 3, 'Y'); c.put(x0 + 25, cy + 4, 'Y')   # chin barbel

    burbot = []
    for k in range(6):
        burbot.append(fish(34, 18, 28, burbot_prof, burbot_col, burbot_fins, burbot_eye, 2 * math.pi * k / 6, amp=1.4))
    out.append(dict(id='fish_burbot', slot='burbot', title='Burbot (luts)', bg='water',
                    note='Long mottled brown-olive night fish with a single chin barbel; bites in the dark hours.',
                    anims={'burbot_swim': anim(burbot, 130, [17, 9])}))

    def roach_prof(u):
        return max(0.8, 3.6 * math.sin(math.pi * (0.06 + 0.88 * u)) ** 0.7)

    def roach_col(i, y, f, u):
        return 'B1' if f < 0.3 else 'W' if f < 0.45 and i % 3 == 0 else 'S' if f < 0.8 else 'W'

    def roach_fins(c, x0, cy, bend):
        L = 15
        for i in range(5, 9):                                # dorsal
            u = i / (L - 1)
            c.put(x0 + i, cy - math.ceil(roach_prof(u)) - 1 + round(bend(u)), 'R')
        for i in (5, 9):                                     # belly fins
            u = i / (L - 1)
            c.put(x0 + i, cy + math.ceil(roach_prof(u)) + 1 + round(bend(u)), 'R')
        for t in range(4):                                   # forked tail
            for y in range(-1 - t, 2 + t):
                if t == 3 and abs(y) < 2:
                    continue
                c.put(x0 - 1 - t, cy + y + round(bend(0)), 'R')

    def roach_eye(c, x0, cy, bend):
        c.put(x0 + 12, cy - 1, 'R'); c.put(x0 + 13, cy - 1, 'K')

    roach = [fish(22, 16, 15, roach_prof, roach_col, roach_fins, roach_eye, 2 * math.pi * k / 6) for k in range(6)]
    out.append(dict(id='fish_roach', slot='roach', title='Roach (s\u00e4rg)', bg='water',
                    note='Small silver shoal fish with red fins and a red eye; easy bites, small food.',
                    anims={'roach_swim': anim(roach, 110, [11, 8])}))
    return out
