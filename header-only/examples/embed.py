"""Pack the browser adapter and one WebAssembly module into a local HTML file."""
import base64
import sys
from pathlib import Path

game, output = sys.argv[1:3]
language = sys.argv[3] if len(sys.argv) > 3 else "C++20"
source = Path(__file__).parent
page = (source / "page.html").read_text().replace("C++20 · WebAssembly", f"{language} · WebAssembly")
view = (source / game / "view.js").read_text()
module = base64.b64encode(Path(output).with_suffix(".wasm").read_bytes()).decode("ascii")
Path(output).write_text(page.replace("/* VIEW */", view).replace("WASM_BYTES", module))
