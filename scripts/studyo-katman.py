"""#75: 1000 nesnede arama, kilitli katman engeli, solo, örtüşen seçim ve katman kalıcılığı testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "katmanlar"
    r1 = subprocess.run([editor, "--test-layers-save", proj], capture_output=True, text=True, check=True, timeout=30)
    if "layers_save_ok search=777 locked_guard=1 solo=ok overlap=1,2,3,1" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run([editor, "--test-layers-reload", proj], capture_output=True, text=True, check=True, timeout=30)
    if "layers_reload_ok count=1000 order=0,1,2 locks=1,0,0 vis=1,1,0" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    print(f"layers_ok {r1.stdout.strip()} | {r2.stdout.strip()}")
