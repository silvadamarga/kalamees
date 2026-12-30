#!/usr/bin/env python3
"""Export Kalamees art to C (src/assets.c + src/assets.h).

Every image becomes 8-bit palette indices, run-length encoded row by row (see
rle_row) to keep flash use small. The palette is built from the art: indices 0-15 are
the original 16 colours (C_K, C_B2, ... in assets.h), and every other colour a picture
uses is added after them in the order the export meets it, up to 255 colours. Index 255
(GFX_KEY) is the transparent pixel in sprites. Both the browser build and the Game & Watch
build compile the same generated files.

Graphics ideas picked in the dev dashboard (art/ideas/chosen.json) replace atlas animations.
Inputs (art/png/): world_v7.png and room_*.png (art/bunker.py), people/sleep.png (art/sleep.py), anim_atlas.png + anim_atlas.json, the small
sprites/icons, starved.png, and ps2p.ttf (Press Start 2P, OFL) for the font.

Run: python3 art/export.py   (from the kalamees-src folder)
"""
import functools
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, 'png')
OUT = os.path.join(HERE, '..', 'src')

# The base palette (same order as anim.py's PAL): indices 0-15, named C_<name> in assets.h.
PAL_NAMES = ['K', 'B2', 'B1', 'L', 'I', 'S', 'W', 'O', 'Q3', 'Q2', 'Q1', 'G2', 'G1', 'M', 'R', 'Y']
PAL_HEX = ['#0b1020', '#1d2a4f', '#3b4f80', '#8a88b4', '#7d9ac4', '#c3d4ea', '#f4f8fd', '#eba06a',
           '#0a232e', '#174554', '#2b6e7e', '#2f421c', '#6f8a3a', '#4a2f22', '#d9573a', '#f2c46a']
PAL = [tuple(int(h[i:i + 2], 16) for i in (1, 3, 5)) for h in PAL_HEX]
# The interface: oiled wood, iron, bone-white letters and amber (src/ui.inc), U_<name> in the game.
UI = {'INK': 0x080606, 'BG': 0x1b1613, 'SLOT': 0x2c231c, 'SEL': 0x44301f, 'WOOD': 0x543c29, 'LIT': 0x856240, 'LOW': 0x322319, 'IRON': 0x767c86,
      'BONE': 0xece0c8, 'AMB': 0xf0b248, 'MUT': 0xa38c70, 'RED': 0xe2654a, 'GRN': 0x9eb45c, 'COLD': 0x96b2d6, 'PLATE': 0x464b54, 'CAP': 0x966224}
PAL += [(c >> 16, c >> 8 & 255, c & 255) for c in UI.values()]
LUT = {c: i for i, c in enumerate(PAL)}
# A colour nobody could tell from one the palette has becomes that one: CIE Lab, this far apart. Not the ones the game asks for (pal_find).
SAME = 1.5
ROUGH = {'i_%s.png' % n: 9 for n in ('meal', 'ore', 'bar', 'cord', 'fibre', 'arrow', 'tip', 'fat', 'iron', 'head', 'hammer')}      # small ones make do with what is near
KEY = 255          # transparent sprite pixel (GFX_KEY); never a colour
SHADE_LEVELS = 3   # gfx_light() steps each way
MAX_COLOURS = 255


@functools.lru_cache(None)
def lab(c):
    v = [x / 255 for x in c]
    v = [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in v]
    x, y, z = (sum(m * n for m, n in zip(row, v)) for row in ((0.4124 / 0.95047, 0.3576 / 0.95047, 0.1805 / 0.95047), (0.2126, 0.7152, 0.0722), (0.0193 / 1.08883, 0.1192 / 1.08883, 0.9505 / 1.08883)))
    x, y, z = (t ** (1 / 3) if t > 0.008856 else 7.787 * t + 16 / 116 for t in (x, y, z))
    return 116 * y - 16, 500 * (x - y), 200 * (y - z)


def lab_far(a, b):
    return sum((p - q) ** 2 for p, q in zip(lab(a), lab(b))) ** 0.5


def cidx(c, where=''):
    """Palette index of RGB colour c; a new colour is added to the palette."""
    i = LUT.get(c)
    if i is None and c not in ASKED:
        near = min(range(len(PAL)), key=lambda k: lab_far(c, PAL[k]))
        if lab_far(c, PAL[near]) <= ROUGH.get(os.path.basename(where), SAME):
            return near
    if i is None:
        if len(PAL) >= MAX_COLOURS:
            sys.exit('%s: colour %s does not fit, the palette is full (%d colours)' % (where, c, MAX_COLOURS))
        i = LUT[c] = len(PAL)
        PAL.append(c)
    return i

# Arrow glyphs (7 px wide like the font's letters, bottom row empty): ↑ ↓ ← →
ARROWS = {
    '\u2191': ['...#...', '..###..', '.#####.', '#######', '..###..', '..###..', '..###..', ''],
    '\u2193': ['..###..', '..###..', '..###..', '#######', '.#####.', '..###..', '...#...', ''],
    '\u2190': ['...#...', '..##...', '.######', '#######', '.######', '..##...', '...#...', ''],
    '\u2192': ['...#...', '...##..', '######.', '#######', '######.', '...##..', '...#...', ''],
}

