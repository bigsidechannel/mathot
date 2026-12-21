"""#67: Temiz kurulum editör arşivinden bağımlılık, lisans, örnek akışı ve iki ölçek testi."""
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
p.add_argument("build_dir")
p.add_argument("--win-cross-dir", default="")
p.add_argument("--win-sdl-dll", default="")
args = p.parse_args()

repo = Path(__file__).resolve().parents[1]
build_dir = Path(args.build_dir).resolve()
version = (repo / "VERSION").read_text(encoding="utf-8").strip()
fixtures = repo / "tests/fixtures"

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    dist = root / "dist"
    clean = root / "temiz-kurulum"
    clean.mkdir()

    # Eksik derleme, kullanılabilir bir dağıtım gibi paketlenmemeli.
    incomplete = root / "eksik"
    incomplete.mkdir()
    for name in ("mathot-editor", "mathot-cube3d", "mathot-arcade", "editor-data"):
        (incomplete / name).symlink_to(build_dir / name)
    for case in ("eksik", "çalıştırılamaz"):
        if case == "çalıştırılamaz":
            (incomplete / "mathot-player").touch(mode=0o644)
        failed = subprocess.run(
            ["bash", repo / "scripts/paketle-uygulamalar.sh", incomplete, dist],
            capture_output=True, text=True, timeout=60,
        )
        if not failed.returncode or "mathot-player" not in failed.stderr or any(dist.glob("*.tar.gz")):
            raise RuntimeError(f"Oynatıcı {case} iken paketleme denetimi başarısız")

    # 1. Linux hazır editör uygulamasını SDK ve GPU testlerinden ayrı paketle
    subprocess.run(
        ["bash", repo / "scripts/paketle-uygulamalar.sh", build_dir, dist],
        check=True,
        timeout=60,
    )
    archive = dist / f"mathot-{version}-Apps-Linux-x86_64.tar.gz"
    if not archive.exists():
        raise RuntimeError("Linux editör arşivi üretilmedi")

    with tarfile.open(archive, "r:gz") as tf:
        tf.extractall(clean)
    app_dir = clean / f"mathot-{version}-Apps-Linux-x86_64"

    # Lisans, sürüm ve bağımlılık kontrolü (SDK/GPU testleri arşivde olmamalı)
    for rel in ("editor.sh", "mathot-editor", "editor-data", "VERSION.txt", "LICENSES/third_party.md"):
        if not (app_dir / rel).exists():
            raise RuntimeError(f"Temiz kurulum öğesi eksik: {rel}")
    for forbidden in ("include", "libmathot.a", "CTestTestfile.cmake"):
        if (app_dir / forbidden).exists():
            raise RuntimeError(f"SDK/test dosyası editör arşivine sızmış: {forbidden}")

    for name in ("mathot-editor", "mathot-player"):
        binary = app_dir / name
        if not binary.is_file() or not os.access(binary, os.X_OK):
            raise RuntimeError(f"Çalıştırılabilir dosya eksik: {binary}")
        ldd = subprocess.run(["ldd", binary], capture_output=True, text=True, check=True,
                             env={**os.environ, "LC_ALL": "C"})
        if "not found" in ldd.stdout:
            raise RuntimeError(f"{name} için eksik dinamik bağımlılık:\n{ldd.stdout}")

    # Grafik penceresi açmadan başlatıcının ikiliye aktardığı yolları denetle.
    probe = root / "Başlatıcı"
    probe.mkdir()
    shutil.copy2(app_dir / "editor.sh", probe)
    binary = probe / "mathot-editor"
    binary.write_text("""#!/bin/sh
pwd
printf '%s\\n' "$@"
""", encoding="utf-8")
    binary.chmod(0o755)
    relative = Path("İlk Proje")
    scene = relative / "project.mtproj"
    for params, expected_args in [
        (["--new-project", relative, "Oyun Adı"], ["--new-project", clean / relative, "Oyun Adı"]),
        ([scene], [clean / scene]),
        (["--project", scene], ["--project", clean / scene]),
        ([clean / scene], [clean / scene]),
        (["--compact"], ["--compact"]),
    ]:
        output = subprocess.check_output([probe / "editor.sh", *params], cwd=clean, text=True)
        if output.splitlines() != [str(probe), *map(str, expected_args)]:
            raise RuntimeError(f"Başlatıcı yolu veya argümanları değişti: {output}")

    # 2. İki hızda Oynat, yeniden açma ve bağımsız oyun aynı kareleri vermeli.
    def check_run(command, *required, count=60):
        result = subprocess.run(
            command, cwd=clean, env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
            capture_output=True, text=True, timeout=30,
        )
        lines = result.stdout.splitlines()
        frames = [line for line in lines if line.startswith("project_frame=")]
        if (result.returncode or len(frames) != count
                or any(line not in lines for line in required)):
            raise RuntimeError(f"{command} başarısız\n{result.stdout}\n{result.stderr}")
        return frames

    editor = app_dir / "editor.sh"
    for speed, flags, score, expected in [
        (4, [], 10, "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"),
        (1, ["--slow"], 0, "max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1"),
    ]:
        proj = root / f"Temiz Kurulum Ornek {speed}"
        built = check_run(
            [editor, "--test-nocode-build", proj, fixtures / "images/red.png",
             fixtures / "images/green.png", fixtures / "audio/tone.wav", *flags],
            f"nocode_build {expected}",
        )
        for index, line in enumerate(built, start=1):
            if not line.startswith(f"project_frame={index} "):
                raise RuntimeError(f"Kurulumda adım sırası hatalı {index}")
        for total, edit, play in [
            (60, "--test-nocode-play", "--test-right"),
            (40, "--test-nocode-paced", "--test-right-paced"),
        ]:
            reopened = check_run(
                [editor, edit, proj, *flags], f"nocode_play {expected}", count=total,
            )
            player = check_run(
                [app_dir / "mathot-player", "--project", proj, "--smoke-frames", str(total), play],
                f"nocode_player {expected}",
                f"PLAYER_PROJECT_OK nodes=2 rules=4 frames={total} score={score}",
                count=total,
            )
            for index, (a, b) in enumerate(zip(reopened, player)):
                # Değişken sürede dört kare başına altı sabit adım işlenir.
                tick = index + 1 if total == 60 else 6 * (index // 4) + (0, 3, 5, 6)[index % 4]
                if (a != b or not a.startswith(f"project_frame={tick} ")
                        or (tick and a != built[tick - 1])):
                    raise RuntimeError(
                        f"{speed} birim/sn, kare {index + 1}, adım {tick} farklı\n{a}\n{b}"
                    )
            print(f"nocode_player speed={speed} frames={total} {expected}")

    # 3. İki ekran ölçeği (1x ve 2x) kontrolü (temiz kurulum ikilisiyle)
    scale_run = subprocess.run(
        [sys.executable, repo / "scripts/studyo-olcek.py", app_dir / "mathot-editor"],
        cwd=app_dir,
        env=os.environ,
        capture_output=True,
        text=True,
        timeout=60,
    )
    scale_ok = scale_run.returncode == 0

    # 4. Windows hazır editör arşivi (SDK ve GPU testlerinden ayrı)
    win_msg = ""
    if args.win_cross_dir and args.win_sdl_dll:
        subprocess.run(
            [
                sys.executable,
                repo / "scripts/paketle-windows-editor.py",
                "--cross-dir",
                args.win_cross_dir,
                "--sdl-dll",
                args.win_sdl_dll,
                "--out",
                dist,
            ],
            check=True,
            timeout=60,
        )
        wzip = dist / f"mathot-{version}-Apps-Windows-x86_64.zip"
        with zipfile.ZipFile(wzip, "r") as zf:
            names = set(zf.namelist())
        pref = f"mathot-{version}-Apps-Windows-x86_64/"
        for rel in ("editor.bat", "mathot-editor.exe", "mathot-player.exe", "SDL3.dll", "VERSION.txt", "LICENSES/third_party.md"):
            if pref + rel not in names:
                raise RuntimeError(f"Windows editör arşivinde eksik: {rel}")
        win_msg = f" win_app={wzip.name}"

    print(
        f"delivery_ok linux_app={archive.name} nocode=matched "
        f"two_scales={'ok' if scale_ok else 'skipped'}{win_msg}"
    )
    if not scale_ok:
        raise RuntimeError(f"İki ekran ölçeği kontrolü başarısız:\n{scale_run.stdout}\n{scale_run.stderr}")
