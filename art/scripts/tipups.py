import numpy as np
from PIL import Image
from pix import Canvas
from ice import tipup
KEY = (255, 0, 255)
for up in (False, True):
    cv = Canvas(w=26, h=60); cv.a[:] = KEY
    tipup(cv, 11, up)
    a = cv.a[22:53]
    rgba = np.zeros(a.shape[:2] + (4,), np.uint8); rgba[..., :3] = a
    rgba[..., 3] = np.where((a == KEY).all(-1), 0, 255)
    Image.fromarray(rgba, 'RGBA').save('out/tipup_%s.png' % ('up' if up else 'down'))
print('ok')