# Small sprites: (C name, file)
SPRITES = [
    ('tree_spruce', 'tree_spruce.png'), ('tree_birch', 'tree_birch.png'), ('tree_pine', 'tree_pine.png'),
    ('tree_maple', 'tree_maple.png'),   # art/scripts/maple.py (Silver: maple, Woodcutting 20)
    ('stump', 'stump.png'), ('hole', 'hole.png'), ('tipup_down', 'tipup_down.png'), ('tipup_up', 'tipup_up.png'),
    ('sled_l', 'sled_l.png'), ('sled_r', 'sled_r.png'), ('sled4_l', 'sled4_l.png'), ('sled4_r', 'sled4_r.png'), ('log', 'log.png'),   # sled4: art/scripts/sled.py
    ('heart', 'heart.png'), ('heart_empty', 'heart_empty.png'), ('food', 'food.png'),
    ('flame', 'flame.png'), ('flame_out', 'flame_out.png'), ('energy', 'energy.png'),
    # bunker rooms (art/bunker.py), stamped into the world picture in dig order, and the dig face
    ('room_workshop', 'room_workshop.png'), ('room_shed', 'room_shed.png'), ('room_cellar', 'room_cellar.png'),
    ('room_smoke', 'room_smoke.png'), ('room_still', 'room_still.png'), ('room_face', 'room_face.png'), ('room_radio', 'room_radio.png'), ('room_bed', 'room_bed.png'),
    ('room_aqua', 'room_aqua.png'), ('room_altar', 'room_altar.png'), ('room_worms', 'room_worms.png'), ('room_smithy', 'room_smithy.png'),   # the lower floor's side rooms (art/bunker.py aqua)
    # western woods backdrops (art/scripts/west.py), drawn over the deep-woods strip's top rows
    # art/scripts/cave.py: the cavern in pieces, its shaft and mouth, things placed in it
    ('cave_end_top', 'cave_end_top.png'), ('cave_end_bot', 'cave_end_bot.png'), ('cave_mid_top', 'cave_mid_top.png'),
    ('cave_mid_bot', 'cave_mid_bot.png'), ('cave_shaft', 'cave_shaft.png'), ('cave_mouth', 'cave_mouth.png'),
    ('c_den', 'c_den.png'), ('c_bones', 'c_bones.png'), ('c_mush', 'c_mush.png'), ('c_mush_ledge', 'c_mush_ledge.png'),
    ('c_crystal', 'c_crystal.png'), ('c_pool', 'c_pool.png'),
    ('c_lair', 'c_lair.png'),   # art/scripts/lair.py: where the cave bear sleeps
    ('c_ore', 'c_ore.png'), ('c_ore_e', 'c_ore_e.png'),   # the silver veins in the wall, full and mined out (Silver)
    ('suit_head', 'people/suit_head.png'),   # art/scripts/bear_suit.py
    ('wolf_head', 'people/wolf_head.png'),   # art/scripts/wolf_head.py (Silver: a wolf headdress)
    ('band_old', 'band_old.png'), ('band_mix', 'band_mix.png'), ('band_bog', 'band_bog.png'), ('band_river', 'band_river.png'), ('tree_birch_bog', 'tree_birch_bog.png'),
    ('i_potato', 'i_potato.png'), ('i_baked', 'i_baked.png'), ('i_puskar', 'i_puskar.png'), ('i_roe', 'i_roe.png'), ('i_thermos', 'i_thermos.png'), ('i_mittens', 'i_mittens.png'), ('i_fang', 'i_fang.png'), ('i_crystal', 'i_crystal.png'),   # art/scripts/puskar.py   # fish items use the swim sprites (Silver, Dec 18)
    # things under the western woods (art/scripts/under.py)
    ('u_bear', 'u_bear.png'), ('u_fox', 'u_fox.png'), ('u_roots', 'u_roots.png'), ('u_antler', 'u_antler.png'),
    ('u_hoard', 'u_hoard.png'), ('u_sword', 'u_sword.png'), ('u_frog', 'u_frog.png'),
    ('i_worm', 'i_worm.png'),   # art/scripts/compost.py
    ('bed_bog', 'bed_bog.png'), ('bed_bog_low', 'bed_bog_low.png'),   # art/scripts/raba.py: the peat under the bog
    ('bog_iron', 'bog_iron.png'),   # art/scripts/bog_iron.py
    ('i_meal', 'i_meal.png'), ('i_ore', 'i_ore.png'), ('i_bar', 'i_bar.png'), ('i_cord', 'i_cord.png'),
    ('i_fibre', 'i_fibre.png'), ('i_arrow', 'i_arrow.png'), ('i_tip', 'i_tip.png'), ('i_fat', 'i_fat.png'),
    ('i_iron', 'i_iron.png'), ('i_head', 'i_head.png'), ('i_hammer', 'i_hammer.png'),   # art/scripts/pack_icons.py
    ('tent', 'tent.png'),   # art/scripts/tent.py (Silver: the ice fishing tent)
    ('bucket', 'bucket.png'), ('bucket_e', 'bucket_e.png'), ('bucket_s', 'bucket_s.png'), ('bucket_se', 'bucket_se.png'),   # art/scripts/bucket.py (Silver: a tin bucket)
]
# Extras the game draws only when a graphics idea for them is picked (art/ideas.py). Each is always
# emitted; without an idea it is an empty sprite (frames 0) and costs no flash.
OPTIONAL_ANIMS = ['neighbour_jig', 'raven_hop']
EXTRA_ANIMS = [('river_npc', 'people/river_npc.png', 4, 700, 1, 12, 27),   # (Silver)
               ('sleep', 'people/sleep.png', 4, 700, 1, 0, 19),   # art/sleep.py
               ('potato', 'potato.png', 6, 1000, 0, 8, 15),
               ('compost', 'compost.png', 6, 1000, 0, 27, 22), ('worm', 'worm.png', 2, 600, 1, 0, 0),   # art/scripts/compost.py
               ('iron_pit', 'iron_pit.png', 4, 1000, 0, 14, 3),   # art/scripts/bog_iron.py
               ('willow', 'willow.png', 2, 1000, 0, 30, 63),   # art/scripts/willow.py
               ('frog', 'frog.png', 5, 1000, 0, 7, 9),   # art/scripts/frog.py
               ('boat', 'boat.png', 1, 1000, 0, 24, 18),   # art/scripts/boat.py
               ('nest', 'nest.png', 1, 1000, 0, 7, 6),   # art/scripts/nest.py
               ('bottle', 'bottle.png', 1, 1000, 0, 3, 0),   # art/scripts/bottle.py
               ('lure', 'lure.png', 8, 1000, 0, 0, 0), ('lure_line', 'lure_line.png', 24, 1000, 0, 4, 15), ('lures', 'lures.png', 9, 1000, 0, 0, 0),   # art/scripts/lure.py
               ('birds', 'birds.png', 8, 1000, 0, 4, 5),   # art/scripts/birds.py
               ('raven_fly', 'raven_fly.png', 4, 90, 1, 13, 18),   # art/scripts/raven.py
               ('chest', 'chest.png', 1, 1000, 0, 9, 12), ('hatchet', 'hatchet.png', 1, 1000, 0, 6, 12),   # art/scripts/treasure.py
               ('hatch', 'hatch.png', 6, 1000, 0, 12, 27),   # art/scripts/hatch.py: the bunker's hatch, outside, open .. shut
               ('axe', 'people/axe.png', 8, 150, 1, 20, 40),
               ('kirp', 'kirp.png', 6, 1000, 0, 5, 0),   # art/scripts/kirps.py: a frame per kirp (Silver)
               ('cat_sit', 'cat_sit.png', 2, 700, 1, 12, 13), ('cat_sleep', 'cat_sleep.png', 2, 1100, 1, 8, 7),
               # art/scripts/wild.py, by hand (Silver, Dec 30): hares, the wolf and the fox. The ms go with the speeds in src/game.c (beasts_update)
               ('hare_sit', 'hare_sit.png', 2, 900, 1, 11, 18), ('hare_hop', 'hare_hop.png', 4, 110, 1, 11, 18), ('hare_run', 'hare_run.png', 4, 82, 1, 11, 18),
               ('hare_dead', 'hare_dead.png', 1, 1000, 0, 11, 18), ('wolf_trot', 'wolf_trot.png', 4, 140, 1, 22, 24), ('wolf_run', 'wolf_run.png', 4, 76, 1, 23, 24),
               ('wolf_stand', 'wolf_stand.png', 2, 950, 1, 22, 24), ('wolf_bite', 'wolf_bite.png', 2, 300, 1, 22, 24),
               ('wolf_dead', 'wolf_dead.png', 1, 1000, 0, 22, 24), ('fox_dead', 'fox_dead.png', 1, 1000, 0, 25, 23),
               ('fox_trot', 'fox_trot.png', 4, 105, 1, 25, 23), ('fox_run', 'fox_run.png', 4, 80, 1, 25, 23), ('fox_stand', 'fox_stand.png', 4, 450, 1, 25, 23),
               ('fox_sniff', 'fox_sniff.png', 2, 800, 1, 25, 23), ('fox_leap', 'fox_leap.png', 10, 150, 1, 25, 34), ('fox_hare', 'fox_hare.png', 4, 105, 1, 25, 23), ('fox_hare_run', 'fox_hare_run.png', 4, 80, 1, 25, 23),
               # art/scripts/bear.py (Silver: the cave bear is a boss): walk, the bounding run, rear up + swipe
               ('bear_walk', 'bear_walk.png', 6, 230, 1, 48, 71), ('bear_run', 'bear_run.png', 6, 110, 1, 48, 71),
               ('bear_stand', 'bear_stand.png', 2, 700, 1, 48, 71), ('bear_swipe', 'bear_swipe.png', 3, 300, 0, 48, 71),
               ('bear_dead', 'bear_dead.png', 1, 1000, 0, 48, 71),
               # art/scripts/libahunt.py: the werewolf; draw_were() picks the frames itself, except idle, run and walk
               ('were_idle', 'were_idle.png', 4, 210, 1, 60, 97), ('were_howl', 'were_howl.png', 7, 1000, 0, 60, 97),
               ('were_run', 'were_run.png', 8, 75, 1, 60, 97), ('were_walk', 'were_walk.png', 6, 95, 1, 60, 97),
               ('were_prowl', 'were_prowl.png', 20, 1000, 0, 60, 97), ('were_sniff', 'were_sniff.png', 6, 1000, 0, 60, 97), ('were_turn', 'were_turn.png', 1, 1000, 0, 60, 97),
               ('were_claw', 'were_claw.png', 6, 1000, 0, 60, 97), ('were_hurt', 'were_hurt.png', 2, 1000, 0, 60, 97),
               ('were_die', 'were_die.png', 7, 1000, 0, 60, 97),
               ('fall_maple', 'fall_maple.png', 8, 206, 0, 24, 66),   # art/scripts/maple.py
               ('log_ends', 'log_ends.png', 8, 1000, 0, 0, 0),   # art/scripts/log_ends.py: the woodshed's stack (Silver)
               ('legend', 'legend.png', 12, 180, 1, 0, 0),   # art/bunker.py aqua: the legendary fish, two frames a kind
               ('legend_s', 'legend_s.png', 12, 180, 1, 0, 0), ('legend_b', 'legend_b.png', 12, 180, 1, 0, 0),   # just caught, and full-grown (Silver)
               ('bench', 'bench.png', 1, 1000, 0, 9, 5), ('chair', 'chair.png', 1, 1000, 0, 6, 26)]   # art/scripts/bench.py   # art/scripts/cat.py  # art/scripts/potato.py: growth stages + bone meal
