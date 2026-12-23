#!/usr/bin/env python3
"""Takes the small wood pile by the hatch out of the world picture (Silver, Dec 23), in world_v7 and world_v8.
The snow and the dark treeline right of it repeat every 16 px, so that pattern is carried on over the pile.
Needed again only if an older picture without this change is brought back; running it twice changes nothing."""
import os
import numpy as np
from PIL import Image

PNG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'png')
X0, X1, Y0, Y1, STEP = 474, 492, 42, 51, 16
for f in ('world_v7.png', 'world_v8.png'):
    im = Image.open(os.path.join(PNG, f))
    a = np.array(im)
    for x in range(X1 - 1, X0 - 1, -1):       # right to left: the pattern feeds itself
        a[Y0:Y1, x] = a[Y0:Y1, x + STEP]
    a[48:Y1, X0] = a[48:Y1, X0 + 1]           # no fence post's shadow right against the mound
    Image.fromarray(a, im.mode).save(os.path.join(PNG, f))
    print(f, 'wood pile gone')
