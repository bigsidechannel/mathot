"""Türkçe ve boşluk içeren dizinde boş proje oluşturma, taşıma ve yeniden açma."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
fixtures = Path(__file__).resolve().parents[1] / "tests/fixtures"
img1 = fixtures / "images/red.png"
wav2 = fixtures / "audio/tone.wav"

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    work = root / "Çalışma Alanı"
    work.mkdir()
    dir1 = work / "İlk Proje"
    dir2 = work / "İkinci Proje"
    bad_dir = root / "Bozuk Proje"
    bad_dir.mkdir(parents=True)
    bad_proj = bad_dir / "project.mtproj"
    bad_proj.write_text("mathot-project-v1\nchecksum=0000000000000000\nname=X\n",
                        encoding="utf-8")

    subprocess.run(
        [editor, "--test-project-flow", dir1, dir2, bad_proj, img1, wav2],
        check=True,
        timeout=30,
    )
    if not (dir1 / "project.mtproj").exists() or not (dir1 / "scenes/main.mtscene").exists():
        raise RuntimeError("İlk proje dosyaları eksik")
    if not (dir2 / "project.mtproj").exists() or not (dir2 / "assets/tone.wav").exists():
        raise RuntimeError("İkinci proje dosyaları eksik")

    moved = root / "Taşınan Klasör" / "İlk Proje"
    moved.parent.mkdir(parents=True)
    shutil.move(str(dir1), str(moved))

    subprocess.run(
        [editor, "--test-project-reopen", moved / "project.mtproj", bad_proj],
        check=True,
        timeout=30,
    )
print("Boş proje, Türkçe/boşluklu yol, taşıma ve yeni süreçte .mtproj açma doğrulandı.")
