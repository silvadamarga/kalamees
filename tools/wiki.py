#!/usr/bin/env python3
"""Build the player's wiki: web/wiki.html (text) + the game's own numbers and pictures -> one page.

    python3 tools/wiki.py [out]        (default build/wiki.html; build_web.sh runs it)

The text is Estonian and lives in web/wiki.html. Whatever stands in {{...}} there is a Python
expression over what this script reads: every number of src/tune.h by its name (pike_wait_s), the
tables of src/game.c (TREE, ROOM, SHOP...) and the functions below. So the wiki follows the balance
by itself, and an unknown name stops the build."""
import base64
import html
import io
import json
import os
import re
import sys

from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
PNG = 'art/png/'
os.chdir(ROOT)
sys.path.insert(0, 'lang')
from et import ET  # noqa: E402

TUNE = {m[1]: int(m[2]) for m in re.finditer(r'^\s*X\((\w+),\s*(-?\d+),', open('src/tune.h').read(), re.M)}
GAME = re.sub(r'/\*.*?\*/', '', open('src/game.c').read(), flags=re.S)


def table(name):
    """The rows of `static ... name[...] = {{...}, ...};` in game.c: numbers, strings and enum names."""
    m = re.search(r'\b%s\[\w*\](?:\[\d\])? = \{(.*?)\};' % name, GAME, re.S)
    rows = re.findall(r'\{([^{}]*)\}', m[1])
    return [[int(v) if re.fullmatch(r'-?\d+u?', v) else v.strip('"')
             for v in re.findall(r'"[^"]*"|[\w-]+', r)] for r in rows]


def et(text):
    """The game's own Estonian word, in sentence case (its short FOREL is spelled out)."""
    return re.sub(r"\bforel\b", "forell", ET[text].capitalize(), flags=re.I).capitalize()


def dur(minutes):
    """90 -> 1 t 30 min"""
    h, m = divmod(round(minutes), 60)
    return ' '.join(p for p in (h and f'{h} t', m and f'{m} min') if p) or '0 min'


def cost(spruce=0, pine=0, birch=0, maple=0, bones=0):
    names = (spruce, 'kuusk', 'kuuske'), (pine, 'mänd', 'mändi'), (birch, 'kask', 'kaske'), \
            (maple, 'vaher', 'vahtrat'), (bones, 'luu', 'luud')
    return ', '.join(f'{n} {one if n == 1 else many}' for n, one, many in names if n)


def data(blob, mime):
    return f'data:{mime};base64,' + base64.b64encode(blob).decode()


def png(im):
    b = io.BytesIO()
    im.save(b, 'PNG', optimize=True)
    return data(b.getvalue(), 'image/png')


def sprite(im, box, scale=3):
    im = im.convert('RGBA').crop(box)
    im = im.crop(im.getbbox())
    return f'<img src="{png(im)}" width="{im.width * scale}" height="{im.height * scale}" alt="">'


def pic(name, w=0, scale=3, x=0):
    """First frame (w px wide, from x) of art/png/name.png."""
    im = Image.open(f'{PNG}{name}.png')
    return sprite(im, (x, 0, x + (w or im.width), im.height), scale)


def fish_pic(name):
    if name in ('roach', 'burbot'):          # these two were picked from the graphics ideas
        f = json.load(open('art/ideas/chosen.json'))[name]
        a, im = json.load(open(f'art/ideas/{f}.json')), Image.open(f'art/ideas/{f}.png')
    else:
        a, im = json.load(open(PNG + 'anim_atlas.json')), Image.open(PNG + 'anim_atlas.png')
    a = a['anims'][name + '_swim']
    return sprite(im, (0, a['y'], a['w'], a['y'] + a['h']))


def rows(items):
    return '\n'.join('<tr>' + ''.join(f'<td>{c}</td>' for c in r) + '</tr>' for r in items)


