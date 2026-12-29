#!/usr/bin/env python3
"""people/sleep.png: the angler asleep in the bunker bed, 4 breathing frames in a strip.
The head comes from idle frame 0 of people/idle.png, turned to lie on the pillow
(eye closed); the body is a quilt in the bed's red check that rises and falls.
sleep_part.png is his hat, so it has the colour the player picked (Silver, Dec 29).
Run: python3 art/sleep.py   (export.py picks the strip up as SPR_a_sleep)"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, 'png', 'people')
FW, FH, N = 40, 20, 4
K, O, M, R, W, S = [np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)] + [255], np.uint8) for h in
                    ('0b1020', 'eba06a', '4a2f22', 'd9573a', 'f4f8fd', 'c3d4ea')]

idle = np.array(Image.open(os.path.join(PNG, 'idle.png')).convert('RGBA'))[:48, :48]
idle[20, 19:22] = idle[20, 18]        # wipe the open eye (skin colour from beside it)
idle[21, 19:21] = K                   # ...and draw a closed lid just under it
head = np.rot90(idle[12:24, 11:28], 1)  # turn 90 deg: hat to the left, face up
hat = np.rot90(np.array(Image.open(os.path.join(PNG, 'idle_part.png')))[12:24, 11:28] == 1, 1)
hh, hw = head.shape[:2]

out = np.zeros((FH, FW * N, 4), np.uint8)
part = np.zeros((FH, FW * N), np.uint8)
for f in range(N):
    fr = np.zeros((FH, FW, 4), np.uint8)
    base = FH - 1                      # bottom row = mattress top
    lift = (0, 1, 2, 1)[f]            # breathing
    # head: bottom of the rotated head rests on the pillow
    y0 = base - hh + 2
    for y in range(hh):
        for x in range(hw):
            if head[y, x, 3] and 0 <= y0 + y < FH:
                fr[y0 + y, x] = head[y, x]
                part[y0 + y, f * FW + x] = hat[y, x]
    # quilt from the shoulders to the feet: a mound, chest highest
    q0 = hw - 1
    for x in range(q0, FW):
        t = (x - q0) / (FW - 1 - q0)
        top = base - int(round(8 - 3 * t + (lift if t < 0.5 else 0) - (2 if t > 0.9 else 0)))
        for y in range(top, base + 1):
            if y == top or x == FW - 1:
                fr[y, x] = K
            elif x < q0 + 3:
                fr[y, x] = W if y > top + 1 else S   # turned-down sheet at the neck
            else:
                fr[y, x] = R if ((x // 3) + (y // 3)) % 2 == 0 else M
    out[:, f * FW:(f + 1) * FW] = fr
    part[:, f * FW + q0:(f + 1) * FW] = 0      # the quilt lies over it
Image.fromarray(out).save(os.path.join(PNG, 'sleep.png'))
Image.fromarray(part).save(os.path.join(PNG, 'sleep_part.png'))
print('sleep.png', out.shape[1], 'x', out.shape[0])
