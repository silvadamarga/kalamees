#!/usr/bin/env python3
"""Put the wasm (base64) into the shell page to make one self-contained index.html.
With web/sw.js and its output too, both get the same build id, so an open page can see that a newer one is out."""
import base64
import hashlib
import os
import sys

shell, wasm, out = sys.argv[1:4]
sw = sys.argv[4:6]
html = open(shell).read()
b = base64.b64encode(open(wasm, 'rb').read()).decode()
assert '__WASM_BASE64__' in html
html = html.replace('__WASM_BASE64__', b)
if '__BOTRUN__' in html:              # dev/bot.html: its runner is a file of its own, tools/bot.mjs uses it too
    html = html.replace('__BOTRUN__', open(os.path.join(os.path.dirname(shell), 'botrun.js')).read())
if sw:
    js = open(sw[0]).read()
    assert '__BUILD__' in html and '__BUILD__' in js
    build = hashlib.sha256((html + js).encode()).hexdigest()[:12]
    html = html.replace('__BUILD__', build)
    open(sw[1], 'w').write(js.replace('__BUILD__', build))
open(out, 'w').write(html)
