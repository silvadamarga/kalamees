#!/usr/bin/env python3
"""Tin water bucket (Silver, Dec 20: "tee plekist pang"): a galvanised pail with rolled rim,
two pressed ribs and a wire bail, 9x11. bucket.png is full (water under the rim), bucket_e.png
the same pail empty, bucket_lie.png the empty pail lying on its side at home (11x8).
Writes art/png/bucket.png, bucket_e.png and bucket_lie.png."""
import os
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
P = {'k': '#0b1020', 'd': '#3b4f80', 'm': '#8a88b4', 'l': '#c3d4ea', 'w': '#f4f8fd',   # tin: dark .. shine
     'q': '#2b6e7e', 'i': '#7d9ac4', 'e': '#1d2a4f'}                                     # water; e = dark inside
FULL = ["..kkkkk..",
        ".k.....k.",
        "k.......k",
        "dlwwwwlld",
        "dqiwiiqqd",
        "dmlwlmmmd",
        "dddddddd.",
        ".mlwlmmd.",
        ".mlwlmmd.",
        ".ddddddd.",
        ".dmmmmmd."]
FULL[6] = ".ddddddd."
EMPTY = [r if y != 4 else "deeeeeeed" for y, r in enumerate(FULL)]
LIE = ["...........",
       "..dddddddd.",
       ".dmlwlmmmed",
       "dmlwwlmmmed",
       "dmlwlmmmmed",
       "dddddmmmmed",
       ".kdddddddd.",
       "..kkk......"]


def save(rows, name):
    im = Image.new('RGBA', (len(rows[0]), len(rows)), (0, 0, 0, 0))
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != '.':
                h = P[c]
                im.putpixel((x, y), (int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16), 255))
    im.save(os.path.join(PNG, name))


save(FULL, 'bucket.png')
save(EMPTY, 'bucket_e.png')
save(LIE, 'bucket_lie.png')
