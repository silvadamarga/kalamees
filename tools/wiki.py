#!/usr/bin/env python3
"""Build the player's wiki: the text + the game's own numbers and pictures -> one page per language.

    python3 tools/wiki.py [dir]        (default build; build_web.sh runs it)

web/wiki.et.html -> wiki.html, web/wiki.en.html -> wiki-en.html, both inside the page web/wiki.html
(style and script). A change to one text belongs in the other too. Whatever stands in {{...}} is a Python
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
import techtree  # noqa: E402

TUNE = {m[1]: int(m[2]) for m in re.finditer(r'^\s*X\((\w+),\s*(-?\d+),', open('src/tune.h').read(), re.M)}
GAME = re.sub(r'/\*.*?\*/', '', open('src/game.c').read(), flags=re.S)


def table(name):
    """The rows of `static ... name[...] = {{...}, ...};` in game.c: numbers, strings and enum names."""
    m = re.search(r'\b%s\[\w*\](?:\[\d\])? = \{(.*?)\};' % name, GAME, re.S)
    rows = re.findall(r'\{([^{}]*)\}', m[1])
    return [[int(v) if re.fullmatch(r'-?\d+u?', v) else v.strip('"')
             for v in re.findall(r'"[^"]*"|[\w-]+', r)] for r in rows]


LANG = 'et'     # the page being built; main() sets it


def tx(estonian, english):
    return english if LANG == 'en' else estonian


def word(text):
    """The game's own word, in sentence case."""
    if LANG == 'en':
        return text.capitalize()
    return ET[text].capitalize()


def dur(minutes):
    """90 -> 1 t 30 min, in English 1 h 30 min"""
    h, m = divmod(round(minutes), 60)
    return ' '.join(p for p in (h and f"{h} {tx('t', 'h')}", m and f'{m} min') if p) or '0 min'


def dec(ms):
    """Milliseconds as seconds: 600 -> 0,6 (English 0.6)"""
    return f'{ms / 1000:g}'.replace('.', tx(',', '.'))


def cost(spruce=0, pine=0, birch=0, maple=0, bones=0):
    names = tx((('kuusk', 'kuuske'), ('mänd', 'mändi'), ('kask', 'kaske'), ('vaher', 'vahtrat'), ('luu', 'luud')),
               (('spruce',) * 2, ('pine',) * 2, ('birch',) * 2, ('maple',) * 2, ('bone', 'bones')))
    return ', '.join(f'{n} {one if n == 1 else many}'
                     for n, (one, many) in zip((spruce, pine, birch, maple, bones), names) if n)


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


def art(name):
    """art/png/name.png; the people's and animals' new ones lie in art/png/people."""
    p = f'{PNG}people/{name}.png'
    return Image.open(p if os.path.exists(p) else f'{PNG}{name}.png')


def pic(name, w=0, scale=3, x=0):
    """First frame (w px wide, from x) of art/png/name.png."""
    im = art(name)
    return sprite(im, (x, 0, x + (w or im.width), im.height), scale)


def fish_pic(name):
    """The fish as it lies in the water, gliding, at about the length most kinds have a picture for."""
    k = min(json.load(open(PNG + 'fish/fish.json'))[name]['sizes'], key=lambda z: abs(z['len'] - 33))
    return sprite(Image.open(f"{PNG}fish/{k['file']}"), (8 * k['w'], 0, 9 * k['w'], k['h']))


def rows(items):
    return '\n'.join('<tr>' + ''.join(f'<td>{c}</td>' for c in r) + '</tr>' for r in items)


# ---- the winter's cold: the same sums as cold_pm, day_pct and wx_temp in game.c
def cold_pm(day):
    a, b, c = TUNE['peak_day'], TUNE['peak_end_day'], TUNE['spring_day']
    start, left = TUNE['cold_from'], TUNE['spring_cold_pct'] * 10
    if day < a:
        return (1000 * max(0, day - start) + a - start - 1) // (a - start)
    return 1000 if day <= b else left + (1000 - left) * max(0, c - day) // (c - b)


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
                 *(f'{m * (100 + day_cold(d)) // n}%' for m in (TUNE['normal_pct'], TUNE['hard_pct'], TUNE['core_pct'])), frost(d))
                for d in days)


