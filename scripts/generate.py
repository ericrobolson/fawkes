"""Publish only known, unmodified compiler products."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

legacy_paths = ("include/game.hpp", "src/game.cpp", "tests.hpp")
paths = (*legacy_paths, "include/game_json.hpp")
game = os.environ["GAME"]
if not re.fullmatch("[a-zA-Z0-9-]+", game) or "SPEC" in os.environ:
    sys.exit("Use GAME=<example name> only")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(root):
    manifest = root / "manifest.json"
    for name in (*paths, "manifest.json"):
        path = root / name
        if path.is_symlink() or path.parent.is_symlink():
            sys.exit(f"refusing symlink {path}")
    owned = {}
    if manifest.exists():
        doc = json.loads(manifest.read_text())
        # Accept the original three-file layout on upgrade. A pre-existing
        # game_json.hpp still needs its own verified hash to be replaced.
        if (doc.get("generator") != "gamec/1" or not isinstance(doc.get("files"), dict)
                or set(doc["files"]) not in (set(legacy_paths), set(paths))):
            sys.exit(f"foreign manifest {manifest}")
        owned = doc["files"]
    for name in paths:
        path = root / name
        if path.exists() and digest(path) != owned.get(name):
            sys.exit(f"refusing to overwrite {path}")
    return owned


if "--clean" in sys.argv:
    root = Path("generated") / game
    if root.is_symlink() or root.parent.is_symlink():
        sys.exit("unsafe generated root")
    for name in verify(root):
        (root / name).unlink(missing_ok=True)
    (root / "manifest.json").unlink(missing_ok=True)
    sys.exit()

root = Path(os.environ["OUTPUT"])
if not os.environ["OUTPUT"] or root.is_symlink():
    sys.exit("invalid OUTPUT")
root.mkdir(parents=True, exist_ok=True)
verify(root)
with tempfile.TemporaryDirectory(dir=root) as temp:
    stage = Path(temp).resolve()
    for folder in ("include", "src"):
        (stage / folder).mkdir()
    subprocess.run(["sbcl", "--dynamic-space-size", "3072", "--script", "compiler/cli.lisp"],
                   env=dict(os.environ, STAGE=str(stage)), check=True)
    subprocess.run(["clang-format", "-style=file:.clang-format", "-i",
                    *(stage / p for p in paths)], check=True)
    name, version = (stage / "schema").read_text().split()
    manifest = dict(generator="gamec/1", game=name, schema=int(version),
                    files={p: digest(stage / p) for p in paths})
    (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    verify(root)
    for name in (*paths, "manifest.json"):
        dest = root / name
        dest.parent.mkdir(exist_ok=True)
        if not dest.exists() or digest(dest) != digest(stage / name):
            (stage / name).replace(dest)
