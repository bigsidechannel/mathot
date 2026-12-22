"""#118: Gerçek editörde çoklu seçim (Ctrl+A, Shift+tık), toplu taşıma ve silme."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-coklu-islem.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "CokluIslem"
    r1 = subprocess.run(
        [editor, "--test-multi-ops", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if (
        "multi_ops_ok sel=2 move=1 hide=2 lock=2 play_guard=1 del=2 undo=1 "
        "redo=1"
        not in r1.stdout
    ):
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-multi-ops-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "multi_ops_reopen_ok count=2" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip())
