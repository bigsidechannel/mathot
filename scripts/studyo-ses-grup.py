"""#79: Ses grupları, solo, diyalog ducking, bölüm geçişi ve sessiz/çıkış aygıtı testi."""
from pathlib import Path
import os
import subprocess
import sys

editor = Path(sys.argv[1]).resolve()
repo = Path(__file__).resolve().parents[1]
wav = repo / "tests/fixtures/audio/tone.wav"

# 1. Sessiz / aygıtsız ortam
r_silent = subprocess.run(
    [editor, "--test-audio-groups", wav],
    env={**os.environ, "SDL_AUDIO_DRIVER": "invalid_none"},
    capture_output=True, text=True, check=True, timeout=30,
)
if "audio_groups_ok solo_sfx=0.90 duck_music=0.20->0.80 transition_voices=0 device_ready=0" not in r_silent.stdout:
    raise RuntimeError(r_silent.stdout + r_silent.stderr)

# 2. Sanal ses çıkışı (dummy)
r_dummy = subprocess.run(
    [editor, "--test-audio-groups", wav],
    env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
    capture_output=True, text=True, check=True, timeout=30,
)
if "audio_groups_ok solo_sfx=0.90 duck_music=0.20->0.80 transition_voices=0 device_ready=1" not in r_dummy.stdout:
    raise RuntimeError(r_dummy.stdout + r_dummy.stderr)

print(f"audio_ok silent=({r_silent.stdout.strip()}) | dummy=({r_dummy.stdout.strip()})")
