"""Bağımsız oyun paketi üretme, boş dizinde çalıştırma ve eksik bağımlılık testi."""
import argparse
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

p = argparse.ArgumentParser()
p.add_argument("editor")
p.add_argument("player")
p.add_argument("--win-player", default="")
p.add_argument("--win-sdl-dll", default="")
args = p.parse_args()

editor = Path(args.editor).resolve()
player = Path(args.player).resolve()
repo = Path(__file__).resolve().parents[1]
packager = repo / "scripts/oyun-paketle.py"
fixtures = repo / "tests/fixtures"
version = (repo / "VERSION").read_text(encoding="utf-8").strip()

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj = root / "Kodsuz Örnek"
    dist = root / "dist"
    clean = root / "temiz-sistem"
    clean.mkdir()

    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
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

    selection = Path("scenes/main.mtscene.selection")
    before = (proj / selection).read_bytes()
    asset = Path("assets/main.mtscene.selection")
    (proj / asset).write_bytes(b"asset")
    autosave = Path("scenes/main.mtscene.autosave")
    (proj / autosave).write_bytes((proj / "scenes/main.mtscene").read_bytes())
    subprocess.run(
        [
            sys.executable,
            packager,
            "--target",
            "linux",
            "--project",
            proj,
            "--player",
            player,
            "--editor-data",
            player.parent / "editor-data",
            "--out",
            dist,
            "--name",
            "kodsuz-ornek",
        ],
        check=True,
        timeout=30,
    )

    archive = dist / f"kodsuz-ornek-{version}-linux-x86_64.tar.gz"
    if not archive.exists():
        raise RuntimeError("Linux paketi üretilmedi")

    with tarfile.open(archive, "r:gz") as tf:
        tf.extractall(clean)
    pkg_dir = clean / f"kodsuz-ornek-{version}-linux-x86_64"

    if (pkg_dir / "project" / selection).exists() or (proj / selection).read_bytes() != before:
        raise RuntimeError("Editör seçimi pakete girdi veya kaynak değişti")
    if (pkg_dir / "project" / autosave).exists() or not (proj / autosave).is_file():
        raise RuntimeError("Kurtarma kopyası pakete girdi veya kaynak değişti")
    if (pkg_dir / "project" / asset).read_bytes() != b"asset":
        raise RuntimeError("Aynı adlı varlık korunmadı")

    # Varlıklar, lisanslar ve sürüm bilgisini doğrula
    for rel in (
        "oyna.sh",
        "mathot-player",
        "VERSION.txt",
        "LICENSES/third_party.md",
        "project/project.mtproj",
        "project/assets/red.png",
        "project/assets/green.png",
        "project/assets/tone.wav",
    ):
        if not (pkg_dir / rel).exists():
            raise RuntimeError(f"Eksik paket öğesi: {rel}")
    if f"mathot={version}" not in (pkg_dir / "VERSION.txt").read_text(encoding="utf-8"):
        raise RuntimeError("VERSION.txt motor sürümünü içermiyor")

    # Temiz dizinde, kaynak ağacı ve editör olmadan çalıştır!
    run = subprocess.run(
        [pkg_dir / "oyna.sh", "--smoke-frames", "5"],
        cwd=clean,
        env=env,
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    if "PLAYER_PROJECT_OK" not in run.stdout:
        raise RuntimeError(f"Beklenen çıktı yok: {run.stdout} {run.stderr}")

    # Eksik bağımlılıkta kullanıcıya düzeltme yolu göster
    shutil.rmtree(pkg_dir / "editor-data")
    bad = subprocess.run(
        [pkg_dir / "oyna.sh", "--smoke-frames", "5"],
        cwd=clean,
        env=env,
        capture_output=True,
        text=True,
        timeout=30,
    )
    if bad.returncode == 0 or "eksik" not in (bad.stderr + bad.stdout).lower():
        raise RuntimeError(f"Eksik bağımlılık uyarısı üretilmedi: {bad.returncode} {bad.stderr}")

    win_msg = ""
    if args.win_player:
        win_cmd = [
            sys.executable,
            packager,
            "--target",
            "windows",
            "--project",
            proj,
            "--player",
            args.win_player,
            "--editor-data",
            player.parent / "editor-data",
            "--out",
            dist,
            "--name",
            "kodsuz-ornek",
        ]
        if args.win_sdl_dll:
            win_cmd += ["--sdl-dll", args.win_sdl_dll]
        subprocess.run(win_cmd, check=True, timeout=30)
        win_zip = dist / f"kodsuz-ornek-{version}-windows-x86_64.zip"
        if not win_zip.exists():
            raise RuntimeError("Windows paketi üretilmedi")
        with zipfile.ZipFile(win_zip, "r") as zf:
            names = set(zf.namelist())
        prefix = f"kodsuz-ornek-{version}-windows-x86_64/"
        if prefix + "project/" + selection.as_posix() in names:
            raise RuntimeError("Windows paketine editör seçimi girdi")
        for rel in (
            "project/" + asset.as_posix(),
            "oyna.bat",
            "mathot-player.exe",
            "VERSION.txt",
            "LICENSES/third_party.md",
            "project/project.mtproj",
            "project/assets/red.png",
            "project/assets/green.png",
            "project/assets/tone.wav",
        ):
            if prefix + rel not in names:
                raise RuntimeError(f"Eksik Windows paket öğesi: {rel}")
        if args.win_sdl_dll and prefix + "SDL3.dll" not in names:
            raise RuntimeError("Windows paketinde SDL3.dll eksik")
        win_msg = f" win_zip={win_zip.name}"

    print(f"package_ok {run.stdout.strip()} missing_dep_rc={bad.returncode}{win_msg}")
