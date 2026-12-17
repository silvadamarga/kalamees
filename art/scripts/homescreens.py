import numpy as np
from PIL import Image
from pix import Canvas
from ice import paste
OFF = 267
for name, srcf, player in (('bunker_cook', 'out/world_v4.png', True), ('bunker_cold', 'out/world_v4_cold.png', False)):
    w = np.array(Image.open(srcf).convert('RGB'))
    cv = Canvas(seed=1); cv.a[:] = w[:, OFF:OFF + 320]
    if player:
        paste(cv, 'src/player_l.png', 398 - OFF - 6, 152 - 28)
        paste(cv, 'src/sled_r.png', 432 - OFF, 52 - 6)
    cv.save('out/%s.png' % name)
Image.open('out/bunker_cook.png').resize((960, 720), Image.NEAREST).save('/tmp/bc.png')
