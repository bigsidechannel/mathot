"""#80: Çoklu dil, eksik çeviri bildirimi, uzun metin taşması, kumanda odağı ve yazı ölçeği testi."""
from pathlib import Path
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
r = subprocess.run([editor, "--test-i18n-ui"], capture_output=True, text=True, check=True, timeout=30)
if "i18n_ui_ok tr=Oyna en=Play missing=(screen=AnaMenu key=menu.credits lang=en)" not in r.stdout:
    raise RuntimeError(r.stdout + r.stderr)
print(r.stdout.strip())