# ---- the winter's cold: the same sums as cold_pm, day_pct and wx_temp in game.c
def cold_pm(day):
    a, b, c = TUNE['peak_day'], TUNE['peak_end_day'], TUNE['spring_day']
    if day < a:
        return 1000 * max(0, day - 1) ** 2 // (a - 1) ** 2
    return 1000 if day <= b else 1000 * max(0, c - day) // (c - b)


def day_cold(day):
    return TUNE['day_cold_pct'] * cold_pm(day) // 1000


def frost(day, w=0):
    """Coldest and mildest degrees weather row w can show on a day."""
    _, _, lo, hi, harsh = WEATHER[w]
    drop = TUNE['day_cold_drop'] * cold_pm(day) * harsh // 3000
    return f'{lo - drop}…{hi - drop} °C'.replace('-', '−')


def cold_chart():
    top = TUNE['day_cold_pct']
    return ''.join(f'<i style="height:{4 + 96 * day_cold(d) // top}%"{" class=peak" if cold_pm(d) == 1000 else ""}></i>'
                   for d in range(1, TUNE['spring_day'] + 1))


def day_table():
    n, p, e, s = 100, TUNE['peak_day'], TUNE['peak_end_day'], TUNE['spring_day']
    days = [1, 5, 8, 10, 12, p, 45, 60, 75, s]
    return rows((f'{d}–{e}' if d == p else d, f'+{day_cold(d)}%',
                 *(f'{m * (100 + day_cold(d)) // n}%' for m in (TUNE['easy_pct'], 100, TUNE['hard_pct'])), frost(d))
                for d in days)


FISH = [  # name in tune.h, where, how
    ('perch', 'järv', 'kirp'), ('roach', 'järv', 'kirp'), ('ruff', 'järv', 'kirp'), ('bream', 'järv, eriti kauge jää', 'kirp'),
    ('pike', 'järv', 'und'), ('burbot', 'järv', 'und'), ('zander', 'järv, eriti kauge jää', 'und'),
    ('trout', 'jõgi', 'kirp või und'), ('grayling', 'jõgi', 'kirp või und'), ('salmon', 'jõgi', 'kirp või und')]


def food(minutes):
    """Food minutes in tune.h are before the general hunger; this is how long they last by a warm stove."""
    return dur(minutes * 100 / TUNE['hunger_pct'])


def fish_table():
    return rows((f'<span class="ic">{fish_pic(f)}</span><b>{et(f.upper())}</b>', where, how,
                 f"{TUNE[f + '_cm_lo']}–{TUNE[f + '_cm_hi']} cm", food(TUNE[f + '_food_min']), TUNE['bones_' + f])
                for f, where, how in FISH)


def tree_table():
    where = {'SPRUCE': 'kodumets, segamets, vana mets', 'PINE': 'kodumets, segamets, sügav ja vana mets',
             'BIRCH': 'raba, segamets, sügav mets', 'MAPLE': 'pimeda metsa serv'}
    return rows((f'<span class="ic">{pic("tree_" + n.lower(), scale=1)}</span><b>{et(n)}</b>', req,
                 dur(heat * 100 / TUNE['wood_burn_pct']), f'{lo // 1000}–{hi // 1000} s', where[n])
                for req, xp, heat, lo, hi, n in sorted(TREE))


def room_table():
    use = {'WORKSHOP': 'Varustuse meisterdamine ja parandamine.',
           'WOODSHED': f"Puukasti mahub {TUNE['box_cap']} asemel {TUNE['shed_cap']} palki.",
           'FISH CELLAR': f"{TUNE['cellar_cap']} küpset või suitsutatud kala, mis ei rikne kunagi. Toores ja kõrbenud kala jääb kotti.",
           'SMOKEHOUSE': f"Ühe palgiga suitsukala: {TUNE['smoke_food_pct'] - 100}% rohkem toitu, ei rikne.",
           'PUSKAR ROOM': f"{TUNE['still_spuds']} kartulit, 1 palk ja pangetäis vett: {dur(TUNE['still_min'])} pärast pudel puskarit."}
    return rows((f'<b>{et(n)}</b>', cost(s, p, b, m), use[n]) for n, s, p, b, _, m in ROOM)


