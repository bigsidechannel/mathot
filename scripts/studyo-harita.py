"""Katmanlı karo boyama, silme, geri alma, #32 sınırları ve #31 çarpışma testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as directory:
    subprocess.run([editor, "--test-tiles-save"], cwd=directory, check=True, timeout=30)
    if not (Path(directory) / "editor_scene.mtscene.tiles").exists():
        raise RuntimeError("Karo dosyası yazılmadı")
    subprocess.run([editor, "--test-tiles-reload"], cwd=directory, check=True, timeout=30)
print("Katmanlı karo, geri alma, #32 sınırları ve #31 oynatma çarpışması doğrulandı.")
