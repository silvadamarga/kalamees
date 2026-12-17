import sys, glob, numpy as np
from PIL import Image
d = sys.argv[1]
for f in sorted(glob.glob(d + '/*.rgba')):
    a = np.frombuffer(open(f, 'rb').read(), np.uint8).reshape(240, 320, 4)
    Image.fromarray(a[..., :3]).resize((640, 480), Image.NEAREST).save(f[:-5] + '.png')
