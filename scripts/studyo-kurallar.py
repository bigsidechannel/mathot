"""Girdiyle hareket, temasla ses, süreyle sahne geçişi ve hatalı kural testi."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
wav = Path(__file__).resolve().parents[1] / "tests/fixtures/audio/tone.wav"
with tempfile.TemporaryDirectory() as directory:
    subprocess.run(
        [editor, "--test-rules", wav],
        cwd=directory,
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
        check=True,
        timeout=30,
    )
print("Girdi/temas/zamanlayıcı kuralları ile kopuk/geçersiz/döngü tanısı doğrulandı.")
