"""#81: Küçük/büyük harita görünürlük kırpma, p95, bölge sınırı karo sayımı ve bellek dönüşü testi."""
from pathlib import Path
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
r = subprocess.run([editor, "--test-map-perf"], capture_output=True, text=True, check=True, timeout=30)
if "map_perf_ok" not in r.stdout or "missing=0 dup=0" not in r.stdout:
    raise RuntimeError(r.stdout + r.stderr)
print(r.stdout.strip())
