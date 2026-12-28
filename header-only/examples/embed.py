"""Pack the browser adapter and one WASI reactor into a local HTML file."""
import base64
import sys
from pathlib import Path

game, output = sys.argv[1:]
source = Path(__file__).parent
page = (source / "page.html").read_text()
view = (source / game / "view.js").read_text()
module = base64.b64encode(Path(output).with_suffix(".wasm").read_bytes()).decode("ascii")
Path(output).write_text(page.replace("/* VIEW */", view).replace("WASM_BYTES", module))
