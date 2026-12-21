"""#124: Editörde F1 canlı performans ve sahne istatistik göstergesi (HUD)."""
from pathlib import Path
import os
import subprocess
import sys

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-perf-hud.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

r = subprocess.run(
    [editor, "--test-perf-hud"],
    env=env, capture_output=True, text=True, check=True, timeout=30,
)
if "perf_hud_ok toggle=1 play=1 clean=1" not in r.stdout:
    raise RuntimeError(r.stdout + r.stderr)
print(r.stdout.strip())
