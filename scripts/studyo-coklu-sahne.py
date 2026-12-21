"""#104: Proje içinde yeni sahne oluşturma, korumalı geçiş ve yeni süreçte yeniden açma."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-coklu-sahne.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "IkiSahne"
    r1 = subprocess.run(
        [editor, "--test-multi-scene", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "multi_scene_ok scenes=2 s1_nodes=1 s2_nodes=2" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-multi-scene-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip())
