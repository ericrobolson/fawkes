from base64 import b64encode
from pathlib import Path

source = Path(__file__).parent
out = Path("zig-out")
html = (source / "index.html").read_text()
for name in ("scene.js", "game.js"):
    html = html.replace(f'<script src="{name}"></script>', "<script>" + (source / name).read_text() + "</script>")
wasm = b64encode((out / "combat.wasm").read_bytes()).decode("ascii")
(out / "combat.html").write_text(html.replace("COMBAT_WASM", wasm))