FISH = [  # name in tune.h, where, how
    ('perch', 'lake', 'jig'), ('roach', 'lake', 'jig'), ('ruff', 'lake', 'jig'), ('bream', 'far', 'jig'), ('ide', 'lake', 'jig'), ('whitefish', 'lake', 'jig'),
    ('pike', 'lake', 'line'), ('burbot', 'lake', 'line'), ('zander', 'far', 'line'),
    ('trout', 'river', 'both'), ('grayling', 'river', 'both'), ('salmon', 'river', 'both'),
    ('eel', 'black', 'jig'), ('asp', 'black', 'asp'), ('wels', 'black', 'line')]


def food(minutes):
    """Food minutes in tune.h are before the general hunger; this is how long they last by a warm stove in a normal winter."""
    return dur(minutes * 10000 / TUNE['hunger_pct'] / TUNE['normal_pct'])


def fish_table():
    place = {'lake': tx('järv', 'lake'), 'far': tx('järv, eriti kauge jää', 'lake, above all the far ice'), 'river': tx('jõgi', 'river'),
             'black': tx('must jõgi', 'black river')}
    way = {'jig': tx('kirp', 'jig'), 'line': tx('und', 'baited line'), 'both': tx('kirp või und', 'jig or line'),
           'asp': tx('und või kiire kirp', 'baited line or a fast jig')}
    return rows((f'<span class="ic">{fish_pic(f)}</span><b>{word(f.upper())}</b>', place[where], way[how],
                 f"{TUNE[f + '_cm_lo']}–{TUNE[f + '_cm_hi']} cm", food(TUNE[f + '_food_min']), TUNE['bones_' + f])
                for f, where, how in FISH)


def tree_table():
    where = {'SPRUCE': tx('kodumets, segamets, vana mets', 'home woods, mixed woods, old forest'),
             'PINE': tx('kodumets, segamets, sügav ja vana mets', 'home woods, mixed woods, deep woods, old forest'),
             'BIRCH': tx('raba, segamets, sügav mets', 'bog, mixed woods, deep woods'),
             'MAPLE': tx('pimeda metsa serv', 'edge of the dark forest')}
    return rows((f'<span class="ic">{pic("tree_" + n.lower(), scale=1)}</span><b>{word(n)}</b>', req,
                 dur(heat * 10000 / TUNE['wood_burn_pct'] / TUNE['normal_pct']), f'{lo // 1000}–{hi // 1000} s', where[n])
                for req, xp, heat, lo, hi, n in sorted(TREE))


def sauna_use():
    more, smoke = TUNE['smoke_food_pct'] - 100, dur(TUNE['smoke_min'])
    per = TUNE['smoke_per_log']
    logs, water, fast, hot = TUNE['sauna_logs'], TUNE['sauna_water'] * 25, TUNE['rest_x_sauna'] // TUNE['rest_x_stove'], dur(TUNE['sauna_min'])
    heat = (f'▼ kütab sauna: {logs} kasepalki ja {water}% pangetäiest vett. Laval taastub energia {fast} korda kiiremini kui ahju ees. Saun püsib kuum {hot}.',
            f'▼ heats the sauna: {logs} birch logs and {water}% of a bucket of water. On its bench energy comes back {fast} times as fast as by the stove. It stays hot for {hot}.')
    return tx(f'Riputa toored kalad nööridele, kuni 12. Üks palk suitsutab {per} kala, aega kulub {smoke}: {more}% rohkem toitu, ei rikne. {heat[0]}',
              f'Hang raw fish on the lines, 12 at most. One log smokes {per} fish in {smoke}: {more}% more food, never goes bad. {heat[1]}')


