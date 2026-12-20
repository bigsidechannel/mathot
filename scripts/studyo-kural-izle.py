"""#78: Kural izleme, olayda duraklatma, tek eylem vurgulama, zincir kaynağı ve izleme eşliği testi."""
from pathlib import Path
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
r = subprocess.run([editor, "--test-rule-debug"], capture_output=True, text=True, check=True, timeout=30)
if "rule_debug_ok parity_x=3.00 score=10" not in r.stdout or "changed=score:0->10" not in r.stdout:
    raise RuntimeError(r.stdout + r.stderr)
print(r.stdout.strip())
