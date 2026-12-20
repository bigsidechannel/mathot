"""Parçacık ömrü, ses seviyesi, HUD hizalama ve ses aygıtsız açılış testi."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as directory:
    subprocess.run([editor, "--test-fx-save"], cwd=directory, check=True, timeout=30)
    if not (Path(directory) / "editor_scene.mtscene.fx").exists():
        raise RuntimeError("Efekt ayar dosyası yazılmadı")
    # İkinci süreç ses aygıtı olmadan (geçersiz sürücü) açılır.
    subprocess.run(
        [editor, "--test-fx-reload"],
        cwd=directory,
        env={**os.environ, "SDL_AUDIO_DRIVER": "invalid_none"},
        check=True,
        timeout=30,
    )
print("Efekt ömrü, ses seviyesi, HUD hizalama, #33/#34 ve ses aygıtsız açılış doğrulandı.")
