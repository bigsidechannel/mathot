"""#73 teknik hazırlık: iki sahneli (menü + bölüm) örnek paketleme ve iki platform kontrolü."""
from pathlib import Path
import os
import subprocess
import sys
import tarfile
import tempfile
import zipfile

editor = Path(sys.argv[1]).resolve()
player = Path(sys.argv[2]).resolve()
win_player = Path(sys.argv[3]).resolve() if len(sys.argv) > 3 else None
win_sdl = Path(sys.argv[4]).resolve() if len(sys.argv) > 4 else None

repo = Path(__file__).resolve().parents[1]
packager = repo / "scripts/oyun-paketle.py"
fixtures = repo / "tests/fixtures"
version = (repo / "VERSION").read_text(encoding="utf-8").strip()

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj = root / "iki-sahneli-ornek"
    dist = root / "dist"
    clean = root / "temiz"
    clean.mkdir()
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}

    # 1. Temel oynanabilir sahne (main) + ikinci sahne (level2) oluştur
    subprocess.run(
        [
            editor,
            "--test-nocode-build",
            proj,
            fixtures / "images/red.png",
            fixtures / "images/green.png",
            fixtures / "audio/tone.wav",
        ],
        env=env,
        check=True,
        timeout=30,
    )
    # İkinci sahneyi (bölüm) kopyalayıp menü -> bölüm iki sahneli yapı kur
    (proj / "scenes/level2.mtscene").write_bytes((proj / "scenes/main.mtscene").read_bytes())
    (proj / "scenes/level2.mtscene.rules").write_bytes((proj / "scenes/main.mtscene.rules").read_bytes())

    # 2. Linux paketi üret ve temiz dizinde çalıştır
    subprocess.run(
        [
            sys.executable, packager, "--target", "linux", "--project", proj,
            "--player", player, "--editor-data", player.parent / "editor-data",
            "--out", dist, "--name", "iki-sahneli-ornek",
        ],
        check=True, timeout=30,
    )
    lin_tar = dist / f"iki-sahneli-ornek-{version}-linux-x86_64.tar.gz"
    with tarfile.open(lin_tar, "r:gz") as tf:
        tf.extractall(clean)
    pkg = clean / f"iki-sahneli-ornek-{version}-linux-x86_64"
    if not (pkg / "project/scenes/level2.mtscene").exists():
        raise RuntimeError("İkinci sahne Linux paketinde eksik")
    run = subprocess.run(
        [pkg / "oyna.sh", "--smoke-frames", "5"],
        cwd=clean, env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "PLAYER_PROJECT_OK" not in run.stdout:
        raise RuntimeError(run.stdout + run.stderr)

    # 3. Windows paketi üret ve iki sahne içeriğini doğrula
    win_msg = ""
    if win_player and win_player.exists():
        cmd = [
            sys.executable, packager, "--target", "windows", "--project", proj,
            "--player", win_player, "--editor-data", player.parent / "editor-data",
            "--out", dist, "--name", "iki-sahneli-ornek",
        ]
        if win_sdl and win_sdl.exists():
            cmd += ["--sdl-dll", win_sdl]
        subprocess.run(cmd, check=True, timeout=30)
        wzip = dist / f"iki-sahneli-ornek-{version}-windows-x86_64.zip"
        with zipfile.ZipFile(wzip, "r") as zf:
            names = set(zf.namelist())
        pref = f"iki-sahneli-ornek-{version}-windows-x86_64/"
        if pref + "project/scenes/main.mtscene" not in names or pref + "project/scenes/level2.mtscene" not in names:
            raise RuntimeError("İki sahne Windows paketinde eksik")
        win_msg = f" win_zip={wzip.name}"

    print(f"two_scene_prep_ok {run.stdout.strip()}{win_msg}")