def room_table():
    box, shed, cellar = TUNE['box_cap'], TUNE['shed_cap'], TUNE['cellar_cap']
    spuds, still = TUNE['still_spuds'], dur(TUNE['still_min'])
    use = {'WORKSHOP': tx('Varustuse meisterdamine ja parandamine.', 'Making and upgrading gear.'),
           'WOODSHED': tx(f'Puukasti mahub {box} asemel {shed} palki.', f'The log box holds {shed} logs instead of {box}.'),
           'FISH CELLAR': tx(f'{cellar} küpset või suitsutatud kala, mis ei rikne kunagi. Toores ja kõrbenud kala jääb kotti.',
                             f'{cellar} cooked or smoked fish that never go bad. Raw and burnt fish stay in the pack.'),
           'PUSKAR ROOM': tx(f'Iga pudel puskarit võtab {spuds} kartulit. Üks ajamine võtab 1 palgi, pangetäie vett ja {still}.',
                             f'Each bottle of puskar takes {spuds} potatoes. One run takes 1 log, a bucket of water and {still}.')}
    return rows((f'<b>{word(n)}</b>', cost(s, p, b), use[n]) for n, s, p, b, _ in ROOM)


GEAR = {  # RECIPE's order (the UP_ enum in game.c): what each step gives, in Estonian and English
    'ROD': [(f'kirp ja und võtavad {{rod_und{t}_pct}}% varem, jõekala pääseb harvem',
             f'the jig and lines bite {{rod_und{t}_pct}}% sooner, river fish get away less') for t in (1, 2, 3)],
    'SLED': [('+{sled_tier} palki kelgule', '+{sled_tier} logs on the sled')] * 2,
    'BOW': [('jaht', 'hunting'), ('vahtravibu: kiirem, kaugemale, ainus, mis karu läbistab',
                                  'maple bow: faster, shoots farther, the only one that pierces the bear')],
    'BONE ARROWS': [('{arrows_made} noolt korraga', '{arrows_made} arrows at a time')],
    'SKIS': [('lumel ja jääl {skis_pct}% kõndimise kiirusest', '{skis_pct}% of walking speed on snow and ice')],
    'BUCKET': [('vesi jääaugust', 'water from an ice hole'), ('suur pang: kaks korda rohkem vett', 'big bucket: twice as much water'),
               ('vahtrapang: kolm korda rohkem vett kui esimeses', 'maple bucket: three times the water of the first')],
    'FISH CELLAR': [('+{cellar_step} kohta', '+{cellar_step} places')] * 3 + [('+{cellar_roe_step} kohta', '+{cellar_roe_step} places')] * 4, 'WOODSHED': [('+{shed_step} palki', '+{shed_step} logs')] * 3,
    'PACK': [('+{pack_step} kohta', '+{pack_step} places')] * 5,
    'PUSKAR STILL': [('+1 pudel korraga ({still_spuds} kartulit pudel)', '+1 bottle at a time ({still_spuds} potatoes each)')] * 2,
    'SILVER ARROWHEADS': [('üks tabamus tapab hundi', 'one hit fells a wolf')],
    'TENT': [('kaugel jääl: kuni selle ahi põleb, energiat ei kulu', 'on the far ice: no energy used while its stove burns')],
    'SPOON LURE': [('parim lant toob võtu kuni {lure_silver_pct}% varem; kogumiseks', 'your best one makes bites come up to {lure_silver_pct}% sooner; to collect')],
    'CORD': [('mõlemale vibule, õngejadale ja võrgule', 'for both bows, the longline and the net')],
    'LONGLINE': [('{long_hooks} konksuga liin kahe lähestikku augu vahel, tahab sööta', 'a line of {long_hooks} hooks between two holes close together, needs bait')],
    'FISH NET': [('püüab ise kahe lähestikku augu vahel', 'fishes by itself between two holes close together')],
    'AXE': [('raiub {axe_fast_pct}% kiiremini, {axe_log_pct}% suurem võimalus saada teine palk kohe kaasa',
             'chops {axe_fast_pct}% faster, {axe_log_pct}% more chance of a second log with each one')] * 5,
    'BONE MEAL': [('{meal_worms} paksu ussi kompostihunnikust või ussitoast; hunnikus ka rohkem kartuleid', '{meal_worms} fat worms from the compost pile or the worm room; in the pile also more potatoes')],
    # forged in the smithy, of iron only (IRON_COST)
    'IRON ARROWHEADS': [('{heads_made} tükki, koopakaru jaoks vajalikud; nool murdub {arrow_iron_pct}% lasudest, mitte {arrow_loss_pct}%', '{heads_made} at a time, needed for the cave bear; an arrow breaks on {arrow_iron_pct}% of shots, not {arrow_loss_pct}%')],
    'ICE AUGER': [('augu puurimine võtab {auger_pct}% ajast', 'a hole takes {auger_pct}% of the time')],
    'IRON SPADE': [('igast kamakast {spade_ore} sooraud rohkem', '{spade_ore} more bog iron from each lump')],
    'STOVE PLATE': [('palgid põlevad koduahjus {plate_pct}% kauem', 'logs in the stove at home burn {plate_pct}% longer')],
    'IRON SLED': [('+{sled_tier} palki kelgule', '+{sled_tier} logs on the sled')] * 2}   # the sled's 3rd and 4th upgrade: birch and iron
