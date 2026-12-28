"""Run the local battle with a real browser clock and collect the completed CSV."""
import os
from pathlib import Path
import subprocess
import tempfile

page = Path("tests/bench_rts.html").resolve().as_uri()
with tempfile.TemporaryDirectory() as profile, tempfile.TemporaryFile(mode="w+") as log:
    command = [os.environ.get("CHROME", "google-chrome"), "--headless",
               "--allow-file-access-from-files", "--enable-logging=stderr",
               "--window-size=1200,1100", f"--user-data-dir={profile}", page]
    with subprocess.Popen(command, stderr=log) as browser:
        try:
            browser.wait(timeout=45)
        except subprocess.TimeoutExpired:
            browser.terminate()
    log.seek(0)
    for line in log:
        if "FRONTLINE " in line and " END" in line:
            print(line.split("FRONTLINE ")[1].split(" END")[0].replace(";", "\n"))
            break
    else:
        log.seek(0)
        raise SystemExit("Benchmark failed\n" + log.read()[-1200:])
