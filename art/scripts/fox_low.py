"""people/fox_trot.png with the head carried low (Silver, Dec 29: posture only, the same fox). Starts from the strip as it
was in commit fa6498d, so it can be run again. Run from the repo root, then art/export.py."""
import io
import subprocess
import numpy as np
from PIL import Image

NAME, N, NECK, HEAD_H, DOWN = 'art/png/people/fox_trot.png', 12, 26, 12, 3
a = np.array(Image.open(io.BytesIO(subprocess.check_output(['git', 'show', 'fa6498d:' + NAME]))).convert('RGBA'))
w = a.shape[1] // N
for i in range(N):
    fr = a[:, i * w:i * w + w]
    head = fr[:HEAD_H, NECK:].copy()
    fr[:10, NECK - 1:] = 0
    at = fr[DOWN:DOWN + HEAD_H, NECK:]
    at[head[..., 3] > 0] = head[head[..., 3] > 0]
Image.fromarray(a).save(NAME)
