"""Otomatik kayıt, kontrollü kesinti kurtarma ve eski proje geçişi kontrolü."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
repo = Path(__file__).resolve().parents[1]
version = (repo / "VERSION").read_text(encoding="utf-8").strip()


def fnv1a64(text: str) -> int:
    h = 14695981039346656037
    for b in text.encode("utf-8"):
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def write_mtproj(proj_dir: Path, name: str, engine: str) -> None:
    pbody = f"name={name}\nengine={engine}\nmain_scene=scenes/main.mtscene\n"
    chk = fnv1a64(pbody)
    (proj_dir / "project.mtproj").write_text(
        f"mathot-project-v1\nchecksum={chk:016x}\n{pbody}", encoding="utf-8"
    )


def write_v1_scene(scene_path: Path) -> None:
    body = (
        "mathot-scene-v1\n"
        "count=1\n"
        "node|1|0|1|0.000000|0.000000|0.000000|1.000000|1.000000|EskiOyuncu|sprites/player.png\n"
    )
    chk = fnv1a64(body)
    scene_path.write_text(f"{body}checksum={chk:016x}\n", encoding="utf-8")


def dir_digest(d: Path) -> str:
    h = hashlib.sha256()
    for p in sorted(d.rglob("*")):
        if p.is_file():
            h.update(str(p.relative_to(d)).encode("utf-8"))
            h.update(p.read_bytes())
    return h.hexdigest()


with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj = root / "kurtarma"

    # 1. Hazırlık: temiz kayıt (0,0) + otomatik kayıt (4.25, -1.50)
    r1 = subprocess.run([editor, "--test-recovery-prep", proj], capture_output=True, text=True, check=True, timeout=30)
    if "recovery_prep_ok" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)

    scene_file = proj / "scenes/main.mtscene"
    orig_v1_scene_bytes = scene_file.read_bytes()
    autosave_file = proj / "scenes/main.mtscene.autosave"
    autosave_backup = autosave_file.read_bytes()

    # Kontrollü kesinti: kaydetme sırasında yarım bırakılmış .tmp dosyaları
    (proj / "scenes/main.mtscene.tmp").write_text("mathot-scene-v1\ncount=99\nYARIM", encoding="utf-8")
    (proj / "scenes/main.mtscene.rules.tmp").write_text("mathot-rules-v1\nYARIM", encoding="utf-8")

    # 2. Yeni süreçte son geçerli sürümü aç ve kurtarmayı YOKSAY (1360x824 + 960x660 gerçek UI tıklaması)
    r2 = subprocess.run([editor, "--test-recovery-discard", proj], capture_output=True, text=True, check=True, timeout=30)
    if "recovery_discard_ok x=0.00 y=0.00 ui=1 play_guard=1" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)

    autosave_file.write_bytes(autosave_backup)
    r2c = subprocess.run([editor, "--test-recovery-discard-compact", proj], capture_output=True, text=True, check=True, timeout=30)
    if "recovery_discard_ok x=0.00 y=0.00 ui=1 play_guard=1" not in r2c.stdout:
        raise RuntimeError(r2c.stdout + r2c.stderr)

    # 2b. Kurtarma anında .autosave bozulursa mevcut sahne korunur
    autosave_file.write_bytes(autosave_backup)
    r2b = subprocess.run([editor, "--test-recovery-corrupt", proj], capture_output=True, text=True, check=True, timeout=30)
    if "recovery_corrupt_ok preserved=1 x=0.00 y=0.00" not in r2b.stdout:
        raise RuntimeError(r2b.stdout + r2b.stderr)

    # 3. Kesinti durumunu geri koy, yeni süreçte aç ve kurtarmayı UYGULA (Kurtar + Z/Y + S)
    autosave_file.write_bytes(autosave_backup)
    (proj / "scenes/main.mtscene.tmp").write_text("mathot-scene-v1\nKESILDI", encoding="utf-8")
    r3 = subprocess.run([editor, "--test-recovery-apply", proj], capture_output=True, text=True, check=True, timeout=30)
    if "recovery_apply_ok x=4.25 y=-1.50 ui=1 undo=1 redo=1" not in r3.stdout:
        raise RuntimeError(r3.stdout + r3.stderr)

    # 3b. Kurtarılıp kaydedilen sahneyi yeni süreçte yeniden açıp kalıcılığı doğrula
    r3v = subprocess.run([editor, "--test-recovery-verify", proj], capture_output=True, text=True, check=True, timeout=30)
    if "x=4.25 y=-1.50" not in r3v.stdout:
        raise RuntimeError(r3v.stdout + r3v.stderr)

    # 4. Eski proje (engine=1.28.0) yedekle, taşı (engine=1.36.0) ve önceki sürüme dön
    legacy = root / "eski-proje"
    (legacy / "scenes").mkdir(parents=True)
    (legacy / "assets").mkdir()
    write_mtproj(legacy, "Eski Proje", "1.28.0")
    (legacy / "scenes/main.mtscene").write_bytes(orig_v1_scene_bytes)

    backup = root / "eski-proje.bak"
    shutil.copytree(legacy, backup)
    orig_hash = dir_digest(legacy)

    # Taşıma: eski projeyi aç, yeni nesne+kural kaydet ve sürüm alanını güncelle
    r4 = subprocess.run([editor, "--test-recovery-migrate", legacy], capture_output=True, text=True, check=True, timeout=30)
    if "migrate_state engine=1.28.0 nodes=2 rules=1" not in r4.stdout:
        raise RuntimeError(r4.stdout + r4.stderr)
    write_mtproj(legacy, "Eski Proje", version)

    # Taşınmış projeyi yeni süreçte salt okunur doğrula
    r5 = subprocess.run([editor, "--test-recovery-verify", legacy], capture_output=True, text=True, check=True, timeout=30)
    if f"verify_state engine={version} nodes=2 rules=1" not in r5.stdout:
        raise RuntimeError(r5.stdout + r5.stderr)

    # Önceki sürüme dönüş: yedekten geri yükle ve yeni süreçte doğrula
    shutil.rmtree(legacy)
    shutil.copytree(backup, legacy)
    if dir_digest(legacy) != orig_hash:
        raise RuntimeError("Yedek geri dönüş sağlama toplamı uyuşmuyor")
    if (legacy / "scenes/main.mtscene.rules").exists():
        raise RuntimeError("Yedekten dönüşte beklenmeyen yan dosya var")
    r6 = subprocess.run([editor, "--test-recovery-verify", legacy], capture_output=True, text=True, check=True, timeout=30)
    if "verify_state engine=1.28.0 nodes=1 rules=0" not in r6.stdout:
        raise RuntimeError(r6.stdout + r6.stderr)

    print(
        f"recovery_ok discard=(0.00,0.00) apply=(4.25,-1.50) ui=1 compact=1 "
        f"corrupt_guard=1 reopen=1 migrated={version} rollback=1.28.0 sha={orig_hash[:12]}"
    )