OPAQUE = [('world', 'world_v8.png'), ('starved', 'starved.png')]


# Colours game.c mixes at run time for the sky (pal_mix picks the nearest one, so they must be in the
# palette): the northern lights, the moon's glow and the far woods in snow, storm and fog.
SKY_MIX = [('B2', (0x4f, 0xd6, 0xa4), i * 11 - 3) for i in range(1, 7)] \
    + [(c, (0xc3, 0xd4, 0xea), p) for p in (7, 14, 21) for c in ('K', 'B2')] \
    + [(c, (0x65, 0x73, 0x8f), p) for p in (30, 55) for c in ('K', 'B2', 'B1', 'L')]

# The darkest forest's own colours, near black to pale mist, and two of a glow: game.c (NIGHT_RGB) draws with them.
NIGHT = (0x05080e, 0x0a111a, 0x0e1a25, 0x13242f, 0x19313d, 0x21414d, 0x2b5460, 0x3d8a8c, 0x86e0d2)

ASKED = {(c >> 16, c >> 8 & 255, c & 255) for c in NIGHT + (0x1a0f11, 0x382e3a, 0x545460, 0x786254, 0x836b60, 0xa19f9c, 0x67666a, 0x7a4a2a, 0xa8683a)}      # the darkest forest, the bed's fur, the bear

