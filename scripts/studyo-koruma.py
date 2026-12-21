"""Kaydedilmemiş değişiklikleri kapatma, Esc, yükleme ve proje geçişinde koruma."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
for flag in ("--test-guard", "--test-guard-compact"):
    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj_a = root / "Proje A"
        proj_b = root / "Proje B"
        subprocess.run(
            [editor, flag, proj_a, proj_b],
            check=True,
            timeout=30,
        )
        files_b = [
            proj_b / f"scenes/main.mtscene.{ext}" for ext in ("tiles", "anim", "fx")
        ]
        saved_b = {path: path.read_bytes() for path in files_b}
        subprocess.run(
            [editor, "--test-guard-reopen", proj_b / "project.mtproj"],
            check=True,
            timeout=30,
        )
        for path, content in saved_b.items():
            if path.read_bytes() != content:
                raise SystemExit(f"Yeniden açmada dosya değişti {path.name}")
        files_a = [proj_a / "scenes/main.mtscene"] + [
            proj_a / f"scenes/main.mtscene.{ext}"
            for ext in ("tiles", "rules", "anim", "fx")
        ]
        saved_a = {path: path.read_bytes() for path in files_a}
        subprocess.run(
            [editor, "--test-guard-reopen", proj_a / "project.mtproj"],
            check=True,
            timeout=30,
        )
        for path, content in saved_a.items():
            if path.read_bytes() != content:
                raise SystemExit(f"Yeniden açmada dosya değişti {path.name}")
print("Sahne, kural, karo, animasyon, efekt ve çoklu dosya atomik koruması iki boyutta ve yeni süreçte doğrulandı.")
