"""#72: Varlık bağımlılık denetimi, büyük/küçük harf çakışması, onarım ve doğrulama testi."""
import json
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
repo = Path(__file__).resolve().parents[1]
auditor = repo / "scripts/varlik-denetle.py"
fixtures = repo / "tests/fixtures"
if not fixtures.exists():
    fixtures = editor.parent / "fixtures"
if not auditor.exists():
    auditor = editor.parent / "scripts/varlik-denetle.py"


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj = root / "tasinan_proje"
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}

    # 1. İki görsel + sesli temel projeyi gerçek editörle üret
    subprocess.run(
        [
            editor,
            "--test-nocode-build",
            proj,
            fixtures / "images/red.png",
            fixtures / "images/green.png",
            fixtures / "audio/tone.wav",
        ],
        cwd=editor.parent,
        env=env,
        check=True,
        timeout=30,
    )

    # 2. Yinelenen ve kullanılmayan varlıklar ekle (silme yapılmayacak)
    shutil.copy2(proj / "assets/red.png", proj / "assets/red_kopya.png")
    (proj / "assets/kullanilmayan.png").write_bytes(b"unused-marker-bytes")

    # 3. İkinci sahne ekle: eksik varlık + büyük/küçük harf uyuşmazlığı
    s2_body = (
        b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Kule|assets/RED.png\n"
        b"2|0|3f800000|00000000|00000000|3f800000|3f800000|1|Kayip|assets/eksik_dusman.png\n"
    )
    (proj / "scenes/level2.mtscene").write_bytes(
        b"mathot-scene-v1\nchecksum=" + fnv1a_64(s2_body).encode() + b"\n" + s2_body
    )
    # Ses yolunda da büyük/küçük harf uyuşmazlığı oluştur
    rules_path = proj / "scenes/main.mtscene.rules"
    rlines = rules_path.read_text(encoding="utf-8").splitlines()
    rbody = "\n".join(l.replace("assets/tone.wav", "assets/TONE.WAV") for l in rlines[2:]) + "\n"
    rules_path.write_bytes(
        b"mathot-rules-v1\nchecksum=" + fnv1a_64(rbody.encode()).encode() + b"\n" + rbody.encode()
    )

    # 4. İlk denetim (silme yapmadan tüm kategoriler + bağımlı sahneler)
    r1 = subprocess.run(
        [sys.executable, auditor, proj, "--json"],
        capture_output=True, text=True, check=True, timeout=30,
    )
    rep1 = json.loads(r1.stdout)
    if (
        len(rep1["missing"]) != 1
        or "assets/eksik_dusman.png" not in rep1["missing"]
        or rep1["missing"]["assets/eksik_dusman.png"] != ["scenes/level2.mtscene"]
        or len(rep1["duplicates"]) != 1
        or "assets/kullanilmayan.png" not in rep1["unused"]
        or len(rep1["case_conflicts"]) != 2
    ):
        raise RuntimeError(f"Beklenen denetim raporu eşleşmedi:\n{r1.stdout}")

    # Kullanılmayan dosya silinmemiş olmalı
    if not (proj / "assets/kullanilmayan.png").exists():
        raise RuntimeError("Denetim sırasında kullanılmayan dosya silindi")

    # 5. Onarım: harf uyuşmazlıkları + eksik varlık eşleme
    r2 = subprocess.run(
        [
            sys.executable,
            auditor,
            proj,
            "--repair",
            "--remap",
            "assets/eksik_dusman.png=assets/green.png",
            "--json",
        ],
        capture_output=True, text=True, check=True, timeout=30,
    )
    rep2 = json.loads(r2.stdout)
    if len(rep2["missing"]) != 0 or len(rep2["case_conflicts"]) != 0:
        raise RuntimeError(f"Onarım sonrası hata kaldı:\n{r2.stdout}")

    # 6. Onarım sonrası gerçek editörde yeni süreçte aç ve görsel+ses akışını doğrula
    play = subprocess.run(
        [editor, "--test-nocode-play", proj],
        cwd=editor.parent,
        env=env,
        capture_output=True, text=True, check=True, timeout=30,
    )
    if "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1" not in play.stdout:
        raise RuntimeError(f"Onarım sonrası oynatma başarısız:\n{play.stdout}\n{play.stderr}")

    print(
        f"asset_audit_ok before=(missing={len(rep1['missing'])},dup={len(rep1['duplicates'])},"
        f"unused={len(rep1['unused'])},case={len(rep1['case_conflicts'])}) "
        f"after=(missing=0,case=0) audio=1"
    )