GEAR = {  # RECIPE's order (the UP_ enum in game.c): name and what each step gives
    'ROD': ['kala võtab {rod_pct}% varem, jõekala pääseb harvem'] * 3, 'SLED': ['+{sled_tier} palki kelgule'] * 3,
    'BOW': ['jaht', 'vahtravibu: kiirem, kaugemale, ainus, mis karu läbistab'], 'ARROWS': ['{arrows_made} noolt korraga'],
    'SKIS': ['lumel ja jääl {skis_pct}% kõndimise kiirusest'], 'BUCKET': ['vesi jääaugust', 'suur pang: kaks korda rohkem vett'],
    'FISH CELLAR': ['+{cellar_step} kohta'] * 2, 'WOODSHED': ['+{shed_step} palki'] * 2, 'PACK': ['+{pack_step} kohta'] * 2,
    'SMOKEHOUSE': ['+1 kala ühe palgiga'] * 2, 'PUSKAR STILL': ['+1 pudel korraga'] * 2}


def gear_table():
    body = re.search(r'\bRECIPE\[NUP\]\[3\] = \{(.*?)\n\};', GAME, re.S)[1]
    steps = [tuple(map(int, r.split(','))) for r in re.findall(r'\{([\d, ]+)\}', body)]
    assert len(steps) == 3 * len(GEAR)
    out = []
    for i, (name, gives) in enumerate(GEAR.items()):
        for t, g in enumerate(gives):
            lv, spruce, pine, birch, bones, _, maple = steps[3 * i + t]
            out.append((f'<b>{et(name)}</b>' + (f' {t + 1}' if len(gives) > 1 else ''), lv,
                        cost(spruce, pine, birch, maple, bones), g.format(**TUNE)))
    return rows(out)


def weather_table():
    kinds = ['leebe', 'tavaline', 'külm', 'karm']
    return rows((f'<b>{et(n)}</b>', kinds[h], et(f[2:]), f"{TUNE[f'wx_wood{h}']}%", f"{TUNE[f'wx_out{h}']}%")
                for n, f, lo, hi, h in sorted(WEATHER, key=lambda w: w[4]))


def order_list():
    return ', '.join(f'{n} × {et(f[2:]).lower()}' for f, n, _ in ORDERS)


TREE, ROOM, SHOP, RSHOP, WEATHER = (table(n) for n in ('TREE', 'ROOM', 'SHOP', 'RSHOP', 'WEATHER'))
ORDERS = table('O')
LEGENDS = re.findall(r'"([^"]+)"', re.search(r'LEG_NAME\[NLEG\] = \{(.*?)\}', GAME)[1])


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'build/wiki.html'
    font = data(open('web/wiki-font.woff2', 'rb').read(), 'font/woff2')
    pict = Image.open(PNG + 'world_v8.png').convert('RGB')
    cut, gone = TUNE['view_cut_y'], TUNE['view_cut_h']      # the game leaves these rows out too
    view = Image.new('RGB', (pict.width - 250, 176 - gone))
    view.paste(pict.crop((250, 0, pict.width, cut)), (0, 0))
    view.paste(pict.crop((250, cut + gone, pict.width, 176)), (0, cut))
    world = png(view)
    names = {**globals(), **TUNE, 'font': font, 'world': world}
    text = open('web/wiki.html').read()
    text = re.sub(r'\{\{(.+?)\}\}', lambda m: str(eval(html.unescape(m[1].strip()), names)), text, flags=re.S)
    os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
    open(out, 'w').write(text)
    print(f'{out}: {len(text) // 1024} KB')


if __name__ == '__main__':
    main()
