from pathlib import Path
import os
import subprocess
import tempfile


def play(data):
    return subprocess.run(["zig-out/bin/play"], input=data, text=True, check=True,
                          capture_output=True).stdout


if os.environ["GAME"] == "combat-sandbox":
    output = play("1\n1\n" + Path("tests/attack.txt").read_text())
    assert "Rejected" in output and output.count("EntityKilled") == 1
    assert output.count("amount=10") == 2 and "amount=5" in output
    assert "phase=Over" in output and "No actions available" in output
else:
    script = Path("tests/match.txt").read_text()
    result = play("bad\n1\n4\n1\n2\n1\n3\nrestart\n" + script)
    assert "Invalid input" in result and result.count("Rejected") == 2
    assert result.count("RoundResolved") == 2 and "MatchEnded winner=OneWins" in result
    assert "scoreOne=2 scoreTwo=0" in result
    assert "Recorded" in play("2\n3\n") and "RoundResolved" not in play("2\n3\n")
with tempfile.TemporaryDirectory(dir=".") as out:
    target = Path(out) / "src/game.cpp"
    target.parent.mkdir()
    target.write_text("authored")
    run = subprocess.run(["python3", "scripts/generate.py"], env=dict(os.environ, OUTPUT=out),
                         capture_output=True)
    assert run.returncode and b"refusing" in run.stderr and target.read_text() == "authored"
print("CLI and output safety passed")

with tempfile.TemporaryDirectory(dir=".") as out:
    env = dict(os.environ, OUTPUT=out)
    subprocess.run(["python3", "scripts/generate.py"], env=env, check=True)
    path = Path(out) / "include/game.hpp"
    path.write_text("modified")
    run = subprocess.run(["python3", "scripts/generate.py"], env=env, capture_output=True)
    assert run.returncode and b"refusing" in run.stderr and path.read_text() == "modified"
