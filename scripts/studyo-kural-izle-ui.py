"""#129: Gerçek editörde F4 / İzle canlı kural izleyici ve tek adım doğrulaması."""
from pathlib import Path
import os
import subprocess
import sys

if len(sys.argv) != 2:
    sys.exit(
        "Kullanım: python3 scripts/studyo-kural-izle-ui.py build-gpu/mathot-editor"
    )

editor = Path(sys.argv[1]).resolve(strict=True)
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

r = subprocess.run(
    [editor, "--test-rule-trace-ui"],
    env=env,
    capture_output=True,
    text=True,
    check=True,
    timeout=30,
)
if "rule_trace_ui_ok parity=1 move=1 score=1 step=1 clean=1" not in r.stdout:
    raise RuntimeError(r.stdout + r.stderr)
print(r.stdout.strip())
