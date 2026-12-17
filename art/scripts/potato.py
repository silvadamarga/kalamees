#!/usr/bin/env python3
"""Potato plot in the bog (v13, Silver: grow potatoes, bone meal for more).

png/potato.png: 6 frames of 16x16, bottom row = the ground line (anchor 8,15):
  0 tilled mound, empty     1 sprout       2 leafy plant
  3 flowering (white/lilac) 4 ripe: yellowing leaves, potatoes showing at the mound
  5 overlay: bone meal sprinkled on the mound (drawn over 1-4 when fed)
png/i_potato.png: 10x8 potato for the pack, png/i_baked.png: baked potato.
Base palette only. Run: python3 art/scripts/potato.py
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
HEX = {'K': '0b1020', 'B': '3b4f80', 'L': '8a88b4', 'S': 'c3d4ea', 'W': 'f4f8fd', 'O': 'eba06a', 'g': '2f421c',
       'G': '6f8a3a', 'M': '4a2f22', 'Y': 'f2c46a', 'R': 'd9573a'}
C = {k: np.array([int(v[i:i + 2], 16) for i in (0, 2, 4)] + [255], np.uint8) for k, v in HEX.items()}


def grid(rows):
    h, w = len(rows), max(len(r) for r in rows)
    a = np.zeros((h, w, 4), np.uint8)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch != '.':
                a[y, x] = C[ch]
    return a


MOUND = [
    "................",
    "....KKKKKKKK....",
    "..KKMOMMMOMMKK..",
    ".KMMMMOMMMMOMMK.",
    "KMMOMMMMMOMMMMMK",
]


def frame(plant):
    rows = ["." * 16 for _ in range(11)] + MOUND
    a = grid(rows)
    if plant:
        p = grid(plant)
        m = p[..., 3] > 0
        a[:p.shape[0]][m] = p[m]
    return a


SPROUT = ["." * 16] * 8 + [
    ".......G.G......",
    "......GgGGg.....",
    ".......gG.......",
    ".......g........",
]
LEAFY = ["." * 16] * 3 + [
    "......G..G......",
    "....GGGggGGG....",
    "...GgGGGgGGgG...",
    "..GGGgGGGGgGGG..",
    "...gGGGgGGGgG...",
    "....gGGgGgGg....",
    ".....GgggGg.....",
    "......g.g.......",
    ".......g........",
]
FLOWER = ["." * 16] * 1 + [
    ".....W....L.....",
    "....WYW..LYL....",
    ".....W.G..L.....",
    "....GGGggGGG.W..",
    "...GgGGGgGGgWYW.",
    "..GGGgGGGGgGGW..",
    "...gGGGgGGGgG...",
    "....gGGgGgGg....",
    ".....GgggGg.....",
    "......g.g.......",
    ".......g........",
]
RIPE = ["." * 16] * 4 + [
    "....YGG.gYGY....",
    "...GYgGYgGYgY...",
    "..YGGgYGGYgGGY..",
    "...gYGGgGYGgY...",
    "....gYGgGgYg....",
    ".....MgggMg.....",
    "......M.M.......",
    "..OO...M....OO..",
]
fr = [frame(None), frame(SPROUT), frame(LEAFY), frame(FLOWER), frame(RIPE)]
r = fr[4]
for x, y in ((2, 11), (3, 11), (12, 11), (13, 11), (2, 12), (13, 12)):     # potatoes peeking out of the mound
    r[y + 1, x] = C['O'] if (x + y) % 2 else C['Y']
meal = np.zeros((16, 16, 4), np.uint8)
for x, y in ((3, 13), (6, 12), (9, 13), (11, 12), (13, 14), (5, 14), (8, 14), (10, 11)):
    meal[y, x] = C['W'] if (x + y) % 2 else C['S']
fr.append(meal)
Image.fromarray(np.concatenate(fr, 1), 'RGBA').save(os.path.join(PNG, 'potato.png'))

Image.fromarray(grid([
    "..KKKKK...",
    ".KOYOOOK..",
    "KOOOOMOOK.",
    "KOMOOOOYK.",
    "KOOOYOOOK.",
    ".KOOOMOK..",
    "..KKKKK...",
]), 'RGBA').save(os.path.join(PNG, 'i_potato.png'))
Image.fromarray(grid([
    "..KKKKK...",
    ".KMOWWMK..",
    "KMOWYWOMK.",
    "KMOOWOOMK.",
    "KMMOOOMMK.",
    ".KMMMMMK..",
    "..KKKKK...",
]), 'RGBA').save(os.path.join(PNG, 'i_baked.png'))
print('potato.png (6 frames 16x16), i_potato.png, i_baked.png')