SKY_ART = ('world_v8.png', 'band_old.png', 'band_mix.png', 'band_bog.png', 'band_river.png')


def unstar(idx):
    """Take the painted stars out of a sky: game.c (draw_stars) draws them fixed on the screen
    instead, so they stay in place as you walk. A star is 1-3 L/S/W pixels with only sky around."""
    K, B2, B1, L, S, W = (PAL_NAMES.index(n) for n in ('K', 'B2', 'B1', 'L', 'S', 'W'))
    h, w = idx.shape
    src, seen = idx.copy(), set()

    def around(y, x):
        return [(j, i) for j in range(max(0, y - 1), min(h, y + 2)) for i in range(max(0, x - 1), min(w, x + 2))
                if (j, i) != (y, x)]

    for y in range(33):
        for x in range(w):
            if src[y, x] not in (L, S, W) or (y, x) in seen or (src[y, x] == L and y >= 16):   # L: dusk dither below
                continue
            star, todo, edge = {(y, x)}, [(y, x)], set()
            while todo:
                for q in around(*todo.pop()):
                    if src[q] not in (L, S, W):
                        edge.add(q)
                    elif q not in star:
                        star.add(q)
                        todo.append(q)
            seen |= star
            cols = [src[q] for q in edge]
            if len(star) > 3 or any(c not in (K, B2, B1) for c in cols) or 2 * cols.count(K) > len(cols):
                continue
            for j, i in star:        # the dither repeats every 4 px
                idx[j, i] = next((src[j, n] for n in (i - 4, i + 4, i - 8, i + 8) if 0 <= n < w and src[j, n] in (B2, B1)
                                  or 0 <= n < w and j < 6 and src[j, n] == K), B2)


