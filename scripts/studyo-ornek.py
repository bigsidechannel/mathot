"""Boş projeden kendi test varlıklarıyla kodsuz oynanabilir 2D örnek testi."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
fixtures = Path(__file__).resolve().parents[1] / "tests/fixtures"
red = fixtures / "images/red.png"
green = fixtures / "images/green.png"
wav = fixtures / "audio/tone.wav"


def run_editor(mode, proj, *files):
    result = subprocess.run(
        [editor, mode, proj, *files],
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
        capture_output=True, text=True, timeout=30,
    )
    if result.returncode:
        raise RuntimeError(f"{mode} ({result.returncode})\n{result.stdout}\n{result.stderr}")
    expected = "nocode_play" if mode == "--test-nocode-play" else "nocode_build"
    line, = [line for line in result.stdout.splitlines() if line.startswith(expected + " ")]
    return line.split(" ", 1)[1]


def snapshot(proj):
    return {path.relative_to(proj): path.read_bytes()
            for path in proj.rglob("*") if path.is_file()}


with tempfile.TemporaryDirectory() as root_str:
    reference = None
    for size, option in [(1360, "--test-nocode-build"), (960, "--test-nocode-build-compact")]:
        proj = Path(root_str) / str(size) / "Kodsuz Örnek"
        proj.parent.mkdir()
        created = run_editor(option, proj, red, green, wav)
        saved = snapshot(proj)
        reopened = run_editor("--test-nocode-play", proj / "project.mtproj")
        if created != reopened or snapshot(proj) != saved:
            raise RuntimeError(f"{size} px yeniden açma sonrasında sonuç veya dosyalar değişti")
        if reference is not None and reference != saved:
            raise RuntimeError("Dar ve normal pencerede kaydedilen projeler farklı")
        reference = saved
        print(f"nocode_ok nocode_play {reopened} width={size}")
