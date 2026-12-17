#!/usr/bin/env python3
"""Export Kalamees art to C (src/assets.c + src/assets.h).

Every image becomes 4-bit palette indices, run-length encoded row by row (see
rle_row) to keep flash use small. Sprites keep transparency with a colour key:
an index the image never uses. Both the browser build and the Game & Watch build
compile the same generated files.

Graphics ideas picked in the dev dashboard (art/ideas/chosen.json) replace atlas animations.
Inputs (art/png/): world_v6.png (art/widen_bunker.py), sleep.png (art/sleep.py), anim_atlas.png + anim_atlas.json, the small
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

# The one shared 16-colour palette (same order as anim.py's PAL).
PAL_NAMES = ['K', 'B2', 'B1', 'L', 'I', 'S', 'W', 'O', 'Q3', 'Q2', 'Q1', 'G2', 'G1', 'M', 'R', 'Y']
PAL_HEX = ['#0b1020', '#1d2a4f', '#3b4f80', '#8a88b4', '#7d9ac4', '#c3d4ea', '#f4f8fd', '#eba06a',
           '#0a232e', '#174554', '#2b6e7e', '#2f421c', '#6f8a3a', '#4a2f22', '#d9573a', '#f2c46a']
PAL = [tuple(int(h[i:i + 2], 16) for i in (1, 3, 5)) for h in PAL_HEX]
LUT = {c: i for i, c in enumerate(PAL)}

# Small sprites: (C name, file)
SPRITES = [
    ('tree_spruce', 'tree_spruce.png'), ('tree_birch', 'tree_birch.png'), ('tree_pine', 'tree_pine.png'),
    ('stump', 'stump.png'), ('hole', 'hole.png'), ('tipup_down', 'tipup_down.png'), ('tipup_up', 'tipup_up.png'),
    ('sled_l', 'sled_l.png'), ('sled_r', 'sled_r.png'), ('log', 'log.png'),
    ('heart', 'heart.png'), ('heart_empty', 'heart_empty.png'), ('food', 'food.png'),
    ('flame', 'flame.png'), ('flame_out', 'flame_out.png'),
    ('i_pr', 'i_pr.png'), ('i_pc', 'i_pc.png'), ('i_kr', 'i_kr.png'), ('i_kc', 'i_kc.png'), ('i_b', 'i_b.png'),
]
# Extras the game draws only when a graphics idea for them is picked (art/ideas.py). Each is always
# emitted; without an idea it is an empty sprite (frames 0) and costs no flash.
OPTIONAL_ANIMS = ['neighbour_jig', 'fox_trot', 'raven_hop', 'burbot_swim', 'roach_swim']
EXTRA_ANIMS = [('sleep', 'sleep.png', 4, 700, 1, 0, 19)]  # art/sleep.py
OPAQUE = [('world', 'world_v6.png'), ('starved', 'starved.png')]


def to_idx(path):
    a = np.array(Image.open(path).convert('RGBA'))
    h, w = a.shape[:2]
    idx = np.zeros((h, w), np.uint8)
    mask = a[..., 3] > 0
    used = set()
    for y in range(h):
        for x in range(w):
            if mask[y, x]:
                c = tuple(int(v) for v in a[y, x, :3])
                if c not in LUT:
                    sys.exit('%s: colour %s at %d,%d is not in the palette' % (path, c, x, y))
                idx[y, x] = LUT[c]
                used.add(LUT[c])
    return idx, mask, used


def rle_row(row):
    """One row -> runs. Byte: high nibble n, low nibble colour.
    n < 15: run of n+1 pixels. n == 15: run of 16 + next byte (16..271)."""
    out = bytearray()
    i, w = 0, len(row)
    while i < w:
        c = int(row[i])
        j = i
        while j < w and row[j] == c and j - i < 271:
            j += 1
        L = j - i
        if L <= 15:
            out.append(((L - 1) << 4) | c)
        else:
            out.append(0xF0 | c)
            out.append(L - 16)
        i = j
    return out


def lzss(data, minm=3, maxm=258, win=65535):
    """LZSS for the big opaque pictures (world, starved): a control byte holds 8 flags
    (bit set = match). Literal: 1 byte. Match: 2 bytes offset-1 (little endian) and
    1 byte length-3. Decoded once into RAM as packed 4-bit pixels."""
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


def pack4(idx):
    h, w = idx.shape
    v = idx if w % 2 == 0 else np.pad(idx, ((0, 0), (0, 1)))
    return bytes((v[:, 0::2] << 4) | v[:, 1::2])


def pack(idx, mask, key, frames, fw):
    """Run-length encode each frame (rows in order). Returns data and frame offsets."""
    h = idx.shape[0]
    v = idx.copy()
    v[~mask] = key
    data, offs = bytearray(), []
    for f in range(frames):
        offs.append(len(data))
        for y in range(h):
            data += rle_row(v[y, f * fw:(f + 1) * fw])
    return data, offs


def carr(name, data):
    lines = []
    for i in range(0, len(data), 24):
        lines.append('  ' + ','.join('0x%02x' % b for b in data[i:i + 24]) + ',')
    return 'static const uint8_t %s[%d] = {\n%s\n};\n' % (name, len(data), '\n'.join(lines))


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
    c = ['/* Generated by art/export.py. Do not edit. */', '#include "assets.h"', '']
    h = ['/* Generated by art/export.py. Do not edit. */', '#ifndef KALAMEES_ASSETS_H', '#define KALAMEES_ASSETS_H',
         '#include <stdint.h>', '#include "gfx.h"', '']
    h.append('/* Palette as 0xRRGGBB. */')
    h.append('extern const uint32_t PALETTE_RGB[16];')
    c.append('const uint32_t PALETTE_RGB[16] = {%s};' % ','.join('0x%s' % x[1:] for x in PAL_HEX))
    h.append('enum { %s };' % ', '.join('C_%s' % n for n in PAL_NAMES))
    h.append('')
    total = 0

    def emit(name, idx, mask, used, frames=1, fw=None, ms=0, loop=1, ax=0, ay=0, opaque=False):
        nonlocal total
        free = [i for i in range(16) if i not in used]
        key = 255 if opaque else free[0]
        if not opaque and not free:
            sys.exit(name + ': uses all 16 colours, no colour key left')
        hgt, wid = idx.shape
        if opaque:
            data, offs = lzss(pack4(idx)), [0]
        else:
            data, offs = pack(idx, mask, key, frames, fw or wid)
        total += len(data) + 4 * len(offs)
        c.append(carr('d_' + name, data))
        c.append('static const uint32_t o_%s[%d] = {%s};' % (name, len(offs), ','.join(map(str, offs))))
        c.append('const Sprite SPR_%s = {%d, %d, %d, %d, %d, %d, %d, %d, %d, d_%s, o_%s};' % (
            name, wid, hgt, fw or wid, frames, key, ms, loop, ax, ay, name, name))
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
            c.append('const Sprite SPR_a_%s = {0, 0, 0, 0, 255, 0, 0, 0, 0, 0, 0};  /* off */' % name)
            h.append('extern const Sprite SPR_a_%s;' % name)
    for name, (m, ai, am) in src.items():
        y, w, hh, n = m['y'], m['w'], m['h'], m['n']
        sub_i = ai[y:y + hh, 0:w * n]
        sub_m = am[y:y + hh, 0:w * n]
        used = set(int(v) for v in sub_i[sub_m])
        emit('a_' + name, sub_i, sub_m, used, n, w, m['ms'], 1 if m['loop'] else 0, m['anchor'][0], m['anchor'][1])
    # Strips made by their own scripts: (name, file, frames, ms, loop, anchor x, anchor y)
    for name, f, n, ms, loop, ax, ay in EXTRA_ANIMS:
        idx, mask, used = to_idx(os.path.join(PNG, f))
        emit('a_' + name, idx, mask, used, n, idx.shape[1] // n, ms, loop, ax, ay)

    # Font: Press Start 2P rasterised at 8 px (crisp 8x8 cells), ASCII 32..126 + 127 = middle dot.
    font = ImageFont.truetype(os.path.join(HERE, 'ps2p.ttf'), 8)
    chars = [chr(i) for i in range(32, 127)] + ['\u00b7']
    fdat = bytearray()
    for ch in chars:
        im = Image.new('L', (8, 8))
        ImageDraw.Draw(im).text((0, 0), ch, font=font, fill=255)
        a = np.array(im) > 127
        for r in range(8):
            b = 0
            for x in range(8):
                if a[r, x]:
                    b |= 0x80 >> x
            fdat.append(b)
    c.append(carr('FONT8_DATA', fdat).replace('static const', 'const'))
    h.append('extern const uint8_t FONT8_DATA[%d]; /* 8 bytes per glyph, ASCII 32..127 (127 = middle dot) */' % len(fdat))
    total += len(fdat)

    h += ['', '#endif', '']
    open(os.path.join(OUT, 'assets.c'), 'w').write('\n'.join(c) + '\n')
    open(os.path.join(OUT, 'assets.h'), 'w').write('\n'.join(h))
    print('assets: %d bytes of image data' % total)


if __name__ == '__main__':
    main()
