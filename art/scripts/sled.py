"""sled4_l.png and sled4_r.png, the sled with all its upgrades (Silver, Dec 30: "make a little visible change for the max upgraded sled", yes to a mock):
dark iron runners that curl up in front, two iron bands round the deck. Same size and deck as sled_l.png, so what lies on it stays where it is. HD: sled4 in art/hd/things.py."""
import os

from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
COL = {'A': (125, 154, 196), 'K': (11, 16, 32), 'W': (74, 47, 34), 'D': (29, 42, 79), 'S': (59, 79, 128)}
ROWS = ['..................',
        '..A...............',
        '...A..............',
        '....A.............',
        'D.KAAWWWWWWWWAAK..',
        'DKWAAWWWWWWWWAAWK.',
        'DD..............DD',
        '.SSSAASSSSSSSSSSS.']
im = Image.new('RGBA', (18, 8))
for y, r in enumerate(ROWS):
    for x, c in enumerate(r):
        if c != '.':
            im.putpixel((x, y), COL[c] + (255,))
im.save(os.path.join(PNG, 'sled4_l.png'))
im.transpose(Image.FLIP_LEFT_RIGHT).save(os.path.join(PNG, 'sled4_r.png'))
