"""#101: Sahne ağacında ad araması ve aynı adlı nesneleri sırayla seçme."""
from pathlib import Path
import os
import subprocess
import sys

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-agac.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
res = subprocess.run(
    [editor, "--test-tree-search"],
    env=env, capture_output=True, text=True, check=True, timeout=30,
)
if "tree_search_ok matches=2" not in res.stdout:
    raise RuntimeError(res.stdout + res.stderr)
print(res.stdout.strip())
