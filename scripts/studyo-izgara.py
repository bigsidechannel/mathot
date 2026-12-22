"""Gerçek editörde [ / ] ızgara adım boyutu seçimi ve Shift+Ok uyumu kontrolü."""
from pathlib import Path
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
expected = (
    "grid_step_ok sizes=0.50,1.00,2.00,0.25 nudge_1=1.00 nudge_025=0.25 "
    "clean=1"
)
res = subprocess.run(
    [str(editor), "--test-grid-step"],
    capture_output=True,
    text=True,
    check=True,
    timeout=30,
)
if expected not in res.stdout:
    raise RuntimeError(res.stdout + res.stderr)
print(expected)
