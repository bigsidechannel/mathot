"""#77: Bölüm kamerası ölü bölge, harita sınırı, süreli geçiş, yarıda kesme ve iki en-boy oranı testi."""
from pathlib import Path
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
r = subprocess.run([editor, "--test-camera"], capture_output=True, text=True, check=True, timeout=30)
if "camera_ok deadzone=(0,0)->(2,1) clamp=(4.0,3.5) blend=(3.0,1.0) abort=(-2.0,0.5) aspects=16:9+4:3" not in r.stdout:
    raise RuntimeError(r.stdout + r.stderr)
print(r.stdout.strip())