IRON_COST = {'IRON ARROWHEADS': 'heads_iron', 'ICE AUGER': 'auger_iron', 'IRON SPADE': 'spade_iron', 'STOVE PLATE': 'plate_iron', 'IRON SLED': 'sled3_iron'}


def recipe_steps():
    body = re.search(r'\bRECIPE\[NUP\]\[3\] = \{(.*?)\n\};', GAME, re.S)[1]
    steps = [tuple(map(int, r.split(','))) for r in re.findall(r'\{([\d, ]+)\}', body)]
    assert len(steps) == 3 * len(GEAR)
    return steps


def recipes():
    """Per item its steps as (level, spruce, pine, birch, maple, bones), cost()'s order."""
    steps = recipe_steps()
    return {name: [(r[0], r[1], r[2], r[3], r[6], r[4]) for r in steps[3 * i:3 * i + 3] if len(r) == 7] for i, name in enumerate(GEAR)}


def raw_pic(name, w=0):
    """First frame of art/png/name.png, trimmed: its data URL, width and height."""
    im = art(name).convert('RGBA')
    im = im.crop((0, 0, w or im.width, im.height))
    im = im.crop(im.getbbox())
    return png(im), im.width, im.height


def tech_tree():
    return techtree.draw(globals())


def gear_table():
    steps = recipe_steps()
    roe_lv = int(re.search(r'Recipe CELLAR_ROE = \{(\d+)', GAME)[1])      # the cellar's 4th to 7th step
    packs = [tuple(map(int, p.split(','))) for p in re.findall(r'\{([\d, ]+)\}', re.search(r'Recipe PACK_MORE\[NPACK - 2\] = \{(.*?)\};', GAME)[1])]   # its 3rd to 5th step
    axes = [tuple(map(int, a.split(','))) for a in re.findall(r'\{([\d, ]+)\}', re.search(r'Recipe AXE\[NAXE\] = \{(.*?)\};', GAME)[1])]
    axe_names = re.findall(r'"([^"]+)"', re.search(r'AXE_NAME\[NAXE\] = \{(.*?)\}', GAME)[1])
    out = []
    silver = {'SILVER ARROWHEADS': tx('hõbe {silver_per_tips}, nooled {silver_tips}', 'silver {silver_per_tips}, arrows {silver_tips}').format(**TUNE)}
    silver['CORD'] = tx('{cord_fibres} kiudu', '{cord_fibres} fibres').format(**TUNE)
    bow = tx(', {bow_cord} nöör', ', {bow_cord} cord').format(**TUNE) if TUNE['bow_cord'] else ''
    cords = {'LONGLINE': 'long', 'FISH NET': 'net'}
    silver.update((n, f"{tx('raud', 'iron')} {TUNE[k]}") for n, k in IRON_COST.items())
    silver['SPOON LURE'] = tx('1 palk, mis tahes puit', '1 log of any wood')
    store = tx('hõbe {silver_per_store}', 'silver {silver_per_store}').format(**TUNE)   # the last cellar and woodshed step: logs and silver
    sled = [tx(', raud {sled3_iron}', ', iron {sled3_iron}').format(**TUNE), tx(', raud {sled4_iron}', ', iron {sled4_iron}').format(**TUNE)]
    for i, (name, gives) in enumerate(GEAR.items()):
        for t, g in enumerate(gives):
            if name == 'AXE':              # its own table, and Woodcutting levels
                _, spruce, pine, birch, bones, _, maple = axes[t]
                out.append((f'<b>{word(axe_names[t])}</b>', f"{tx('Puuraie', 'Woodcutting')} {TUNE[f'axe{t + 1}_lv']}, {tx('Sepatöö', 'Smithing')} {axes[t][0]}",
                            cost(spruce, pine, birch, maple, bones) + (tx(', hõbe {silver_per_axe}', ', silver {silver_per_axe}').format(**TUNE) if t == 4 else f", {tx('raud', 'iron')} {TUNE[f'axe{t + 1}_iron']}"), tx(*g).format(**TUNE)))
                continue
            if name == 'PACK' and t > 1:   # these also take cords, the last one silver
                lv, spruce, pine, birch, bones, _, maple = packs[t - 2]
                more = tx(', {pack_cord} nööri', ', {pack_cord} cords') if t < 4 else tx(', hõbe {silver_per_pack}', ', silver {silver_per_pack}')
                out.append((f'<b>{word(name)}</b> {t + 1}', lv, cost(spruce, pine, birch, maple, bones) + more.format(**TUNE), tx(*g).format(**TUNE)))
                continue
            if name == 'FISH CELLAR' and t > 2:   # only salmon roe
                out.append((f'<b>{word(name)}</b> {t + 1}', roe_lv, tx('kalamari {roe_per_cellar}', 'salmon roe {roe_per_cellar}').format(**TUNE), tx(*g).format(**TUNE)))
                continue
            lv, spruce, pine, birch, bones, _, maple = steps[3 * i + t]
            out.append((f'<b>{word(name)}</b>' + (f' {t + 1}' if len(gives) > 1 else ''), f"{tx('Sepatöö', 'Smithing')} {lv}" if name in IRON_COST or name == 'SILVER ARROWHEADS' else lv,
                        (cost(spruce, pine, birch, maple, bones) or silver[name]) + (f', {store}' if t == 2 and name in ('FISH CELLAR', 'WOODSHED') else sled[t] if name == 'IRON SLED' else bow if name == 'BOW' else tx(', {%s_cord} nööri, Kalapüük {%s_lv}', ', {%s_cord} cords, Fishing {%s_lv}').replace('%s', cords[name]).format(**TUNE) if name in cords else ''), tx(*g).format(**TUNE)))
    return rows(out)


