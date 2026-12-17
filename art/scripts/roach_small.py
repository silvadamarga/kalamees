#!/usr/bin/env python3
"""A smaller roach (Silver, Dec 18: "smaller roaches"). 16x10 cells, 6 frames of tail wag, same
colours as the picked idea fish_roach. Writes art/ideas/fish_roach_small.png + .json; chosen.json
picks it for the roach slot."""
import json, os
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
IDEAS = os.path.join(HERE, '..', 'ideas')
C = {'K': (11, 16, 32), 'D': (29, 42, 79), 'B': (59, 79, 128), 'S': (195, 212, 234), 'W': (244, 248, 253),
     'L': (138, 136, 180), 'R': (217, 87, 58), 'E': (217, 87, 58), '.': None}
BODY = [
    "......KRK.......",
    "....KKDBBKK.....",
    "...KDBBBBBBKK...",
    "..KBSSSSSSSBBK..",
    "..KSSSSSSSSSEKK.",
    "..KSWWWWWWWWSSK.",
    "...KWWWWWWWWWK..",
    "....KKRKWWKKK...",
    "......K..K......",
    "................",
]
TAILS = [  # columns 0..2, rows 2..7: a forked tail that opens and closes
    ["RK.", "RRK", ".RK", ".RK", "RRK", "RK."],
    [".K.", "RRK", ".RK", ".RK", "RRK", ".K."],
    ["...", ".RK", "RRK", "RRK", ".RK", "..."],
    [".K.", "RRK", ".RK", ".RK", "RRK", ".K."],
    ["RK.", "RRK", ".RK", ".RK", "RRK", "RK."],
    ["RRK", ".RK", ".RK", ".RK", ".RK", "RRK"],
]
FW, FH, N = 16, 10, 6
im = Image.new('RGBA', (FW * N, FH), (0, 0, 0, 0))
for f in range(N):
    rows = [list(r) for r in BODY]
    for i, t in enumerate(TAILS[f]):
        for x, ch in enumerate(t):
            if ch != '.': rows[2 + i][x] = ch
    if f % 3 == 1: rows[7][6], rows[8][6] = 'K', '.'           # the belly fin paddles
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if C[ch]: im.putpixel((f * FW + x, y), C[ch] + (255,))
im.save(os.path.join(IDEAS, 'fish_roach_small.png'))
meta = {"id": "fish_roach_small", "slot": "roach", "title": "Roach, small (särg)",
        "note": "Smaller roach (Silver: smaller roaches): silver with red fins and a red eye.",
        "bg": "water", "in_game": True, "w": FW * N, "h": FH,
        "anims": {"roach_swim": {"y": 0, "w": FW, "h": FH, "n": N, "ms": 110, "loop": True, "anchor": [8, 5]}}}
json.dump(meta, open(os.path.join(IDEAS, 'fish_roach_small.json'), 'w'), indent=1)
ch = json.load(open(os.path.join(IDEAS, 'chosen.json')))
ch['roach'] = 'fish_roach_small'
json.dump(ch, open(os.path.join(IDEAS, 'chosen.json'), 'w'), indent=1)
print('fish_roach_small.png', im.size)
