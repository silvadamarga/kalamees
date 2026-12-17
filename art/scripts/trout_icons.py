#!/usr/bin/env python3
"""River trout pack icons (v12). anim.py draws i_tr.png (raw) and i_tc.png (cooked) into
out/ next to the atlas; this copies them into art/png and makes the smoked one (i_ts.png)
the same way art/bunker.py browns the perch and pike icons.
Run from the folder anim.py ran in: python3 art/scripts/trout_icons.py"""
import os, shutil, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, '..')
PNG = os.path.join(ART, 'png')
sys.path.insert(0, ART)
import bunker   # noqa: E402

for n in ('i_tr.png', 'i_tc.png'):
    shutil.copy(os.path.join('out', n), os.path.join(PNG, n))
bunker.smoked_icon('i_tc.png', 'i_ts.png')
print('trout icons: i_tr, i_tc, i_ts')
