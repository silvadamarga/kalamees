#!/usr/bin/env python3
"""Make the home-screen icons (web/icon-192.png, web/icon-512.png): the red console
with a perch on its dark screen. Content stays inside the middle 80% so Android's
round/squircle mask (purpose "maskable") doesn't cut it."""
from PIL import Image
import os
here = os.path.dirname(os.path.abspath(__file__))
fish = Image.open(os.path.join(here, '..', 'art', 'png', 'i_pr.png')).convert('RGBA')
for size in (192, 512):
    u = size // 48                                   # one "pixel" of the icon grid
    im = Image.new('RGBA', (size, size), (195, 20, 45, 255))
    scr = Image.new('RGBA', (30 * u, 22 * u), (226, 192, 99, 255))
    scr.paste((13, 13, 15, 255), (u, u, 29 * u, 21 * u))
    f = fish.resize((22 * u, 14 * u), Image.NEAREST)
    scr.alpha_composite(f, (4 * u, 4 * u))
    im.alpha_composite(scr, ((size - 30 * u) // 2, (size - 22 * u) // 2))
    im.convert('RGB').quantize(16).save(os.path.join(here, '..', 'web', 'icon-%d.png' % size), optimize=True)
