"""#70: Çoklu seçim, ekleme/çıkarma, kilitli/gizli kuralları, hizalama ve tek işlem geri al/yinele testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "coklu"
    r1 = subprocess.run([editor, "--test-multi-save", proj], capture_output=True, text=True, check=True, timeout=30)
    if "multi_save_ok count=3 x=0.25" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run([editor, "--test-multi-reload", proj], capture_output=True, text=True, check=True, timeout=30)
    if "multi_reload_ok ids=1..5 parent=2->1 x=0.25 gap=1.00 locked_x=0.50 hidden_x=0.50" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(f"multi_ok {r1.stdout.strip()} | {r2.stdout.strip()}")
