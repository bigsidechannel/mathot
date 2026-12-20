"""Kaydedilmemiş değişiklikleri kapatma, Esc, yükleme ve proje geçişinde koruma."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj_a = root / "Proje A"
    proj_b = root / "Proje B"
    subprocess.run(
        [editor, "--test-guard", proj_a, proj_b],
        check=True,
        timeout=30,
    )
print("Kapatma, Esc, yükleme, proje geçişi, yazma hatası ve geri alma koruması doğrulandı.")
