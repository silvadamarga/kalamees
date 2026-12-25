#!/usr/bin/env python3
"""The bunker's hatch (Silver, Dec 25): a curb of round logs with a plank lid hinged at its back.

png/hatch.png  6 frames of 25x28 for the game (draw_hatch in game.c): 0 from outside, the lid standing up behind the curb with
               its battens and ring towards you; the rest cut open as the bunker is: 1 open, 2-4 on its way, 5 shut. Picture x 444..468, rows 28..55.
It also takes the old hatch (a pole and a painted frame) out of world_v7 and world_v8 and carries the ladder's
shaft up to the curb; running it twice changes nothing.
Run: python3 art/scripts/hatch.py
"""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
C = {'K': '0b1020', 'D': '3c271f', 'M': '4a2f22', 'm': '66301b', 'p': '774227', 'P': '85492a', 'b': 'a85f30', 'B': 'c79a62',
     'Y': 'f2c46a', 'i': '4a4e5e', 'I': '9696a6', 'W': 'f4f8fd', 'S': 'c3d4ea'}
W, H, N = 25, 28, 6
RGBA = {k: [int(v[i:i + 2], 16) for i in (0, 2, 4)] + [255] for k, v in C.items()}

LID = ["DbbbbDbbbbDbbbbDbbbbbDb",       # the lid's underside, 23 px: planks, two battens and a brace, the ring in the middle
       "DPPpPDPpPPDPPpPDpPPpPDP",
       "BBBBBBBBBBBBBBBBBBBBBBB",
       "bIbbbbbbbbbbbbbbbbbbbIb",
       "MMMMMMMMMMMMMMMMMMMMMMM",
       "DPpPPDPPpPDpPPPDPPbBBMP",
       "DpPPPDPPPiiiPPPbBBMMpDP",
       "DPPpPDPpiIIIipBBMMPpPDp",
       "DPpPPDPPiDpDiBMMPPPpPDP",
       "DpPPPDPbBiiiMMpDPpPPPDP",
       "DPPpbBBBMMPPpPPDpPPpPDp",
       "BBBBBBBBBBBBBBBBBBBBBBB",
       "bIbbbbbbbbbbbbbbbbbbbIb",
       "MMMMMMMMMMMMMMMMMMMMMMM",
       "DmmmmDmmmmDmmmmDmmmmmDm"]
SHUT = ["BBBiIBBBBBBBBBBBBBBBIiBBB",
        "PpPiIPPpPPPPpPPPpPPPIiPpP",
        "DDDiiDDDDDDDDDDDDDDDiiDDD"]            # from the side: its edge with two iron straps. The game lays the snow on it
LOG = ["DMbMD", "MbBbM", "bBYBb", "MbBbM", "DMMMD"]   # the end of a curb log
FRONT = ["DMbMDbbbbbbbbbbbbbbbDMbMD",     # the curb's front while you are out: you walk past it, not over a hole
         "MbBbMPPpPPPPpPPPPPpPMbBbM",
         "bBYBbPpPPPpPPPPpPPPPbBYBb",
         "MbBbMmmmmmmmmmmmmmmmMbBbM",
         "DMMMDbbbbbbbbbbbbbbbDMMMD",
         "MbBbMPPPPpPPPPPpPPpPMbBbM",
         "bBYBbmmmmmmmmmmmmmmmbBYBb",
         "WSWWSWWWWSWWWSWWWWSWWWSWW",     # snow at its foot, as the ground beside it
         "SSSSSSSSSSSSSSSSSSSSSSSSS",
         "SSSSSSSSSSSSSSSSSSSSSSSSS"]


def put(im, x, y, rows):
    for j, r in enumerate(rows):
        for i, ch in enumerate(r):
            if ch != '.':
                im[y + j, x + i] = RGBA[ch]


for name in ('world_v7.png', 'world_v8.png'):
    p = os.path.join(PNG, name)
    im = Image.open(p)
    a = np.array(im)
    for x in range(468, 462, -1):                  # the old pole: dark woods and the snowbank as right of it
        a[45:56, x] = a[45:56, x + 6]
    night = a[36, 463].copy()
    a[36:45, 463:470] = night
    a[45, 463:470, :3] = RGBA['W'][:3]
    a[46:54, 449:464] = a[58:66, 449:464]          # the shaft with its rails and rungs, up to the curb's top
    for y in range(46, 56):                        # snow behind the log ends
        for x in (*range(444, 449), *range(464, 469)):
            a[y, x, :3] = RGBA['S' if (x + y) % 2 else 'W'][:3] if y < 50 else RGBA['S'][:3]
    Image.fromarray(a, im.mode).save(p)
assert {len(r) for r in LID} == {23} and {len(r) for r in SHUT} == {W}
shaft = np.array(Image.open(os.path.join(PNG, 'world_v8.png')).convert('RGBA'))[46:56, 449:464]
out = np.zeros((H, W * N, 4), np.uint8)
for f, tall in enumerate((15, 15, 12, 8, 4, 0)):
    im = np.zeros((H, W, 4), np.uint8)
    im[18:28, 5:20] = shaft                        # over the snowfall's haze, which stops at the ground
    for x in (0, 20):
        for y in (18, 23):
            put(im, x, y, LOG)
    if not f:
        put(im, 0, 18, FRONT)
    if tall:                                       # leaning towards you it looks shorter; its bottom stays at the hinge
        put(im, 1, 18 - tall, [LID[(2 * j + 1) * len(LID) // (2 * tall)] for j in range(tall)])
        put(im, 1, 17 - tall, ['BBBBBBBBBBBBBBBBBBBBBBB'])       # its edge
    else:
        put(im, 0, 15, SHUT)
    out[:, f * W:(f + 1) * W] = im
Image.fromarray(out, 'RGBA').save(os.path.join(PNG, 'hatch.png'))

print('hatch.png, world_v7.png, world_v8.png')
