"""#71: Paylaşılan nesne grupları (prefab), yerel farklılık, kopuk/döngü tanısı ve iki sahne testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "prefab_proje"
    r1 = subprocess.run([editor, "--test-prefab-build", proj], capture_output=True, text=True, check=True, timeout=30)
    if "prefab_build_ok errs=2 diag0=10 diag1=11" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run([editor, "--test-prefab-verify", proj], capture_output=True, text=True, check=True, timeout=30)
    if "prefab_verify_ok s1_scale=1.50 s2_scale=2.50 asset=goal" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(f"prefab_ok {r1.stdout.strip()} | {r2.stdout.strip()}")
