"""Özellik paneli, hiyerarşi, geçersiz girdi reddi ve yeni süreçte açma testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as directory:
    project = Path(directory)
    subprocess.run(
        [editor, "--test-inspector-save"],
        cwd=project,
        check=True,
        timeout=30,
    )
    scene_file = project / "editor_scene.mtscene"
    if not scene_file.exists():
        raise RuntimeError("Sahne dosyası oluşturulmadı")
    subprocess.run(
        [editor, "--test-inspector-reload"],
        cwd=project,
        check=True,
        timeout=30,
    )
print("Panel, hiyerarşi, reddetme ve yeni süreçte açma doğrulandı.")
