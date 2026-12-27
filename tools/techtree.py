"""The wiki's tech tree: what leads to what, drawn as one SVG from the game's own numbers (tools/wiki.py calls draw()).

A node for something a build doesn't have is left out: `has` asks whether its number is in src/tune.h, so the tree follows the game."""

CW, NW, NH, RH = 134, 118, 50, 84        # column, box width and height, row (px)


def draw(w):
    """w: tools/wiki.py's namespace (numbers, tables, tx, word, cost, pic)."""
    T, tx, word, cost = w['TUNE'], w['tx'], w['word'], w['cost']
    has = lambda name: T.get(name, 0) > 0
    steps, rooms = w['recipes'](), {n: (s, p, b) for n, s, p, b, _ in w['ROOM']}
    level = {n: req for req, _, _, _, _, n in w['TREE']}
    out, at, lanes = [], {}, 0

    def lane(title):
        nonlocal lanes
        out.append(f'<text class="l" x="2" y="{lanes * RH + 15}">{title}</text>')
        lanes += 1

    def node(key, col, title, sub, icon=None, more=''):          # more: a third line
        x, y = col * CW + 2, (lanes - 1) * RH + 24
        at[key] = x, y
        out.append(f'<g class="n"><rect x="{x}" y="{y}" width="{NW}" height="{NH}"/>')
        if icon:
            src, iw, ih = icon
            z = min(1, 34 / iw, 30 / ih)
            out.append(f'<image href="{src}" x="{x + NW - iw * z - 4:.1f}" y="{y + 4 + (24 - ih * z) / 2:.1f}" width="{iw * z:.1f}" height="{ih * z:.1f}"/>')
        out.append(f'<text x="{x + 7}" y="{y + (15 if more else 20)}">{title}</text>'
                   f'<text class="s" x="{x + 7}" y="{y + (30 if more else 39)}">{sub}</text>' + (f'<text class="s" x="{x + 7}" y="{y + 44}">{more}</text>' if more else '') + '</g>')

    def path(*pts):
        out.insert(0, f'<polyline points="{" ".join(f"{x},{y}" for x, y in pts)}" marker-end="url(#tip)"/>')

    def right(*keys):
        for a, b in zip(keys, keys[1:]):
            (x, y), (u, _) = at[a], at[b]
            path((x + NW, y + NH / 2), (u - 2, y + NH / 2)) if u > x else path((x, y + NH / 2), (u + NW + 2, y + NH / 2))

    def down(a, b):
        (x, y), (_, v) = at[a], at[b]
        path((x + NW - 12, y + NH), (x + NW - 12, v - 2))        # clear of the lane's title

    lv = lambda skill, n: f'{skill} {n}'
    wood, fish = tx('puuraie', 'Woodcut'), tx('kalapüük', 'Fishing')
    start = tx('algusest', 'from the start')
    arrows = lambda n: f"{n} {tx('noolt' if n > 1 else 'nool', 'arrows' if n > 1 else 'arrow')}"

    cords = lambda n: tx(f"{n} nööri" if n > 1 else 'nöör', f"{n} cords" if n > 1 else 'cord')

    lane(tx('Puud', 'Trees'))
    for i, n in enumerate(('SPRUCE', 'PINE', 'BIRCH', 'MAPLE')):
        node(n, i, word(n), start if level[n] <= 1 else lv(wood, level[n]))
    right('SPRUCE', 'PINE', 'BIRCH', 'MAPLE')
    if has('cord_fibres'):
        lane(tx('Metsakiud', 'Forest fibres'))
        node('willow', 0, tx('Vana paju', 'Old willow'), tx(f"{T['fibre_willow']} kiudu", f"{T['fibre_willow']} fibres"), w['raw_pic']('willow', 60),
             tx('või linnupesast', "or a bird's nest"))
        node('cord', 1, word('CORD'), tx(f"{T['cord_fibres']} kiudu", f"{T['cord_fibres']} fibres"))
        right('willow', 'cord')
        if has('long_lv'):
            node('longline', 2, word('LONGLINE'), lv(fish, T['long_lv']), more=f"{cost(*steps['LONGLINE'][0][1:])}, {cords(T['long_cord'])}")
            right('cord', 'longline')
        if has('net_lv'):
            node('net', 4, word('FISH NET'), lv(fish, T['net_lv']), more=f"{cost(*steps['FISH NET'][0][1:])}, {cords(T['net_cord'])}")
            right('longline', 'net')          # over column 3: the maple's line to its bow goes down there

    lane(tx('Jaht ja hõbe', 'Hunting, silver'))
    bow, maple = steps['BOW'][0], steps['BOW'][1]
    node('bow', 0, word('BOW'), cost(*bow[1:]) + (f", {cords(T['bow_cord'])}" if has('bow_cord') else ''))
    node('small', 1, tx('Jänes, rebane', 'Hare, fox'), f"1 {tx('ja', 'and')} {arrows(T['fox_arrows'])}")
    node('wolf', 2, tx('Hunt', 'Wolf'), arrows(T['wolf_arrows']), w['raw_pic']('wolf_stand', 44),
         tx(f"esimeselt {T['wolf_silver']} hõbe", f"first gives {T['wolf_silver']} silver") if has('wolf_silver') else '')
    node('maplebow', 3, tx('Vahtravibu', 'Maple bow'), cost(*maple[1:]), more=cords(T['bow_cord']) if has('bow_cord') else '')
    node('bear', 4, tx('Koopakaru', 'Cave bear'), arrows(T['bear_arrows']), w['raw_pic']('bear_stand', 96),
         tx(f"{T['bear_bait']} kala", f"{T['bear_bait']} fish") if has('bear_bait') else '')
    node('ore', 5, tx('Hõbemaak', 'Silver ore'), tx(f"{T['ore_pieces']} tükki", f"{T['ore_pieces']} pieces"), w['raw_pic']('c_ore'))
    node('silver', 6, tx('Hõbe', 'Silver'), tx('sulatatud', 'smelted'))
    right('bow', 'small', 'wolf', 'maplebow', 'bear', 'ore', 'silver')
    if 'cord' in at and has('bow_cord'):   # a string for each bow: along under the fibres
        x, y = at['cord'][0] + 12, at['cord'][1] + NH
        for u in (at['bow'][0] + NW - 12, at['maplebow'][0] + NW - 32):
            path((x, y), (x, y + 9), (u, y + 9), (u, at['bow'][1] - 2))
    else:
        down('SPRUCE', 'bow')
    down('MAPLE', 'maplebow')
    last = lanes - 1

    lane(tx('Hõbedast', 'Made of silver'))
    x, y = at['silver'][0] + NW - 12, at['silver'][1] + NH
    if has('were_arrows'):
        node('burrow', 4, tx('Urg pesa taga', 'Burrow'), tx('üks lõhe', 'a salmon'))
        node('were', 5, tx('Libahunt', 'Werewolf'), tx(f"{T['were_arrows']} hõbenoolt", f"{T['were_arrows']} silver tips"), w['raw_pic']('libahunt', 48),
             tx('esimeselt pealamp', 'first: headlamp'))
        down('bear', 'burrow')
        right('burrow', 'were')
    node('tips', 6, tx('Hõbeotsad', 'Silver tips'), tx(f"{T['silver_tips']} noolt", f"{T['silver_tips']} arrows"))
    down('silver', 'tips')
    if 'were' in at:
        right('tips', 'were')
    for i, (key, name, sub) in enumerate((('kirp', word('SILVER KIRP'), tx(f"{T['silver_per_kirp']} hõbedat", f"{T['silver_per_kirp']} silver")),
                                          ('sled', tx('Suurim kelk', 'Biggest sled'), tx(f"{T['silver_per_sled']} hõbedat", f"{T['silver_per_sled']} silver")),
                                          ('store', tx('Suurimad laod', 'Biggest stores'), tx(f"{T['silver_per_store']} hõbedat", f"{T['silver_per_store']} silver")))):
        node(key, 2 - i if 'were' in at else 5 - i, name, sub)
        bus = y + (RH - NH) / 2 - 8
        path((x, y), (x, bus), (at[key][0] + NW - 12, bus), (at[key][0] + NW - 12, at[key][1] - 2))

    lane(tx('Toad', 'Rooms'))
    names = [n for n, *_ in w['ROOM']]
    for i, n in enumerate(names):
        node(n, i, word(n), cost(*rooms[n]))
    right(*names)
    lane(tx('Alumine korrus ja raadio', 'Lower floor and radio'))
    dug = lambda k: cost(*(T.get(f'{k}_{t}', 0) for t in ('spruce', 'pine', 'birch')))
    for col, key, name, k in ((0, 'radio', 'RADIO ROOM', 'radio'), (1, 'aqua', 'AQUARIUM', 'aqua'), (2, 'low', 'LADDER ROOM', 'low'),
                              (3, 'altar', 'BONE ALTAR', 'altar'), (4, 'sauna', 'SMOKE SAUNA', 'sauna'), (5, 'worms', 'WORM ROOM', 'wroom')):
        node(key, col, word(name), dug(k))
    right('low', 'aqua')
    right('low', 'altar', 'sauna', 'worms')
    side = 7 * CW + 4                      # the ore is smelted in the sauna: up along the right edge
    path((at['sauna'][0] + NW / 2, at['sauna'][1]), (at['sauna'][0] + NW / 2, at['sauna'][1] - 14), (side, at['sauna'][1] - 14),
         (side, at['silver'][1] + NH / 2), (at['silver'][0] + NW + 2, at['silver'][1] + NH / 2))
    out.append(f'<text class="l" x="{side - 6}" y="{at["sauna"][1] - 20}" text-anchor="end">{tx("maak sulab saunas", "the sauna smelts the ore")}</text>')

    lane(tx('Kala', 'Fish'))
    node('lake', 0, tx('Järvekala', 'Lake fish'), start)
    node('line', 1, tx('Kolmas und', 'Third line'), lv(fish, T['line2_lv']))
    node('trout', 2, word('TROUT'), lv(fish, T['trout_lv']))
    node('salmon', 3, word('SALMON'), lv(fish, T['salmon_lv']))
    right('lake', 'line', 'trout', 'salmon')

    label = tx('Tehnoloogiapuu: mis millest avaneb', 'Tech tree: what opens what')
    return (f'<svg class="tree" viewBox="0 0 {side + 6} {lanes * RH - 4}" role="img" aria-label="{label}"><defs><marker id="tip" viewBox="0 0 8 8" refX="7" refY="4" '
            f'markerWidth="7" markerHeight="7" markerUnits="userSpaceOnUse" orient="auto"><path d="M0 0L8 4L0 8z"/></marker></defs>{"".join(out)}</svg>')