def weather_table():
    kinds = tx(['leebe', 'tavaline', 'külm', 'karm'], ['mild', 'normal', 'cold', 'harsh'])
    return rows((f'<b>{word(n)}</b>', kinds[h], word(f[2:]), f"{TUNE[f'wx_wood{h}']}%", f"{TUNE[f'wx_out{h}']}%")
                for n, f, lo, hi, h in sorted(WEATHER, key=lambda w: w[4]))


def task_table():
    """The neighbour's fishing tasks: the kind, from which level, how many, the points, and where it bites. The sums are task_pay()'s and task_lv()'s."""
    own = {'TROUT': 'trout_lv', 'GRAYLING': 'trout_lv', 'SALMON': 'salmon_lv', 'EEL': 'black_lv', 'ASP': 'black_lv'}
    pay = lambda n, each: max(1, (n * each + 5) // 10)
    span = lambda a, b: str(a) if a == b else f'{a}–{b}'
    sentence = lambda t: re.sub(r'\b(a)(?= alone|-d\b)', 'A', re.sub(r'(?<=\. )\w', lambda m: m[0].upper(), word(t)))   # the A button and new sentences
    out = []
    for (f, lv, n0, n1, each), how in zip(TASK, TASK_HOW):
        f = f[2:]
        out.append((f'<span class="ic">{fish_pic(f.lower())}</span><b>{word(f)}</b>', max(lv, TUNE.get(own.get(f), 1)), span(n0, n1),
                    span(pay(n0, each), pay(n1, each)), sentence(how)))
    return rows(sorted(out, key=lambda r: r[1]))


TREE, ROOM, SHOP, RSHOP, WEATHER = (table(n) for n in ('TREE', 'ROOM', 'SHOP', 'RSHOP', 'WEATHER'))
TASK = table('TASK')
TASK_HOW = re.findall(r'"([^"]+)"', re.search(r'TASK_HOW\[NTASKS\] = \{(.*?)\};', GAME, re.S)[1])
LEGENDS = re.findall(r'"([^"]+)"', re.search(r'LEG_NAME\[NLEG\] = \{(.*?)\}', GAME)[1])


PAGES = {  # language: file, title, what the page is (for search)
    'et': ('wiki.html', 'Kalameehe wiki', 'Eestikeelne wiki talvise ellujäämismängu Kalamees kohta: kalad, puud, punkri toad, '
           'varustus, jaht, ilm ja talve külm, koos mängu enda arvude ja piltidega.'),
    'en': ('wiki-en.html', 'Kalamees wiki', 'English wiki for the winter survival game Kalamees: fish, trees, bunker rooms, '
           "gear, hunting, weather and the winter's cold, with the game's own numbers and pictures.")}


def main():
    global LANG
    out = sys.argv[1] if len(sys.argv) > 1 else 'build'
    os.makedirs(out, exist_ok=True)
    font = data(open('web/wiki-font.woff2', 'rb').read(), 'font/woff2')
    pict = Image.open(PNG + 'world_v8.png').convert('RGB')
    ends = Image.open(PNG + 'log_ends.png').convert('RGBA')     # the game stacks the logs by the stove itself
    for i in range(20):
        r, c = i // 13 * 2 + (i % 13 > 6), i % 13 % 7
        log = ends.crop((0, 0, 5, 5)) if i % 3 else ends.crop((5, 0, 10, 5))
        pict.paste(log, (405 + c * 5 + r % 2 * 3, 146 - r * 4), log)
    cut, gone = TUNE['view_cut_y'], TUNE['view_cut_h']      # the game leaves these rows out too
    view = Image.new('RGB', (pict.width - 250, 176 - gone))
    view.paste(pict.crop((250, 0, pict.width, cut)), (0, 0))
    view.paste(pict.crop((250, cut + gone, pict.width, 176)), (0, cut))
    world = png(view)
    for LANG, (name, title, about) in PAGES.items():
        names = {**globals(), **TUNE, 'font': font, 'world': world, 'TITLE': title, 'ABOUT': about}
        text = open('web/wiki.html').read().replace('{{BODY}}', open(f'web/wiki.{LANG}.html').read())
        text = re.sub(r'\{\{(.+?)\}\}', lambda m: str(eval(html.unescape(m[1].strip()), names)), text, flags=re.S)
        open(f'{out}/{name}', 'w').write(text)
        print(f'{out}/{name}: {len(text) // 1024} KB')


if __name__ == '__main__':
    main()
