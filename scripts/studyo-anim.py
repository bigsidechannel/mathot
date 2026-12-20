"""Animasyon zaman çizelgesi düzenleme, kaydet/yeniden aç ve #30 eşleşme testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as directory:
    subprocess.run([editor, "--test-anim-save"], cwd=directory, check=True, timeout=30)
    if not (Path(directory) / "editor_scene.mtscene.anim").exists():
        raise RuntimeError("Zaman çizelgesi dosyası yazılmadı")
    subprocess.run([editor, "--test-anim-reload"], cwd=directory, check=True, timeout=30)
print("Animasyon zaman çizelgesi, yeni süreçte açma ve #30 eşleşmesi doğrulandı.")
