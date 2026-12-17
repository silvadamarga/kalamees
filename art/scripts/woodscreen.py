import numpy as np
from PIL import Image
from pix import Canvas
from ice import paste
SNOW_B = 52
w = np.array(Image.open('out/world_v4.png').convert('RGB'))
OFF = 40
cv = Canvas(seed=2); cv.a[:] = w[:, OFF:OFF + 320]
TREES = [(40, 'pine'), (82, 'spruce'), (122, 'birch'), (166, 'spruce'), (206, 'birch'), (250, 'spruce'), (290, 'spruce')]
for x, k in TREES:
    if x == 250:
        paste(cv, 'out/stump.png', x - OFF - 8, SNOW_B - 6); continue
    paste(cv, 'out/tree_%s.png' % k, x - OFF - 16, SNOW_B - 61)
# player chopping the birch at 206 from its left
paste(cv, 'out/chop_down.png', 206 - OFF - 26, SNOW_B - 31)
# sled behind with logs
sx = 206 - OFF - 50
paste(cv, 'src/sled_r.png', sx, SNOW_B - 6)
for k, (dx, dy) in enumerate(((2, -5), (5, -10))):
    paste(cv, 'out/i_log.png', sx + dx, SNOW_B - 6 + dy + 2)
cv.save('out/woods_screen.png')
Image.open('out/woods_screen.png').resize((960, 720), Image.NEAREST).save('/tmp/wsc.png')
