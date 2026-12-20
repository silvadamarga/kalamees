"""The radio room's chair (Silver, Dec 20: "a place to sit in the radio room"): a little wooden
chair with its back to the right, so the angler sits facing the radio. Drawn over the room's old
stool at run time, before the angler. 13 x 27, anchor (6, 26) = floor row.
Writes art/png/chair.png."""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, '..', 'png')
C = {'.': None, 'M': '#4a2f22', 'T': '#b07a45', 'F': '#7a4a2c', 'D': '#5c3820', 'R': '#8f3a2a', 'r': '#b8553a'}
ROWS = [
    '..........MM.',
    '.........MTM.',
    '.........MTFM',
    '.........MFFM',
    '.........MTFM',
    '.........MMMM',
    '.........MTFM',
    '.........MFFM',
    '.........MMMM',
    '.........MTFM',
    '.........MFDM',
    '.........MFDM',
    '.........MFDM',
    '.........MFDM',
    'MMMMMMMMMMFDM',
    'MRrRrRrRrRMDM',
    'MTTTTTTTTTTTM',
    'MFFFFFFFFFFFM',
    '.MDMMMMMMMMDM',
    '.MDM.....MDM.',
    '.MDM.....MDM.',
    '.MDMMMMMMMDM.',
    '.MDM.....MDM.',
    '.MDM.....MDM.',
    '.MDM.....MDM.',
    '.MDM.....MDM.',
    '.MMM.....MMM.',
]
a = np.zeros((len(ROWS), len(ROWS[0]), 4), np.uint8)
for y, r in enumerate(ROWS):
    assert len(r) == len(ROWS[0]), y
    for x, ch in enumerate(r):
        if C[ch]:
            a[y, x] = [int(C[ch][i:i + 2], 16) for i in (1, 3, 5)] + [255]
Image.fromarray(a).save(os.path.join(PNG, 'chair.png'))
print('chair.png', a.shape[1], 'x', a.shape[0])
