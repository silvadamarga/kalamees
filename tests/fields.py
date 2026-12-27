#!/usr/bin/env python3
"""Reads the fields of Save out of a game.c for the save tests.
fields.py have GAME_C OUT    writes OUT: tests/fields.h without the fields this game.c doesn't have, and WITH_x for those it does
fields.py missing GAME_C     lists the fields of Save the tests don't know, exit 1 if there are any
"""
import re, sys
from pathlib import Path

HERE = Path(__file__).parent
SKIP = {  # not kept, or checked by save_test.c itself
    'magic', 'version', 'size', 'px', 'npack', 'nsled', 'nholes', 'ncellar', 'ndry', 'nsmoke', 'nlying',
    'pack', 'pack12', 'pack18', 'sled25', 'cellar', 'cellar12', 'cellar60', 'trees', 'trees_w', 'trees_w2', 'trees_m', 'holes', 'plots',
    'lying', 'dry', 'smoke', 'spoon',
    'smoke_tier', 'wall_fish',  # unused
    'worms8', 'wbed8', 'wgrow8', 'wfed8',  # moved in v49 to worms, wbed, wgrow and wfed, which have them now
}
ITEM = {'cm', 'nest', 'nest_l', 'bait', 'kfish'}  # inside Item, Tree and Hole


def names(body):
    body = re.sub(r'\b(union|struct)\s*\{|\}', ';', body)
    out = []
    for decl in body.split(';'):
        m = re.match(r'\s*(?:u?int\d+_t|char|int|Item|Stored|Tree|Hole|Plot|Bundle)\s+(.*)', decl, re.S)
        if m:
            out += [re.match(r'\w+', d.strip()).group() for d in m[1].split(',')]
    return out


src = re.sub(r'/\*.*?\*/', '', Path(sys.argv[2]).read_text(), flags=re.S)
src = re.sub(r'^\s*#.*$', '', src, flags=re.M)
end = src.index('} Save;')
save = names(src[src.rindex('typedef struct {', 0, end) + 16:end])
small = {n for t in ('Item', 'Tree', 'Hole') for n in names(re.search(r'typedef struct \{([^}]*)\} %s;' % t, src)[1])}
table = (HERE / 'fields.h').read_text()
known = set(re.findall(r'\b[FA]\((\w+),', table))

if sys.argv[1] == 'have':
    out = [f'#define WITH_{n} 1' for n in sorted((set(save) & SKIP) | (small & ITEM))]
    out.append('#define FIELDS \\')
    for m in re.finditer(r'\b([FA])\((\w+), (.*?)\)(?= [FA]\(|\s*$)', table, re.M):
        if m[2] in save:
            out.append(f'  {m[0]} \\')
    Path(sys.argv[3]).write_text('\n'.join(out) + '\n\n')
else:
    new = [n for n in save if n not in known and n not in SKIP and not n.startswith('pad')]
    if new:
        sys.exit('Save has fields the save tests don\'t know: ' + ', '.join(new) + '. Add them to tests/fields.h.')
