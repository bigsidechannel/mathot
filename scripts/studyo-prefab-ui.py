"""#125: Gerçek editörde Prefab kaydetme (PREFAB_SAVE) ve yerleştirme (PREFAB_PLACE)."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-prefab-ui.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "PrefabUI"
    r1 = subprocess.run(
        [editor, "--test-prefab-ui", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "prefab_ui_ok saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 redo=1 atomic=1 s2=1" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-prefab-ui-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if (
        "prefab_ui_reopen_ok count=3 refs=1 synced=2.40 kept=1.00 undo=1 "
        "redo=1 reset=2.40 detach=1 s2_sync=2.40 broken_jump=1"
        not in r2.stdout
    ):
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip())
