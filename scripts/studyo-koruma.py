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
    tiles = proj_b / "scenes/main.mtscene.tiles"
    saved = tiles.read_bytes()
    subprocess.run(
        [editor, "--test-guard-reopen", proj_b / "project.mtproj"],
        check=True,
        timeout=30,
    )
    if tiles.read_bytes() != saved:
        raise SystemExit("Yeniden açma kayıtlı karo dosyasını değiştirdi.")
print("Sahne, kural ve karo koruması, yazma hatası, geri alma ve yeni süreçte çarpışma doğrulandı.")
