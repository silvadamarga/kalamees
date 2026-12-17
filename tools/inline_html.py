#!/usr/bin/env python3
"""Put the wasm (base64) into the shell page to make one self-contained index.html."""
import base64
import sys

shell, wasm, out = sys.argv[1:4]
html = open(shell).read()
b = base64.b64encode(open(wasm, 'rb').read()).decode()
assert '__WASM_BASE64__' in html
open(out, 'w').write(html.replace('__WASM_BASE64__', b))
