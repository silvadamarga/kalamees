#!/usr/bin/env python3
"""Graphics ideas: other looks for the angler, fish, fire and so on, plus NPCs and new animations.

    python3 art/ideas.py            # writes art/ideas/<id>.png + <id>.json and art/ideas/index.json
    python3 art/ideas.py --sheet    # also writes art/ideas/sheet.png, every idea on one picture

Each idea is a small atlas in the same format as art/png/anim_atlas.json: one row of equal cells
per animation. An idea whose animations all exist in the game atlas with the same cell size can go
in the game: the dev dashboard's Graphics tab writes the choice to art/ideas/chosen.json
({slot: idea id}) and art/export.py swaps those animations in. Ideas with new animation names (NPCs,
new fish) are preview only until the game code draws them.

Angler and fish ideas come from art/scripts/anim.py itself, run with a LOOK (colours, head rows), so
every pose matches the game's. The other ideas are drawn in art/scripts/ideas_extra.py.
Extras (NPCs, burbot, roach) use the animation names in art/export.py OPTIONAL_ANIMS: the game draws
them only when an idea for them is picked, at any cell size, placed by the anchor.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from export import OPTIONAL_ANIMS  # noqa: E402
SCRIPTS = os.path.join(HERE, 'scripts')
PNG = os.path.join(HERE, 'png')
OUT = os.path.join(HERE, 'ideas')

ANGLER = ['idle', 'walk', 'chop', 'climb', 'drill', 'setline', 'pull', 'jig', 'jig_hook', 'hold', 'cook',
          'cook_burn', 'addlog', 'eat', 'shoot', 'sit', 'ski', 'soup', 'still', 'smoke_hang', 'run', 'dig', 'pet', 'bark', 'dip', 'sauna', 'forge']
PERCH = ['perch_swim', 'perch_hooked', 'perch_flop']
PIKE = ['pike_swim', 'pike_hooked', 'pike_flop']

# Slots, in the order the page lists them and export.py applies them (a later slot wins).
SLOTS = [
    ('player', 'Player', 'The angler: all 14 animations'),
    ('idle', 'Idle pose', 'Only the standing animation (applied after Player)'),
    ('perch', 'Perch', 'Swimming, hooked and landed'),
    ('pike', 'Pike', 'Swimming, hooked and landed'),
    ('fire', 'Stove fire', 'The fire in the stove'),
    ('smoke', 'Chimney smoke', 'Smoke from the bunker chimney'),
    ('bait', 'Bait', 'What hangs on the line'),
    # extras: off unless an idea is picked (art/export.py OPTIONAL_ANIMS, drawn by game.c when present)
    ('neighbour', 'NPC: neighbour', 'Sits on a bucket on the far ice and jigs'),
    ('fox', 'NPC: fox', 'Trots back and forth in the deep woods'),
    ('raven', 'NPC: raven', 'Hops about on the bunker roof'),
    ('burbot', 'Fish: burbot', 'Swims along the lake bottom (to look at, not caught)'),
    ('roach', 'Fish: roach', 'A small school in mid water (to look at, not caught)'),
]

_work = None


def workdir():
    """A temp folder laid out the way anim.py expects (out/ with the tree and log pictures)."""
    global _work
    if _work:
        return _work
    _work = tempfile.mkdtemp(prefix='kalamees-ideas-')
    for f in os.listdir(SCRIPTS):
        if f.endswith('.py'):
            shutil.copy(os.path.join(SCRIPTS, f), _work)
    os.makedirs(os.path.join(_work, 'out'))
    for k in ('spruce', 'birch', 'pine'):
        shutil.copy(os.path.join(PNG, 'tree_%s.png' % k), os.path.join(_work, 'out'))
    subprocess.run([sys.executable, 'icons.py'], cwd=_work, check=True, capture_output=True)   # out/i_log.png
    return _work


def load_anim(look=None):
    """Run anim.py with a LOOK and return its namespace (Cell, angler, fish_img, anims, ...)."""
    w = workdir()
    src = open(os.path.join(SCRIPTS, 'anim.py')).read()
    ns = {'LOOK': look or {}, '__name__': 'anim_for_ideas', '__file__': os.path.join(SCRIPTS, 'anim.py')}
    old = os.getcwd()
    os.chdir(w)
    try:
        exec(compile(src, os.path.join(SCRIPTS, 'anim.py'), 'exec'), ns)
    finally:
        os.chdir(old)
    return ns


def take(ns, names):
    """Animations from an anim.py namespace, as idea anims."""
    return {n: dict(ns['anims'][n]) for n in names}


def blink(head):
    """Blink rows for a right-facing head: the eye (K inside the face on row 7) becomes face."""
    rows = list(head)
    r = rows[7]
    for k in range(1, len(r) - 1):
        if r[k] == 'K' and r[k - 1] == 'o' and r[k + 1] == 'o':
            rows[7] = r[:k] + 'o' + r[k + 1:]
    return rows


# ------------------------------------------------------------------ angler looks
# A look's `parts` say which head-row letters are its hat (main colour first); `female` gives
# head rows for a woman angler (art/export.py draws all her animations with them). The game lets
# the player recolour the hat, coat and scarf: art/export.py finds those pixels (player_parts).
USHANKA_R = [
    "................",
    "....KKKKKK......",
    "...KLLSLLLK.....",
    "..KLLLLLLLLK....",
    ".KSSSSSSSSSSK...",
    ".KLSKKKKKKKSK...",
    ".KLLKooooooK....",
    ".KLLKoooKooK....",
    ".KLLKooooooooK..",
    ".KSLKooooooK....",
    "..KKKKooooK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]
USHANKA_BACK = [
    "................",
    "....KKKKKK......",
    "...KLLSLLLK.....",
    "..KLLLLLLLLK....",
    ".KSSSSSSSSSSK...",
    ".KLLLLLLLLLLK...",
    ".KLLKLLLLKLLK...",
    ".KLLKLLLLKLLK...",
    ".KSLKLLLLKLSK...",
    "..KKKLLLLKKK....",
    "...KLLLLLLK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]
# The female angler for this look (the character menu's WOMAN): same hat, a fringe (h),
# a braid with a tie (H), lashes and lips. Rows 13+ hang the braid over the coat.
USHANKA_F_R = [
    "................",
    "....KKKKKK......",
    "...KLLSLLLK.....",
    "..KLLLLLLLLK....",
    ".KSSSSSSSSSSK...",
    ".KLSKhhhhhhSK...",
    ".KLLKhhoooKoK...",
    ".KLLKhooKooK....",
    ".KLLKhoooooooK..",
    ".KSLKhoooooK....",
    ".KhhKKooRoK.....",
    "KhhKYYYYYYYK....",
    "KhhYYYYYYYYK....",
    "KhhK............",
    "KhhK............",
    "KHHK............",
    ".KhK............",
    ".KhhK...........",
    "..KK............",
]
USHANKA_F_BACK = [
    "................",
    "....KKKKKK......",
    "...KLLSLLLK.....",
    "..KLLLLLLLLK....",
    ".KSSSSSSSSSSK...",
    ".KLLLLLLLLLLK...",
    ".KLLKhhhhKLLK...",
    ".KLLKhhhhKLLK...",
    ".KSLKhhhhKLSK...",
    "..KKKhhhhKKK....",
    "...KKhhhhK......",
    ".KYYYKhhKYYK....",
    "KYYYYKhhKYYK....",
    ".....KhhK.......",
    ".....KHHK.......",
    ".....KhhK.......",
    "......KK........",
]
BEARD_R = [
    "......WW........",
    ".....WssW.......",
    "....KBBBBK......",
    "...KBBBBBBK.....",
    "..KBBBBBBBBK....",
    "..KmmmmmmmmK....",
    "..KooooooooK....",
    "..KoooooKooK....",
    "..KSooooooooK...",
    "..KSSSSSSSSK....",
    "..KSSWSSWSK.....",
    ".KYYYSSSSYYK....",
    "KYYYYYSSYYYK....",
]
BEARD_BACK = [
    "......WW........",
    ".....WssW.......",
    "....KBBBBK......",
    "...KBBBBBBK.....",
    "..KBBBBBBBBK....",
    "..KmmmmmmmmK....",
    "..KSSSSSSSSK....",
    ".KoSSSSSSSSoK...",
    "..KSSSSSSSSK....",
    "..KSSSSSSSSK....",
    "...KSSSSSSK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]
BEANIE_R = [
    "................",
    ".....KKKK.......",
    "....KBBBBK......",
    "...KBBBBBBK.....",
    "..KBBBBBBBBK....",
    "..KLLLLLLLLK....",
    "..KooooooooK....",
    "..KoooooKooK....",
    "..KMoooooooooK..",
    "..KMMoooooooK...",
    "..KMMMMoooK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]
BEANIE_BACK = [
    "................",
    ".....KKKK.......",
    "....KBBBBK......",
    "...KBBBBBBK.....",
    "..KBBBBBBBBK....",
    "..KLLLLLLLLK....",
    "..KMMMMMMMMK....",
    ".KoMMMMMMMMoK...",
    "..KMMMMMMMMK....",
    "..KMMMMMMMMK....",
    "...KMMMMMMK.....",
    ".KYYYYYYYYYK....",
    "KYYYYYYYYYYK....",
]


LOOKS = [
    dict(id='player_ushanka', title='Ushanka, green parka',
         note='Grey fur hat with ear flaps, green parka, red scarf.',
         look=dict(head_r=USHANKA_R, head_blink=blink(USHANKA_R), head_back=USHANKA_BACK,
                   hl={'L': 'L', 'S': 'S', 'Y': 'R'}, coat='G1', coat_d='G2', scarf='R', scarf_end='Y'),
         parts=dict(hat=['hl:L', 'hl:S']),
         female=dict(head_r=USHANKA_F_R, head_back=USHANKA_F_BACK, hl={'h': 'M', 'H': 'O'})),
    dict(id='player_beard', title='Old fisherman',
         note='Grey beard, blue knit cap, red-brown work jacket.',
         look=dict(head_r=BEARD_R, head_blink=blink(BEARD_R), head_back=BEARD_BACK,
                   hl={'B': 'B1', 'm': 'B2', 'S': 'S', 'Y': 'Y'}, coat='R', coat_d='M', mitt='B2'),
         parts=dict(hat=['hl:B', 'hl:m'])),
    dict(id='player_floatsuit', title='Float suit',
         note='Yellow flotation suit, black beanie, brown hair. Easy to spot on the ice.',
         look=dict(head_r=BEANIE_R, head_blink=blink(BEANIE_R), head_back=BEANIE_BACK,
                   hl={'B': 'B2', 'L': 'L', 'M': 'M', 'Y': 'I'}, coat='Y', coat_d='O', legs='B2', mitt='B2',
                   scarf='I', scarf_end='B1'),
         parts=dict(hat=['hl:B', 'hl:L'])),
]

FISH = [
    dict(id='perch_bold', slot='perch', title='Perch: bold bands', names=PERCH,
         note='Five dark bands instead of three, pale belly.',
         look={'perch': dict(stripes=(.22, .34, .46, .58, .7), belly='S')}),
    dict(id='perch_golden', slot='perch', title='Perch: golden',
         names=PERCH, note='Lake-shallows colours: golden sides, green bands, red eye.',
         look={'perch': dict(back='G1', side='Y', belly='W', mark='G2', eye='R')}),
    dict(id='pike_dark', slot='pike', title='Pike: dark, red fins', names=PIKE,
         note='Dark green body with light spots and red-brown fins.',
         look={'pike': dict(back='G2', side='G2', mark='G1', fin='R', spots=5)}),
    dict(id='pike_silver', slot='pike', title='Pike: silver', names=PIKE,
         note='Cold blue-silver pike with white spots, for the far ice.',
         look={'pike': dict(back='B1', side='I', mark='S', belly='W', fin='L', spots=5)}),
]


# ------------------------------------------------------------------ writing
def cells_of(a):
    return [np.asarray(c.a if hasattr(c, 'a') else c, np.uint8) for c in a['cells']]


def write(idea, base):
    """Pack one idea into art/ideas/<id>.png + .json. Returns its index entry."""
    meta, rows, y, wmax = {}, [], 0, 1
    for name, a in idea['anims'].items():
        cells = cells_of(a)
        h, w = cells[0].shape[:2]
        if any(c.shape[:2] != (h, w) for c in cells):
            sys.exit('%s/%s: frames differ in size' % (idea['id'], name))
        meta[name] = dict(y=y, w=w, h=h, n=len(cells), ms=a['ms'], loop=bool(a.get('loop', True)),
                          anchor=list(a.get('anchor') or [0, 0]))
        rows.append(cells)
        y += h + 1
        wmax = max(wmax, w * len(cells))
    atlas = np.zeros((y, wmax, 4), np.uint8)
    for (name, m), cells in zip(meta.items(), rows):
        for i, c in enumerate(cells):
            atlas[m['y']:m['y'] + m['h'], i * m['w']:(i + 1) * m['w']] = c
    in_game = all(n in OPTIONAL_ANIMS or (n in base and (base[n]['w'], base[n]['h']) == (m['w'], m['h']))
                  for n, m in meta.items())
    out = dict(id=idea['id'], slot=idea['slot'], title=idea['title'], note=idea.get('note', ''),
               bg=idea.get('bg') or default_bg(meta), in_game=in_game, w=wmax, h=y, anims=meta)
    Image.fromarray(atlas, 'RGBA').save(os.path.join(OUT, idea['id'] + '.png'))
    json.dump(out, open(os.path.join(OUT, idea['id'] + '.json'), 'w'), indent=1)
    return dict({k: out[k] for k in ('id', 'slot', 'title', 'note', 'bg', 'in_game')}, names=list(meta))


def default_bg(meta):
    names = list(meta)
    if any(n.endswith(('_swim', '_hooked')) or n == 'bait' for n in names):
        return 'water'
    if names and all(n in ('fire', 'fire_cold') for n in names):
        return 'bunker'
    return 'snow'


def sheet(entries):
    """Every idea on one picture (for a quick look outside the dashboard)."""
    from PIL import ImageDraw
    bgc = {'snow': (60, 74, 110), 'water': (23, 69, 84), 'bunker': (74, 47, 34)}
    blocks = []
    for e in entries:
        im = Image.open(os.path.join(OUT, e['id'] + '.png'))
        b = Image.new('RGB', (im.width, im.height + 12), bgc.get(e['bg'], (40, 40, 40)))
        ImageDraw.Draw(b).text((2, 1), '%s  [%s]%s' % (e['title'], e['slot'], '' if e['in_game'] else '  preview only'),
                               fill=(255, 255, 255))
        b.paste(im, (0, 12), im)
        blocks.append(b)
    W = max(b.width for b in blocks)
    H = sum(b.height + 4 for b in blocks)
    s = Image.new('RGB', (W, H), (12, 16, 24))
    y = 0
    for b in blocks:
        s.paste(b, (0, y))
        y += b.height + 4
    s = s.resize((W * 2, H * 2), Image.NEAREST)
    s.save(os.path.join(OUT, 'sheet.png'))
    return s.size


def main():
    os.makedirs(OUT, exist_ok=True)
    base = json.load(open(os.path.join(PNG, 'anim_atlas.json')))['anims']
    ideas = []
    for L in LOOKS:
        ns = load_anim(L['look'])
        ideas.append(dict(id=L['id'], slot='player', title=L['title'], note=L['note'], anims=take(ns, ANGLER)))
    for F in FISH:
        ns = load_anim(F['look'])
        ideas.append(dict(id=F['id'], slot=F['slot'], title=F['title'], note=F['note'], anims=take(ns, F['names'])))
    sys.path.insert(0, SCRIPTS)
    try:
        import ideas_extra
    except ImportError:
        ideas_extra = None
    if ideas_extra:
        ideas += ideas_extra.ideas(load_anim())
    slots = [s for s, _, _ in SLOTS]
    for i in ideas:
        if i['slot'] not in slots:
            sys.exit('%s: unknown slot %s' % (i['id'], i['slot']))
    entries = [write(i, base) for i in sorted(ideas, key=lambda i: slots.index(i['slot']))]
    keep = {e['id'] for e in entries}
    for f in os.listdir(OUT):                      # drop ideas that are no longer made
        stem, ext = os.path.splitext(f)
        if ext in ('.png', '.json') and stem not in keep and stem not in ('index', 'chosen', 'sheet'):
            os.remove(os.path.join(OUT, f))
    extra = {i['slot'] for i in ideas if any(n in OPTIONAL_ANIMS for n in i['anims'])}
    json.dump(dict(slots=[dict(id=s, title=t, help=h, extra=s in extra) for s, t, h in SLOTS], ideas=entries),
              open(os.path.join(OUT, 'index.json'), 'w'), indent=1)
    print('ideas: %d (%d can go in the game)' % (len(entries), sum(e['in_game'] for e in entries)))
    if '--sheet' in sys.argv:
        print('sheet', sheet(entries))
    shutil.rmtree(workdir(), ignore_errors=True)


if __name__ == '__main__':
    main()
