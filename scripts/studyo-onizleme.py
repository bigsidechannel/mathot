"""20 tur oynat/duraklat/tek adım/durdur ve kaynak sayısı karşılaştırma testi."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
wav = Path(__file__).resolve().parents[1] / "tests/fixtures/audio/tone.wav"
with tempfile.TemporaryDirectory() as directory:
    subprocess.run(
        [editor, "--test-preview", wav],
        cwd=directory,
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
        check=True,
        timeout=60,
    )
print("20 tur oynatma, duraklatma, tek adım ve kaynak sabitliği doğrulandı.")
