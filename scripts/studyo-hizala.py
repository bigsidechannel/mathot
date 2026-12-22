"""#120: Kutuyla çoklu seçim, fareyle toplu sürükleme ve Alt+L / Alt+T hizalama."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-hizala.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "KutuHizala"
    r1 = subprocess.run(
        [editor, "--test-marquee-align", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if (
        "marquee_align_ok box=2 drag=2 align_l=1 align_t=1 align_r=1 "
        "align_b=1 align_h=1 align_v=1 undo=1 redo=1"
        not in r1.stdout
    ):
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-marquee-align-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "marquee_align_reopen_ok aligned=1 locked_intact=1" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip())