def to_idx(path):
    a = np.array(Image.open(path).convert('RGBA'))
    h, w = a.shape[:2]
    idx, mask = rgba_idx(a, path)
    if os.path.basename(path) in SKY_ART:
        unstar(idx)
    return idx, mask, set(int(v) for v in idx[mask])


def rle_row(row):
    """One row -> runs (gfx.c rle_px). Byte n:
      0-63:    n+1 transparent pixels
      64-127:  n-63 pixels of the colour in the next byte
      128-255: n-127 literal pixels follow, one byte each
    A repeat of 3 or more is a run; so is a repeat of 2 that does not interrupt literals."""
    out, lit = bytearray(), bytearray()

    def flush():
        for k in range(0, len(lit), 128):
            part = lit[k:k + 128]
            out.append(127 + len(part))
            out.extend(part)
        lit.clear()

    i, w = 0, len(row)
    while i < w:
        c = int(row[i])
        j = i
        while j < w and row[j] == c and j - i < 64:
            j += 1
        L = j - i
        if c == KEY:
            flush()
            out.append(L - 1)
        elif L >= 3 or (L == 2 and not lit):
            flush()
            out += bytes([63 + L, c])
        else:
            lit.extend([c] * L)
        i = j
    flush()
    return out


def lzss(data, minm=3, maxm=258, win=65535):
    """LZSS for the big opaque pictures (world, starved): a control byte holds 8 flags
    (bit set = match). Literal: 1 byte. Match: 2 bytes offset-1 (little endian) and
    1 byte length-3. Decoded into RAM, one byte per pixel."""
    out = bytearray()
    i, n, head = 0, len(data), {}
    ctrl, bit = 0, 8

    def flag(b):
        nonlocal ctrl, bit
        if bit == 8:
            ctrl = len(out)
            out.append(0)
            bit = 0
        if b:
            out[ctrl] |= 1 << bit
        bit += 1

    def remember(j):
        if j + minm <= n:
            head.setdefault(bytes(data[j:j + minm]), []).append(j)

    while i < n:
        best, bo = 0, 0
        if i + minm <= n:
            for p in reversed(head.get(bytes(data[i:i + minm]), [])[-64:]):
                if i - p > win:
                    break
                L = 0
                while L < maxm and i + L < n and data[p + L] == data[i + L]:
                    L += 1
                if L > best:
                    best, bo = L, i - p
        if best >= minm:
            flag(1)
            out += bytes([(bo - 1) & 255, (bo - 1) >> 8, best - minm])
            for j in range(i, i + best):
                remember(j)
            i += best
        else:
            flag(0)
            out.append(data[i])
            remember(i)
            i += 1
    return out


# ------------------------------------------------------------------ the angler, his neighbours and the animals
# Their strips lie in art/png/people, with people.json: 'frames'. They take the place of the atlas's
# and of the ones in EXTRA_ANIMS; an animation with more frames than it had goes round in the same time.
# The player can recolour the angler's hat, coat and scarf (game.c, character menu): NAME_part.png says which of his
# clothes each pixel is, and is exported as SPR_p_<name>. art/scripts/angler.py draws his and finds the parts.
PEOPLE = os.path.join(PNG, 'people')
PARTS = ['hat', 'coat', 'scarf']      # the player's to colour; then the mittens, and the trousers with the boots
PART_MAPS = len(PARTS) + 2
PART_BASE = [['R', 'S'], ['B1', 'B2'], ['Y', 'R']]
PART_LINE = ['7e2316', '222644', 'a85f30', '2e1c14', '131425']      # the dark lines in each (art/scripts/angler.py)


def rgba_idx(rgba, where=''):
    """RGBA array -> (palette indices, mask of opaque pixels). New colours join the palette."""
    rgba = np.asarray(rgba, np.uint8)
    mask = rgba[..., 3] > 0
    idx = np.zeros(mask.shape, np.uint8)
    rgb = rgba[..., :3].astype(np.uint32)
    code = (rgb[..., 0] << 16) | (rgb[..., 1] << 8) | rgb[..., 2]
    for u in np.unique(code[mask]):
        u = int(u)
        idx[mask & (code == u)] = cidx((u >> 16, (u >> 8) & 255, u & 255), where)
    return idx, mask


def pack(idx, mask, frames, fw):
    """Run-length encode each frame (rows in order). Returns data and frame offsets."""
    h = idx.shape[0]
    v = idx.copy()
    v[~mask] = KEY
    data, offs, seen = bytearray(), [], {}
    for f in range(frames):
        fr = bytearray()
        for y in range(h):
            fr += rle_row(v[y, f * fw:(f + 1) * fw])
        fr = bytes(fr)
        if fr in seen:              # a frame drawn before (e.g. the same pose twice) is stored once
            offs.append(seen[fr])
            continue
        seen[fr] = len(data)
        offs.append(len(data))
        data += fr
    return data, offs


def carr(name, data):
    lines = []
    for i in range(0, len(data), 24):
        lines.append('  ' + ','.join('0x%02x' % b for b in data[i:i + 24]) + ',')
    return 'static const uint8_t ART_DATA %s[%d] = {\n%s\n};\n' % (name, len(data), '\n'.join(lines))


