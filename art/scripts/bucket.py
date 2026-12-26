#!/usr/bin/env python3
"""Wooden water bucket (Silver, Dec 20: made of spruce at the workbench): a little pail of
staves with two iron hoops and a bail handle, 9x11. bucket.png is full (water under the rim),
bucket_e.png the same pail empty. bucket_s.png and bucket_se.png are the same two smaller, 7x8, for the
sled and the ice hole (Silver, Dec 26: too big on the sled). Writes all four into art/png/."""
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
SMALL = [".kkkkk.",
         "k.....k",
         "dyyyyyd",
         "dqisiqd",
         "dwywwmd",
         "dkkkkkd",
         "dwywwmd",
         ".dmmmd."]
SMALL_E = [r if y != 3 else "deeeeed" for y, r in enumerate(SMALL)]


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
save(SMALL, 'bucket_s.png')
save(SMALL_E, 'bucket_se.png')
