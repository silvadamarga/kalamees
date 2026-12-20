#!/usr/bin/env python3
"""Make the home-screen icons (web/icon-192.png, web/icon-512.png) from the game's own
pixel art. Silver (Dec 20): minimal, only the angler jigging at an ice hole under a plain
night sky. Drawn on a 40x40 grid and scaled up with hard pixels; everything sits inside the
middle 80% so Android's round mask (purpose "maskable") never cuts it."""
import json, os
from PIL import Image, ImageDraw
here = os.path.dirname(os.path.abspath(__file__))
art = os.path.join(here, '..', 'art', 'png')
SKY, SNOW, RIM, HOLE = (18, 24, 52, 255), (214, 226, 242, 255), (150, 176, 214, 255), (12, 30, 48, 255)
N, ICE = 40, 26
im = Image.new('RGBA', (N, N), SKY)
dr = ImageDraw.Draw(im)
dr.rectangle((0, ICE, N, N), fill=SNOW)
atlas = Image.open(os.path.join(art, 'anim_atlas.png')).convert('RGBA')
a = json.load(open(os.path.join(art, 'anim_atlas.json')))['anims']['jig']
man = atlas.crop((0, a['y'], a['w'], a['y'] + a['h']))       # first frame of the jig
im.alpha_composite(man, (-4, ICE + 3 - a['anchor'][1]))
for x in range(26, N):                                       # the line stops at the hole
    for y in range(ICE + 6, N):
        if im.getpixel((x, y)) != SNOW: dr.point((x, y), fill=SNOW)
dr.ellipse((24, ICE + 4, 33, ICE + 8), fill=RIM)
dr.ellipse((25, ICE + 5, 32, ICE + 7), fill=HOLE)
for size in (192, 512):
    im.convert('RGB').resize((size, size), Image.NEAREST).save(os.path.join(here, '..', 'web', 'icon-%d.png' % size), optimize=True)