def chosen_ideas(base):
    """Animations from the graphics ideas picked in the dev dashboard (art/ideas/chosen.json,
    {slot: idea id}; see art/ideas.py). Yields (name, meta, idx, mask). Slots apply in index.json
    order, so a later slot (Idle pose) wins over an earlier one (Player)."""
    ideas = os.path.join(HERE, 'ideas')
    try:
        chosen = json.load(open(os.path.join(ideas, 'chosen.json')))
        order = [s['id'] for s in json.load(open(os.path.join(ideas, 'index.json')))['slots']]
    except FileNotFoundError:
        return
    for slot in sorted(chosen, key=lambda s: order.index(s) if s in order else 99):
        iid = chosen[slot]
        if not iid:
            continue
        m = json.load(open(os.path.join(ideas, iid + '.json')))
        idx, mask, _ = to_idx(os.path.join(ideas, iid + '.png'))
        for name, a in m['anims'].items():
            b = base.get(name)
            if name in OPTIONAL_ANIMS:
                pass
            elif not b or (b['w'], b['h']) != (a['w'], a['h']):
                sys.exit('idea %s: %s does not fit the game (no such animation, or another cell size)' % (iid, name))
            yield name, a, idx, mask
        print('idea in use: %s = %s' % (slot, iid))


def main():
    c = ['/* Generated by art/export.py. Do not edit. */', '#include "assets.h"', '',
         '/* Where the packed pictures and the font live. The Game & Watch build (gw/kalamees_core.c)',
         ' * puts them in memory-mapped external flash, so they are read from there and not copied',
         ' * into the RAM overlay. Elsewhere they are plain const data. */',
         '#ifndef ART_DATA', '#define ART_DATA', '#endif', '']
    h = ['/* Generated by art/export.py. Do not edit. */', '#ifndef KALAMEES_ASSETS_H', '#define KALAMEES_ASSETS_H',
         '#include <stdint.h>', '#include "gfx.h"', '']
    h.append('/* Palette as 0xRRGGBB: PAL_COLOURS colours, the rest 0. The first 16 have names. */')
    h.append('extern const uint32_t PALETTE_RGB[256];')
    h.append('enum { %s };' % ', '.join('C_%s' % n for n in PAL_NAMES))
    h.append('enum { %s };      /* the interface */' % ', '.join('U_%s = %d' % (n, len(PAL_NAMES) + i) for i, n in enumerate(UI)))
    pal_at = len(h)
    h.append('')
    total = 0

    def emit(name, idx, mask, used, frames=1, fw=None, ms=0, loop=1, ax=0, ay=0, opaque=False):
        nonlocal total
        hgt, wid = idx.shape
        if opaque:
            data, offs = lzss(bytes(idx.astype(np.uint8).ravel())), [0]
            h.append('#define PIC_%s_W %d' % (name.upper(), wid))
            h.append('#define PIC_%s_H %d' % (name.upper(), hgt))
        else:
            data, offs = pack(idx, mask, frames, fw or wid)
        total += len(data) + 4 * len(offs)
        c.append(carr('d_' + name, data))
        c.append('static const uint32_t o_%s[%d] = {%s};' % (name, len(offs), ','.join(map(str, offs))))
        c.append('const Sprite SPR_%s = {%d, %d, %d, %d, %d, %d, %d, %d, d_%s, o_%s};' % (
            name, wid, hgt, fw or wid, frames, ms, loop, ax, ay, name, name))
        h.append('extern const Sprite SPR_%s;' % name)

    for name, f in OPAQUE:
        idx, mask, used = to_idx(os.path.join(PNG, f))
        emit(name, idx, mask, used, opaque=True)
    for name, f in SPRITES:
        idx, mask, used = to_idx(os.path.join(PNG, f))
        emit(name, idx, mask, used)

    meta = json.load(open(os.path.join(PNG, 'anim_atlas.json')))
    aidx, amask, _ = to_idx(os.path.join(PNG, 'anim_atlas.png'))
    src = {name: (m, aidx, amask) for name, m in meta['anims'].items()}
    for name, m, i, k in chosen_ideas(meta['anims']):
        src[name] = (m, i, k)
    people = json.load(open(os.path.join(PEOPLE, 'people.json')))

    def person(name, n, ms):
        """Its picture in art/png/people when it has one: (idx, mask, used, frames, ms)."""
        k = people['frames'].get(name)
        if k:
            return (*to_idx(os.path.join(PEOPLE, name + '.png')), k, ms * n // k)

    for name in OPTIONAL_ANIMS:
        if name not in src:
            c.append('const Sprite SPR_a_%s = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};  /* off */' % name)
            h.append('extern const Sprite SPR_a_%s;' % name)
    for name, (m, ai, am) in src.items():
        if name.endswith(('_swim', '_hooked', '_flop', '_pack')) or name.startswith(('wels_big_', 'hang_')):      # live fish are fish_* now
            continue
        y, w, hh, n = m['y'], m['w'], m['h'], m['n']
        new = person(name, n, m['ms'])
        if new:
            idx, mask, used, k, ms = new
            if idx.shape != (hh, w * k):
                sys.exit('people/%s.png: %d frames of %d x %d expected' % (name, k, w, hh))
            emit('a_' + name, idx, mask, used, k, w, ms, 1 if m['loop'] else 0, m['anchor'][0], m['anchor'][1])
            continue
        sub_i = ai[y:y + hh, 0:w * n]
        sub_m = am[y:y + hh, 0:w * n]
        used = set(int(v) for v in sub_i[sub_m])
        emit('a_' + name, sub_i, sub_m, used, n, w, m['ms'], 1 if m['loop'] else 0, m['anchor'][0], m['anchor'][1])
    # The fish in the water: each kind at a few lengths (art/png/fish/fish.json), and how they flop on the ice
    fish = json.load(open(os.path.join(PNG, 'fish', 'fish.json')))
    n = max(len(k['sizes']) for k in fish.values())
    for kind, k in fish.items():
        for z, s in enumerate(k['sizes']):
            idx, mask, used = to_idx(os.path.join(PNG, 'fish', s['file']))
            emit('fish_%s_%d' % (kind, z), idx, mask, used, idx.shape[1] // s['w'], s['w'], 0, 0, s['ax'], s['ay'])
    for kind in fish:                                            # one large still for the pack and the cellar
        idx, mask, used = to_idx(os.path.join(PNG, 'fish', 'big_%s.png' % kind))
        emit('big_' + kind, idx, mask, used, 1, idx.shape[1], 0, 0, 0, 0)
        still = os.path.join(PNG, 'fish', 'small_%s.png' % kind)      # all its strips are too big for a place in the pack
        if os.path.exists(still):
            idx, mask, used = to_idx(still)
            emit('small_' + kind, idx, mask, used, 1, idx.shape[1], 0, 0, idx.shape[1] // 2, idx.shape[0] // 2)
    h.append('extern const Sprite *const FISH_BIG[%d];' % len(fish))
    c.append('const Sprite *const FISH_BIG[%d] = {%s};' % (len(fish), ', '.join('&SPR_big_' + kind for kind in fish)))
    h.append('enum { FISH_SIZES = %d, FLOP_FRAMES = 36, FLOP_NUMS = 13 };' % n)
    h.append('extern const Sprite *const FISH_SPR[%d][FISH_SIZES];   /* F_ - 1; 0 after the last */' % len(fish))
    h.append('extern const uint8_t FISH_LEN[%d][FISH_SIZES], FISH_HALF[%d];   /* px from tail to snout; half its height to its length * 256 */' % (len(fish), len(fish)))
    h.append('extern const int16_t FISH_FLOP[%d][2][FLOP_FRAMES][FLOP_NUMS];' % len(fish))
    fill = lambda v: ', '.join(v + ['0'] * (n - len(v)))
    c.append('const Sprite *const FISH_SPR[%d][FISH_SIZES] = {%s};' % (len(fish), ', '.join('{%s}' % fill(['&SPR_fish_%s_%d' % (kind, z) for z in range(len(k['sizes']))]) for kind, k in fish.items())))
    c.append('const uint8_t FISH_LEN[%d][FISH_SIZES] = {%s};' % (len(fish), ', '.join('{%s}' % fill([str(s['len']) for s in k['sizes']]) for k in fish.values())))
    c.append('const uint8_t FISH_HALF[%d] = {%s};' % (len(fish), ', '.join(str(k['half']) for k in fish.values())))
    flop = np.fromfile(os.path.join(PNG, 'fish', 'flop.bin'), '<i2').reshape(len(fish), 2, 36, 13)
    c.append('const int16_t ART_DATA FISH_FLOP[%d][2][FLOP_FRAMES][FLOP_NUMS] = {\n%s\n};' % (len(fish), ',\n'.join('  {%s}' % ', '.join('{%s}' % ','.join('{%s}' % ','.join(map(str, f)) for f in t) for t in k) for k in flop)))
    total += flop.nbytes
    h.append('')
    h.append('/* Recolourable angler parts: PART_SPR row = an angler animation, its part map (0 none, 1 hat, 2 coat, 3 scarf,')
    h.append(' * 4 mittens, 5 trousers and boots), and the female angler\'s two (none: PART_FEMALE 0). PART_BASE is each part\'s main')
    h.append(' * and second colour, PART_LINE the dark lines in it. */')
    h.append('enum { NPARTS = %d, PART_MAPS = %d };' % (len(PARTS), PART_MAPS))
    h.append('extern const uint8_t PART_BASE[NPARTS][2], PART_LINE[PART_MAPS];')
    h.append('extern const Sprite *const PART_SPR[][4];')
    h.append('extern const int PART_N, PART_FEMALE;')
    rows = []
    for name, k in people['frames'].items():
        f = os.path.join(PEOPLE, name + '_part.png')
        if os.path.exists(f):
            pm = np.asarray(Image.open(f))
            emit('p_' + name, pm, pm > 0, set(range(1, PART_MAPS + 1)), k, pm.shape[1] // k)
            rows.append('{&SPR_a_%s, &SPR_p_%s, 0, 0}' % (name, name))
    c.append('const uint8_t PART_BASE[NPARTS][2] = {%s};' % ', '.join('{%s}' % ', '.join(str(PAL_NAMES.index(x)) for x in b) for b in PART_BASE))
    c.append('const uint8_t PART_LINE[PART_MAPS] = {%s};' % ', '.join(str(cidx(tuple(bytes.fromhex(x)), 'people')) for x in PART_LINE))
    c.append('const Sprite *const PART_SPR[][4] = {%s};' % ', '.join(rows))
    c.append('const int PART_N = %d, PART_FEMALE = 0;' % len(rows))
    h.append('')
    # Strips made by their own scripts: (name, file, frames, ms, loop, anchor x, anchor y)
    for name, f, n, ms, loop, ax, ay in EXTRA_ANIMS:
        new = person(name, n, ms)
        if new:
            idx, mask, used, n, ms = new
        else:
            idx, mask, used = to_idx(os.path.join(PNG, f))
        emit('a_' + name, idx, mask, used, n, idx.shape[1] // n, ms, loop, ax, ay)

    # Font: Press Start 2P rasterised at 8 px (crisp 8x8 cells), ASCII 32..126 + 127 = middle dot.
    font = ImageFont.truetype(os.path.join(HERE, 'ps2p.ttf'), 8)
    chars = [chr(i) for i in range(32, 127)] + ['\u00b7'] + list('ÕÄÖÜŠŽ') + list(ARROWS)   # 128..133: Estonian, 134..137 arrows (gfx.c decodes UTF-8)
    fdat = bytearray()
    for ch in chars:
        im = Image.new('L', (8, 8))
        ImageDraw.Draw(im).text((0, 0), ch, font=font, fill=255)
        a = np.array(im) > 127
        if ch in ARROWS:            # the font has no arrows: drawn here (Silver: arrow icons for UP/DOWN)
            a = np.array([[c == '#' for c in r.ljust(8, '.')] for r in ARROWS[ch]])
        for r in range(8):
            b = 0
            for x in range(8):
                if a[r, x]:
                    b |= 0x80 >> x
            fdat.append(b)
    c.append(carr('FONT8_DATA', fdat).replace('static const', 'const'))
    h.append('extern const uint8_t FONT8_DATA[%d]; /* 8 bytes per glyph, ASCII 32..127 (127 = middle dot), 128..133 = Õ Ä Ö Ü Š Ž, 134..137 = ↑ ↓ ← → */' % len(fdat))
    total += len(fdat)

    # Light remap tables for gfx_light(): SHADE[SHADE_LEVELS + l][c] is colour c made l steps
    # darker (l < 0, a little cooler) or brighter (l > 0, warmer, like lamp light).
    for base, to, pct in SKY_MIX:                  # last, so the art's own colours keep their numbers
        cidx(tuple(int(a + (b - a) * pct / 100) for a, b in zip(PAL[PAL_NAMES.index(base)], to)), 'sky mix')
    for rgb in NIGHT:
        cidx((rgb >> 16, rgb >> 8 & 255, rgb & 255), 'night')
    P = np.array(PAL, float)
    shade = []
    for l in range(-SHADE_LEVELS, SHADE_LEVELS + 1):
        if l < 0:
            want = P * (1 + 0.16 * l) * np.array([0.96, 0.98, 1.03])
        else:
            want = P + (P * 0.17 * l + 9 * l) * np.array([1.0, 0.82, 0.55])
        dist = ((want[:, None, :] - P[None]) ** 2).sum(2)
        row = list(np.argmin(dist, axis=1)) + list(range(len(PAL), 256))
        shade.append(row)
    h.append('#define SHADE_LEVELS %d' % SHADE_LEVELS)
    h.append('extern const uint8_t SHADE[2 * SHADE_LEVELS + 1][256];  /* gfx_light() remaps */')
    c.append('const uint8_t SHADE[%d][256] = {\n%s\n};' % (len(shade), ',\n'.join(
        '  {' + ','.join(str(int(v)) for v in row) + '}' for row in shade)))
    total += 256 * len(shade)
    pal = PAL + [(0, 0, 0)] * (256 - len(PAL))
    c.append('const uint32_t PALETTE_RGB[256] = {\n%s\n};' % '\n'.join(
        '  ' + ','.join('0x%02x%02x%02x' % p for p in pal[i:i + 8]) + ',' for i in range(0, 256, 8)))
    h.insert(pal_at, '#define PAL_COLOURS %d' % len(PAL))
    h += ['', '#endif', '']
    open(os.path.join(OUT, 'assets.c'), 'w').write('\n'.join(c) + '\n')
    open(os.path.join(OUT, 'assets.h'), 'w').write('\n'.join(h))
    print('assets: %d bytes of image data, %d colours' % (total, len(PAL)))


if __name__ == '__main__':
    main()
