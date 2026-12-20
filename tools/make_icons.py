#!/usr/bin/env python3
"""Make the home-screen icons (web/icon-192.png, web/icon-512.png) from the game's own
pixel art: night sky with stars, a spruce, the angler jigging at an ice hole.
Drawn on a 64x64 grid and scaled up with hard pixels. The angler and the hole stay inside
the middle 80% so Android's round mask (purpose "maskable") never cuts them."""
import json, os, random
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
png = lambda n: Image.open(os.path.join(here, '..', 'art', 'png', n)).convert('RGBA')
N = 64
im = Image.new('RGBA', (N, N))
top, bot = (12, 16, 38), (44, 62, 112)                      # night sky
for y in range(N):
    t = y / 44
    c = tuple(round(a + (b - a) * min(t, 1)) for a, b in zip(top, bot)) + (255,)
    for x in range(N): im.putpixel((x, y), c)
rnd = random.Random(7)
for _ in range(22):                                          # stars
    x, y = rnd.randrange(N), rnd.randrange(30)
    im.putpixel((x, y), (255, 244, 214, 255) if rnd.random() < .4 else (150, 164, 210, 255))
im.putpixel((50, 9), (255, 255, 255, 255))
for d in ((1, 0), (-1, 0), (0, 1), (0, -1)): im.putpixel((50 + d[0], 9 + d[1]), (190, 200, 240, 255))
ICE = 38
for y in range(ICE, N):                                      # snow on the ice
    for x in range(N):
        im.putpixel((x, y), (226, 236, 248, 255) if y < ICE + 2 else ((196, 214, 236, 255) if (x + y) % 7 else (176, 198, 228, 255)))
tree = png('tree_spruce.png')
im.alpha_composite(tree, (-12, ICE - tree.height + 2))
from PIL import ImageDraw
dr = ImageDraw.Draw(im)                                      # the ice hole, seen from the side-top
dr.ellipse((39, ICE + 6, 55, ICE + 12), fill=(150, 176, 214, 255))
dr.ellipse((41, ICE + 7, 53, ICE + 11), fill=(16, 52, 70, 255))
dr.line((44, ICE + 8, 50, ICE + 8), fill=(40, 96, 116, 255))
fish = png('i_pr.png')                                       # today's catch on the snow
im.alpha_composite(fish, (6, ICE + 3))
atlas = png('anim_atlas.png'); a = json.load(open(os.path.join(here, '..', 'art', 'png', 'anim_atlas.json')))['anims']['jig']
man = atlas.crop((0, a['y'], a['w'], a['y'] + a['h']))
im.alpha_composite(man, (34 - a["anchor"][0], ICE + 9 - a["anchor"][1]))
snow = lambda x, y: (196, 214, 236, 255) if (x + y) % 7 else (176, 198, 228, 255)
for y in range(ICE + 12, N):                                 # the fishing line ends in the hole
    for x in range(42, 52): im.putpixel((x, y), snow(x, y))
for size in (192, 512):
    im.convert('RGB').resize((size, size), Image.NEAREST).save(os.path.join(here, '..', 'web', 'icon-%d.png' % size), optimize=True)
