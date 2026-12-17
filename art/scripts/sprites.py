"""Small RGBA sprites (player, hole, sled) in the shared 16-colour palette."""
from PIL import Image
from pix import P

LEG = {'K': 'K', 'h': 'R', 'H': 'M', 'w': 'W', 'W': 'S', 's': 'O', 'Y': 'Y', 'j': 'B2', 'J': 'B1',
       'P': 'B1', 'b': 'K', 'g': 'M', 'S': 'S', 'I': 'I', 'q': 'Q2', 'Q': 'Q1', 'r': 'R', 'm': 'M', 'k': 'K', 'B': 'B2'}

PLAYER_DOWN = [
    ".....ww.....",
    "....KhhK....",
    "...KhhhhK...",
    "..KhhhhhhK..",
    "..KHHHHHHK..",
    "..KsKssKsK..",
    "..KssssssK..",
    "..KYYYYYYK..",
    ".KjjjjjjjjK.",
    "KjjjjjjjjjjK",
    "KsjjjjjjjjsK",
    ".KjjjjjjjjK.",
    ".KJJJJJJJJK.",
    "..KPPKKPPK..",
    "..KPPK.KPPK.",
    "..KPPK.KPPK.",
    "..KbbK.KbbK.",
    "...KK...KK..",
]
PLAYER_UP = [
    ".....ww.....",
    "....KhhK....",
    "...KhhhhK...",
    "..KhhhhhhK..",
    "..KhhhhhhK..",
    "..KHHHHHHK..",
    "..KssssssK..",
    "..KYYYYYYK..",
    ".KjjjjjjjjK.",
    "KjjjjJjjjjjK",
    "KsjjjJjjjjsK",
    ".KjjjJjjjjK.",
    ".KJJJJJJJJK.",
    "..KPPKKPPK..",
    ".KPPK.KPPK..",
    ".KPPK.KPPK..",
    ".KbbK.KbbK..",
    "..KK...KK...",
]
PLAYER_LEFT = [
    "......ww....",
    ".....KhhK...",
    "....KhhhhK..",
    "...KhhhhhhK.",
    "...KHHHHHHK.",
    "..KsKssssHK.",
    "...KsssssK..",
    "...KYYYYYYK.",
    "...KjjjjjjK.",
    "..KjjjjjjjjK",
    "..KsjjjjjjjK",
    "...KjjjjjjK.",
    "...KJJJJJJK.",
    "...KPPPPPK..",
    "...KPPKPPK..",
    "..KPPK.KPPK.",
    "..KbbK.KbbK.",
    "...KK...KK..",
]
HOLE = [
    "...SSSSSS...",
    ".SSIqqqqISS.",
    "SSqqQQQQqqSS",
    "SIqQQqqQQqIS",
    "SSqqqqqqqqSS",
    ".SSIqqqqISS.",
    "...SSSSSS...",
]
SLED = [
    "...KKKKKK.....",
    "..KrrrrrrK....",
    ".KrrrrrrrrK...",
    ".KrrHHHHrrK...",
    "mmKrrrrrrKmmmm",
    "mmmKKKKKKmmmmm",
    ".IIIIIIIIIIII.",
]


def to_img(rows, flip=False):
    w = max(len(r) for r in rows)
    im = Image.new('RGBA', (w, len(rows)), (0, 0, 0, 0))
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch == '.':
                continue
            c = P[LEG[ch]]
            im.putpixel((w - 1 - x if flip else x, y), (int(c[0]), int(c[1]), int(c[2]), 255))
    return im


def stamp(cv, x0, y0, rows, flip=False):
    w = max(len(r) for r in rows)
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch != '.':
                cv.put(x0 + (w - 1 - x if flip else x), y0 + y, LEG[ch])


if __name__ == '__main__':
    import os
    os.makedirs('out', exist_ok=True)
    to_img(PLAYER_DOWN).save('out/player_down.png')
    to_img(PLAYER_UP).save('out/player_up.png')
    to_img(PLAYER_LEFT).save('out/player_left.png')
    to_img(PLAYER_LEFT, flip=True).save('out/player_right.png')
    to_img(HOLE).save('out/hole.png')
    print('sprites ok')
