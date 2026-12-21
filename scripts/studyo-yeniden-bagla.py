"""#116: Özellikler panelinde eksik görsel bağlantısını tek tıkla yeniden bağlama."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-yeniden-bagla.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
repo = Path(__file__).resolve().parent.parent
png = repo / "tests" / "fixtures" / "images" / "red.png"
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "YenidenBagla"
    r1 = subprocess.run(
        [editor, "--test-rebind", proj, png],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "rebind_ok asset=assets/red.png undo=1 redo=1" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-rebind-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "rebind_reopen_ok asset=assets/red.png" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip())
