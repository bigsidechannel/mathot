"""Masaüstü editöründe bozuk PNG, içe aktarma, ses ve kayıt turunu sına."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

fixtures = Path(__file__).resolve().parents[1] / "tests/fixtures"
image = fixtures / "images/red.png"
audio = fixtures / "audio/tone.wav"
with tempfile.TemporaryDirectory() as directory:
    project = Path(directory)
    assets = project / "assets"
    assets.mkdir()
    (assets / "bad.png").write_bytes(image.read_bytes()[:33])
    subprocess.run(
        [Path(sys.argv[1]).resolve(), "--test-media", image, audio],
        cwd=project, env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
        check=True, timeout=30,
    )
    for source in (image, audio):
        if source.read_bytes() != (assets / source.name).read_bytes():
            raise RuntimeError(source.name)
    if b"assets/red.png" not in (project / "editor_scene.mtscene").read_bytes():
        raise RuntimeError("Görsel bağlantısı kaydedilmedi")
print("PNG, WAV ve sahne bağlantısı doğrulandı.")
