"""#106: Alt varlık rafında gerçek zamanlı ad araması ve aynı adlı dosyalarda göreli yol."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-varlik-arama.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
repo = Path(__file__).resolve().parent.parent
png = repo / "tests" / "fixtures" / "images" / "red.png"
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "VarlikArama"
    r = subprocess.run(
        [editor, "--test-asset-search", proj, png],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "asset_search_ok matches=2 dup=relative cleared=1" not in r.stdout:
        raise RuntimeError(r.stdout + r.stderr)
    print(r.stdout.strip())
