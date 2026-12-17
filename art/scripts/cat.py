#!/usr/bin/env python3
"""The forest cat (Silver, Dec 18): offer it fish and it moves into the bunker.
Writes art/png/cat_sit.png (2 frames, tail flick) and art/png/cat_sleep.png (2 frames, breathing).
Grey tabby, facing right; anchors: bottom row, middle."""
import os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
C = {'K': (0x1a, 0x1c, 0x2c, 255), 'D': (0x4a, 0x4e, 0x5e, 255), 'G': (0x7a, 0x80, 0x90, 255),
     'L': (0xb4, 0xba, 0xc4, 255), 'Y': (0xf2, 0xc4, 0x6a, 255), 'P': (0xe8, 0x9a, 0xa0, 255), '.': (0, 0, 0, 0)}
SIT = [[
    "..........K..K..",
    ".........KGKKGK.",
    ".........KGGGGK.",
    ".........KYGKYGK",
    ".........KGLPLGK",
    "..........KLLLK.",
    ".........KGDGGK.",
    "........KGDGDLK.",
    "........KDGDGLK.",
    "KK......KGDGDLK.",
    "KGK....KGGDGDGK.",
    ".KGK...KDGDGDGK.",
    "..KGKKKKGGGGGGK.",
    "...KDDDKLKKKLKK.",
], [
    "..........K..K..",
    ".........KGKKGK.",
    ".........KGGGGK.",
    ".........KYGKYGK",
    ".........KGLPLGK",
    "..........KLLLK.",
    ".........KGDGGK.",
    "........KGDGDLK.",
    "........KDGDGLK.",
    "........KGDGDLK.",
    ".......KGGDGDGK.",
    "KKK....KDGDGDGK.",
    "KGGKKKKKGGGGGGK.",
    ".KKDDDDKLKKKLKK.",
]]
SLEEP = [[
    "................",
    "..........K..K..",
    "....KKKKKKGKKGK.",
    "..KKGDGDGKGGGGGK",
    ".KGDGDGDGGKGKGGK",
    "KGDGDGDGDGGLPLK.",
    "KDDDDDDDDDDKKK..",
    ".KKKKKKKKKKK....",
], [
    "................",
    "................",
    "..........K..K..",
    "...KKKKKKKGKKGK.",
    ".KKGDGDGDKGKGGGK",
    "KGDGDGDGDGGLPLGK",
    "KDDDDDDDDDDKKKK.",
    ".KKKKKKKKKKK....",
]]
def strip(frames, name):
    h, w = len(frames[0]), len(frames[0][0])
    im = Image.new('RGBA', (w * len(frames), h))
    for i, fr in enumerate(frames):
        assert len(fr) == h and all(len(r) == w for r in fr), name
        for y, r in enumerate(fr):
            for x, ch in enumerate(r):
                im.putpixel((i * w + x, y), C[ch])
    im.save(os.path.join(HERE, '..', 'png', name))
    print(name, im.size)
strip(SIT, 'cat_sit.png')
strip(SLEEP, 'cat_sleep.png')
