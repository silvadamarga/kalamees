#!/usr/bin/env python3
"""Water bucket (Silver, Dec 20: haul water from the ice hole to the bunker): a little wooden
pail with two iron hoops and a bail handle, 9x11. bucket.png is full (water showing under
the rim), bucket_e.png the same pail empty. Writes art/png/bucket.png and bucket_e.png."""
import os
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
P = {'k': '#0b1020',                                          # iron hoops and handle
     'd': '#4a2f22', 'm': '#7a4a2a', 'w': '#a8683a', 'y': '#c79a62',   # wood: dark .. light
     'q': '#2b6e7e', 'i': '#7d9ac4', 's': '#c3d4ea', 'e': '#174554'}   # water; e = dark inside
FULL = ["..kkkkk..",
        ".k.....k.",
        "k.......k",
        "dyyyyyyyd",
        "dqiisiiqd",
        "dwwywwwmd",
        "dkkkkkkkd",
        "dwyywwwmd",
        "dwwywwwmd",
        "dkkkkkkkd",
        ".dmmmmmd."]
EMPTY = [r if y != 4 else "deeeeeeed" for y, r in enumerate(FULL)]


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
