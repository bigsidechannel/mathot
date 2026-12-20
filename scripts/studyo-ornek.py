"""Boş projeden kendi test varlıklarıyla kodsuz oynanabilir 2D örnek testi."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
fixtures = Path(__file__).resolve().parents[1] / "tests/fixtures"
red = fixtures / "images/red.png"
green = fixtures / "images/green.png"
wav = fixtures / "audio/tone.wav"

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "Kodsuz Örnek"
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    r1 = subprocess.run(
        [editor, "--test-nocode-build", proj, red, green, wav],
        env=env,
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    bline = [l for l in r1.stdout.splitlines() if l.startswith("nocode_build")][0]
    r2 = subprocess.run(
        [editor, "--test-nocode-play", proj / "project.mtproj"],
        env=env,
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    pline = [l for l in r2.stdout.splitlines() if l.startswith("nocode_play")][0]
    if bline.split()[1:] != pline.split()[1:]:
        raise RuntimeError(f"Yeniden açılış akışı farklı: {bline} != {pline}")
    print(f"nocode_ok {pline}")
