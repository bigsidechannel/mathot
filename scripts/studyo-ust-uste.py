"""Gerçek editörde Alt+Tık ile üst üste binen nesneleri sırayla seçme kontrolü."""
from pathlib import Path
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
expected = (
    "overlap_pick_ok cycle=1,2,3,1 hidden_skip=1 play_guard=1 "
    "empty_clear=1 clean=1"
)
res = subprocess.run(
    [str(editor), "--test-overlap-pick"],
    capture_output=True,
    text=True,
    check=True,
    timeout=30,
)
if expected not in res.stdout:
    raise RuntimeError(res.stdout + res.stderr)
print(expected)
