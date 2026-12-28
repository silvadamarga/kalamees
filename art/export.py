#!/usr/bin/env python3
"""Export Kalamees art to C (src/assets.c + src/assets.h).

Every image becomes 8-bit palette indices, run-length encoded row by row (see
rle_row) to keep flash use small. The palette is built from the art: indices 0-15 are
the original 16 colours (C_K, C_B2, ... in assets.h), and every other colour a picture
uses is added after them in the order the export meets it, up to 255 colours. Index 255
(GFX_KEY) is the transparent pixel in sprites. Both the browser build and the Game & Watch
build compile the same generated files.

Graphics ideas picked in the dev dashboard (art/ideas/chosen.json) replace atlas animations.
Inputs (art/png/): world_v7.png and room_*.png (art/bunker.py), sleep.png (art/sleep.py), anim_atlas.png + anim_atlas.json, the small
sprites/icons, starved.png, and ps2p.ttf (Press Start 2P, OFL) for the font.

Run: python3 art/export.py   (from the kalamees-src folder)
"""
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
LUT = {c: i for i, c in enumerate(PAL)}
KEY = 255          # transparent sprite pixel (GFX_KEY); never a colour
SHADE_LEVELS = 3   # gfx_light() steps each way
MAX_COLOURS = 255


def cidx(c, where=''):
    """Palette index of RGB colour c; a new colour is added to the palette."""
    i = LUT.get(c)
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
    ('sled_l', 'sled_l.png'), ('sled_r', 'sled_r.png'), ('log', 'log.png'),
    ('heart', 'heart.png'), ('heart_empty', 'heart_empty.png'), ('food', 'food.png'),
    ('flame', 'flame.png'), ('flame_out', 'flame_out.png'), ('energy', 'energy.png'),
    # bunker rooms (art/bunker.py), stamped into the world picture in dig order, and the dig face
    ('room_workshop', 'room_workshop.png'), ('room_shed', 'room_shed.png'), ('room_cellar', 'room_cellar.png'),
    ('room_smoke', 'room_smoke.png'), ('room_still', 'room_still.png'), ('room_face', 'room_face.png'), ('room_radio', 'room_radio.png'), ('room_bed', 'room_bed.png'),
    ('room_aqua', 'room_aqua.png'), ('room_altar', 'room_altar.png'), ('room_worms', 'room_worms.png'),   # the lower floor's side rooms (art/bunker.py aqua)
    # western woods backdrops (art/scripts/west.py), drawn over the deep-woods strip's top rows
    # art/scripts/cave.py: the cavern in pieces, its shaft and mouth, things placed in it
    ('cave_end_top', 'cave_end_top.png'), ('cave_end_bot', 'cave_end_bot.png'), ('cave_mid_top', 'cave_mid_top.png'),
    ('cave_mid_bot', 'cave_mid_bot.png'), ('cave_shaft', 'cave_shaft.png'), ('cave_mouth', 'cave_mouth.png'),
    ('c_den', 'c_den.png'), ('c_bones', 'c_bones.png'), ('c_mush', 'c_mush.png'), ('c_mush_ledge', 'c_mush_ledge.png'),
    ('c_crystal', 'c_crystal.png'), ('c_pool', 'c_pool.png'),
    ('c_lair', 'c_lair.png'),   # art/scripts/lair.py: where the cave bear sleeps
    ('c_ore', 'c_ore.png'), ('c_ore_e', 'c_ore_e.png'),   # the silver veins in the wall, full and mined out (Silver)
    ('suit_head', 'suit_head.png'),   # art/scripts/bear_suit.py
    ('wolf_head', 'wolf_head.png'),   # art/scripts/wolf_head.py (Silver: a wolf headdress)
    ('band_old', 'band_old.png'), ('band_mix', 'band_mix.png'), ('band_bog', 'band_bog.png'), ('band_river', 'band_river.png'), ('tree_birch_bog', 'tree_birch_bog.png'),
    ('i_potato', 'i_potato.png'), ('i_baked', 'i_baked.png'), ('i_puskar', 'i_puskar.png'), ('i_roe', 'i_roe.png'), ('i_thermos', 'i_thermos.png'), ('i_mittens', 'i_mittens.png'), ('i_fang', 'i_fang.png'), ('i_crystal', 'i_crystal.png'),   # art/scripts/puskar.py   # fish items use the swim sprites (Silver, Dec 18)
    # things under the western woods (art/scripts/under.py)
    ('u_bear', 'u_bear.png'), ('u_fox', 'u_fox.png'), ('u_roots', 'u_roots.png'), ('u_antler', 'u_antler.png'),
    ('u_hoard', 'u_hoard.png'), ('u_sword', 'u_sword.png'), ('u_frog', 'u_frog.png'),
    ('u_lava', 'u_lava.png'), ('i_worm', 'i_worm.png'),   # art/scripts/lava.py (Silver: lava under the bog, worms)
    ('tent', 'tent.png'),   # art/scripts/tent.py (Silver: the ice fishing tent)
    ('bucket', 'bucket.png'), ('bucket_e', 'bucket_e.png'), ('bucket_s', 'bucket_s.png'), ('bucket_se', 'bucket_se.png'),   # art/scripts/bucket.py (Silver: a tin bucket)
]
# Extras the game draws only when a graphics idea for them is picked (art/ideas.py). Each is always
# emitted; without an idea it is an empty sprite (frames 0) and costs no flash.
OPTIONAL_ANIMS = ['neighbour_jig', 'fox_trot', 'raven_hop', 'burbot_swim', 'roach_swim']
EXTRA_ANIMS = [('river_npc', 'river_npc.png', 4, 700, 1, 12, 27),   # art/scripts/river_npc.py (Silver)
               ('sleep', 'sleep.png', 4, 700, 1, 0, 19),   # art/sleep.py
               ('potato', 'potato.png', 6, 1000, 0, 8, 15),
               ('compost', 'compost.png', 6, 1000, 0, 27, 22), ('worm', 'worm.png', 2, 600, 1, 0, 0),   # art/scripts/lava.py
               ('willow', 'willow.png', 2, 1000, 0, 30, 63),   # art/scripts/willow.py
               ('frog', 'frog.png', 5, 1000, 0, 7, 9),   # art/scripts/frog.py
               ('boat', 'boat.png', 1, 1000, 0, 24, 18),   # art/scripts/boat.py
               ('nest', 'nest.png', 1, 1000, 0, 7, 6),   # art/scripts/nest.py
               ('bottle', 'bottle.png', 1, 1000, 0, 3, 0),   # art/scripts/bottle.py
               ('lure', 'lure.png', 8, 1000, 0, 0, 0), ('lure_line', 'lure_line.png', 24, 1000, 0, 4, 15), ('lures', 'lures.png', 9, 1000, 0, 0, 0),   # art/scripts/lure.py
               ('birds', 'birds.png', 8, 1000, 0, 4, 5),   # art/scripts/birds.py
               ('chest', 'chest.png', 1, 1000, 0, 9, 12), ('hatchet', 'hatchet.png', 1, 1000, 0, 6, 12),   # art/scripts/treasure.py
               ('hatch', 'hatch.png', 6, 1000, 0, 12, 27),   # art/scripts/hatch.py: the bunker's hatch, outside, open .. shut
               ('axe', 'axe.png', 8, 150, 1, 20, 40),
               ('kirp', 'kirp.png', 6, 1000, 0, 5, 0),   # art/scripts/kirps.py: a frame per kirp (Silver)
               ('cat_sit', 'cat_sit.png', 2, 700, 1, 12, 13), ('cat_sleep', 'cat_sleep.png', 2, 1100, 1, 8, 7),
               # art/scripts/hunt.py (Silver, Dec 18): hares and the wolf
               ('hare_sit', 'hare_sit.png', 2, 900, 1, 9, 13), ('hare_hop', 'hare_hop.png', 4, 90, 1, 9, 13),
               ('hare_dead', 'hare_dead.png', 1, 1000, 0, 9, 13), ('wolf_trot', 'wolf_trot.png', 4, 140, 1, 22, 25),
               ('wolf_stand', 'wolf_stand.png', 2, 260, 1, 22, 25), ('wolf_bite', 'wolf_bite.png', 2, 300, 1, 22, 25),
               ('wolf_dead', 'wolf_dead.png', 1, 1000, 0, 22, 25), ('fox_dead', 'fox_dead.png', 1, 1000, 0, 20, 22),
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


# ------------------------------------------------------------------ player parts
# The player can recolour the angler's hat, coat and scarf (game.c, character menu). For every
# angler animation the export writes a part map (SPR_p_<name>: 0 = none, 1 hat, 2 coat, 3 scarf, 4 mittens,
# RLE like a sprite) and each part's own colours (PART_BASE). The game swaps only those colours
# and only on part pixels, so fish, tools and fire keep theirs.
# A part's pixels are found by drawing the angler again (anim.py, with the same LOOK) with that
# part in another colour and comparing.
PARTS = ['hat', 'coat', 'scarf']
MITTS = len(PARTS) + 1      # the mittens in the part maps
# Where each part's colours come from: 'lk:<key>' a LOOK key (anim.py lk()), 'hl:<c>' a head-row
# letter. Main colour first. A look's own `parts` (art/ideas.py) override these.
PART_SRC = dict(hat=['hl:R', 'hl:s'], coat=['lk:coat', 'lk:coat_d'], scarf=['lk:scarf', 'lk:scarf_end', 'hl:Y'])
LK_DEFAULT = dict(coat='B1', coat_d='B2', scarf='Y', scarf_end='R')
# The woman angler (character menu BODY row, a look's `female` in art/ideas.py) is shelved: every
# angler animation again costs about 37 KB of flash. True builds her; game.c needs no change.
WOMAN_ANGLER = False


def player_look(chosen_player):
    """The angler's LOOK, part sources and female head (or None) for the picked player idea."""
    sys.path.insert(0, HERE)
    import ideas
    if not chosen_player:
        return {}, dict(PART_SRC), None
    found = [L for L in ideas.LOOKS if L['id'] == chosen_player]
    if not found:
        return None
    L = found[0]
    return L['look'], dict(PART_SRC, **L.get('parts', {})), L.get('female')


def render_angler(look, names):
    """anim.py with this LOOK: angler animation name -> RGBA strip."""
    import ideas
    ns = ideas.load_anim(look)
    out = {}
    for n in names:
        cells = ns['anims'][n]['cells']
        out[n] = np.concatenate([np.asarray(getattr(c, 'a', c), np.uint8) for c in cells], axis=1)
    return out, ns['HL']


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


def player_parts(look, src, emitted):
    """emitted: angler animation name -> (idx, mask) as exported. Returns ({name: part map},
    [[main, second] per part]) or None when the drawing is not anim.py's with this LOOK."""
    names = list(emitted)
    base, hl = render_angler(look, names)
    for n in names:                               # the export must be this exact drawing
        idx, mask = rgba_idx(base[n])
        if idx.shape != emitted[n][0].shape or not np.array_equal(mask, emitted[n][1]) \
                or not np.array_equal(idx[mask], emitted[n][0][mask]):
            print('player parts: %s does not match anim.py, no recolouring' % n)
            return None
    parts = {n: np.zeros(emitted[n][0].shape, np.uint8) for n in names}
    colours = []
    for pi, part in enumerate(PARTS):
        cols = []
        for ref in src[part]:
            kind, key = ref.split(':')
            cols.append(hl[key] if kind == 'hl' else look.get(key, LK_DEFAULT[key]))
        uniq = list(dict.fromkeys(cols))
        colours.append([PAL_NAMES.index(c) for c in uniq[:2]] + [255] * (2 - len(uniq[:2])))
        probe = next(c for c in ('Q3', 'W', 'K', 'G2') if c not in uniq)
        lk = json.loads(json.dumps(look))
        lk['hl'] = dict(lk.get('hl', {}))
        for ref in src[part]:
            kind, key = ref.split(':')
            if kind == 'hl':
                lk['hl'][key] = probe
            else:
                lk[key] = probe
        other, _ = render_angler(lk, names)
        for n in names:
            diff = np.any(other[n] != base[n], axis=2) & emitted[n][1]
            parts[n][diff & (parts[n] == 0)] = pi + 1
    other, _ = render_angler(dict(look, mitt='W'), names)      # the mittens: not the player's to colour, Kalev's are red (game.c)
    for n in names:
        parts[n][np.any(other[n] != base[n], axis=2) & emitted[n][1] & (parts[n] == 0)] = MITTS
    return parts, colours


def female_look(look, female):
    """The LOOK with the female head (art/ideas.py `female`: head rows and hair letters)."""
    import ideas
    lk = json.loads(json.dumps(look))
    lk.update(head_r=female['head_r'], head_blink=ideas.blink(female['head_r']), head_back=female['head_back'])
    lk['hl'] = dict(lk.get('hl', {}), **female.get('hl', {}))
    return lk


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
    for name in OPTIONAL_ANIMS:
        if name not in src:
            c.append('const Sprite SPR_a_%s = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};  /* off */' % name)
            h.append('extern const Sprite SPR_a_%s;' % name)
    emitted = {}
    for name, (m, ai, am) in src.items():
        if name.endswith(('_hooked', '_flop')) or name.startswith('wels_big_'):      # the fish in the water are fish_* now
            continue
        y, w, hh, n = m['y'], m['w'], m['h'], m['n']
        sub_i = ai[y:y + hh, 0:w * n]
        sub_m = am[y:y + hh, 0:w * n]
        used = set(int(v) for v in sub_i[sub_m])
        emit('a_' + name, sub_i, sub_m, used, n, w, m['ms'], 1 if m['loop'] else 0, m['anchor'][0], m['anchor'][1])
        emitted[name] = (sub_i, sub_m)
    # The fish in the water: each kind at a few lengths (art/png/fish/fish.json), and how they flop on the ice
    fish = json.load(open(os.path.join(PNG, 'fish', 'fish.json')))
    n = max(len(k['sizes']) for k in fish.values())
    for kind, k in fish.items():
        for z, s in enumerate(k['sizes']):
            idx, mask, used = to_idx(os.path.join(PNG, 'fish', s['file']))
            emit('fish_%s_%d' % (kind, z), idx, mask, used, idx.shape[1] // s['w'], s['w'], 0, 0, s['ax'], s['ay'])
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
    # Player parts (see player_parts) and the female angler (same poses, another head). Only for
    # the angler as anim.py draws it; an idle-pose idea or a hand-edited atlas turns both off.
    try:
        chosen_player = json.load(open(os.path.join(HERE, 'ideas', 'chosen.json'))).get('player')
    except FileNotFoundError:
        chosen_player = None
    sys.path.insert(0, HERE)
    import ideas
    names = [n for n in ideas.ANGLER if n in emitted]
    pl = player_look(chosen_player)
    pp = player_parts(pl[0], pl[1], {n: emitted[n] for n in names}) if pl else None
    fp = None
    if pp and pl[2] and WOMAN_ANGLER:
        flook = female_look(pl[0], pl[2])
        frgba, _ = render_angler(flook, names)
        fem = {n: rgba_idx(frgba[n]) for n in names}
        fp = player_parts(flook, pl[1], fem)
        if fp:
            for n in names:
                m = src[n][0]
                fi, fm = fem[n]
                emit('f_' + n, fi, fm, set(int(v) for v in fi[fm]), m['n'], m['w'], m['ms'],
                     1 if m['loop'] else 0, m['anchor'][0], m['anchor'][1])
    ideas.shutil.rmtree(ideas.workdir(), ignore_errors=True)
    ideas._work = None
    h.append('')
    h.append('/* Recolourable angler parts (hat, coat, scarf): PART_SPR row = an angler animation, its')
    h.append(' * part map (0 none, 1 hat, 2 coat, 3 scarf, 4 mittens), the female angler\'s animation and her part map')
    h.append(' * (0, 0 when there is none: PART_FEMALE 0). PART_BASE is each part\'s main and second colour')
    h.append(' * (255 = none), the same for both. PART_N 0: no recolouring in this build. */')
    h.append('#define NPARTS %d' % len(PARTS))
    h.append('extern const uint8_t PART_BASE[NPARTS][2];')
    h.append('extern const Sprite *const PART_SPR[][4];')
    h.append('extern const int PART_N, PART_FEMALE;')
    rows = []
    if pp:
        parts, colours = pp
        for name, pm in parts.items():
            m = src[name][0]
            emit('p_' + name, pm, pm > 0, {1, 2, 3, MITTS}, m['n'], m['w'])
            f = ''
            if fp:
                emit('q_' + name, fp[0][name], fp[0][name] > 0, {1, 2, 3, MITTS}, m['n'], m['w'])
                f = '&SPR_f_%s, &SPR_q_%s' % (name, name)
            rows.append('{&SPR_a_%s, &SPR_p_%s, %s}' % (name, name, f or '0, 0'))
        print('player parts: %d animations%s' % (len(rows), ', female angler too' if fp else ''))
    else:
        colours = [[255, 255]] * len(PARTS)
    c.append('const uint8_t PART_BASE[NPARTS][2] = {%s};' % ', '.join('{%d, %d}' % tuple(x) for x in colours))
    c.append('const Sprite *const PART_SPR[][4] = {%s};' % (', '.join(rows) or '{0, 0, 0, 0}'))
    c.append('const int PART_N = %d, PART_FEMALE = %d;' % (len(rows), 1 if fp else 0))
    h.append('')
    # Strips made by their own scripts: (name, file, frames, ms, loop, anchor x, anchor y)
    for name, f, n, ms, loop, ax, ay in EXTRA_ANIMS:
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
