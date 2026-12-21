"""#100: Editörden tek düğmeyle bağımsız oyun paketi üretme ve temiz dizinde oynatma."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-paketle-editor.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
repo = Path(__file__).resolve().parent.parent
red = repo / "tests/fixtures/images/red.png"
green = repo / "tests/fixtures/images/green.png"
wav = repo / "tests/fixtures/audio/tone.wav"
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj = root / "oyun_projesi"
    out_pkg = root / "paket_cikti"
    clean_dir = root / "temiz_sistem" / "oyun"

    subprocess.run(
        [editor, "--test-nocode-build", proj, red, green, wav],
        env=env, check=True, timeout=30,
    )
    res = subprocess.run(
        [editor, "--test-export-game", proj, out_pkg],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "export_game_ok files=6 guard=preserved" not in res.stdout:
        raise RuntimeError(res.stdout + res.stderr)

    # Paketi bambaşka temiz dizine taşı ve özgün projeyi sil.
    clean_dir.parent.mkdir(parents=True, exist_ok=True)
    shutil.move(str(out_pkg), str(clean_dir))
    shutil.rmtree(proj)

    launcher = clean_dir / ("oyna.bat" if os.name == "nt" else "oyna.sh")
    play = subprocess.run(
        [str(launcher), "--smoke-frames", "5"],
        cwd=clean_dir.parent, env=env, capture_output=True, text=True,
        check=True, timeout=30,
    )
    if "PLAYER_PROJECT_OK nodes=2 rules=4 frames=5" not in play.stdout:
        raise RuntimeError(play.stdout + play.stderr)

print("editor_export_game_ok moved_clean=1 PLAYER_PROJECT_OK")
