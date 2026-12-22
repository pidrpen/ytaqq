"""Generate one self-contained Windows RCDATA payload. No network or node at build time."""
from pathlib import Path
import base64
import gzip
import hashlib
import html

ROOT = Path(__file__).resolve().parent
wasm = (ROOT / 'sculta.wasm').read_bytes()
if hashlib.sha256(wasm).hexdigest() != '480b64e43733e04c195a6591792a0e42acb9086bc082c122cec5c95818f7b7f9':
    raise SystemExit('Unexpected sculta-3d 0.4.7 WebAssembly binary')

def read(name):
    return (ROOT / name).read_text(encoding='utf-8')

page = (read('page.html')
        .replace('@@LICENSE@@', html.escape(read('LICENSE')))
        .replace('@@ENGINE@@', read('edge.mjs'))
        .replace('@@VIEW@@', read('view.mjs'))
        .replace('@@WASM@@', base64.b64encode(gzip.compress(wasm, compresslevel=9, mtime=0)).decode('ascii')))
if '@@' in page or page.count('</script>') != 1:
    raise SystemExit('Incomplete 3D resource')
(ROOT.parent / 'drawing3d.bundle').write_bytes(page.encode('utf-8'))
