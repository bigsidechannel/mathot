"""#121: Sahne ağacında nesne kilitleme (LOCK_NODE) ve Ctrl+L doğrulaması."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-kilit.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "Kilit"
    r = subprocess.run(
        [editor, "--test-lock-node", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    want = "lock_node_ok locked=1 guard_del=1 guard_move=1 guard_rot=1 play_guard=1 unlocked_move=1"
    if want not in r.stdout:
        raise RuntimeError(r.stdout + r.stderr)
    print(r.stdout.strip())
