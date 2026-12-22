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
    want = "lock_node_ok locked=1 guard_del=1 guard_move=1 guard_rot=1 play_guard=1 unlocked_move=1 dirty=1 atomic=1"
    if want not in r.stdout:
        raise RuntimeError(r.stdout + r.stderr)
    r2 = subprocess.run(
        [editor, "--test-lock-node-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    want2 = "lock_node_reopen_ok locked=1 guard=1"
    if want2 not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r.stdout.strip() + " | " + r2.stdout.strip())
