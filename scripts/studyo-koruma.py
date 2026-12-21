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
    files = [proj_b / f"scenes/main.mtscene.{ext}" for ext in ("tiles", "anim", "fx")]
    saved = {path: path.read_bytes() for path in files}
    subprocess.run(
        [editor, "--test-guard-reopen", proj_b / "project.mtproj"],
        check=True,
        timeout=30,
    )
    for path, content in saved.items():
        if path.read_bytes() != content:
            raise SystemExit(f"Yeniden açmada dosya değişti {path.name}")
print("Sahne, kural, karo, animasyon ve efekt koruması ile yeni süreçte yükleme doğrulandı.")
