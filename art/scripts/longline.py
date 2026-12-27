#!/usr/bin/env python3
"""longline.png, 1 of 56 x 34: the longline under the lake's ice (Dec 27), a cord and five hooks with bait. Only the wiki shows
it; the game draws its own as wide as its holes are apart (draw_long). Run: python3 art/scripts/longline.py"""
import math, os
from PIL import Image
PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
CORD, SNOOD, BACK, BELLY, FIN, EYE = ((0xeb, 0xa0, 0x6a, 255), (0x7d, 0x9a, 0xc4, 255), (0x7d, 0x9a, 0xc4, 255), (0xf4, 0xf8, 0xfd, 255),
                                      (0xd9, 0x57, 0x3a, 255), (0x0b, 0x10, 0x20, 255))
im = Image.new('RGBA', (56, 34))
sag = lambda x: round(3 * math.sin(x / 55 * math.pi))
for x in range(56):
    im.putpixel((x, sag(x)), CORD)
FISH = ['F..BBBB..', 'FFBBBBBE.', 'F.WWWWWW.', '...R.R...']
COL = {'B': BACK, 'W': BELLY, 'F': FIN, 'R': FIN, 'E': EYE}
for k in range(5):
    x, end = 6 + 11 * k, (28, 14, 28, 14, 28)[k]
    for y in range(sag(x) + 1, end):
        im.putpixel((x, y), SNOOD)
    for j, row in enumerate(FISH):
        for i, c in enumerate(row):
            if c != '.':
                im.putpixel((x - 5 + i, end + j), COL[c])
im.save(os.path.join(PNG, 'longline.png'))
