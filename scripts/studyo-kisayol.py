"""#111: Seçili nesne için H görünürlük ve R / Shift+R 15° döndürme kısayolları."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-kisayol.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "Kisayol"
    r1 = subprocess.run(
        [editor, "--test-quick-keys", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "quick_keys_ok visible=0 deg=0 scale=1.0 undo=1 redo=1" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-quick-keys-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "quick_keys_reopen_ok visible=0 deg=0 scale=1.0 focus=1" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip())
