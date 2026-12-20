"""Nesne, karo, çarpışma ve kuralların kalıcılığı, eski okuyucu ve sürüm koruması."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def make_legacy_project(root: Path) -> Path:
    d = root / "EskiProje"
    (d / "assets").mkdir(parents=True)
    (d / "scenes").mkdir(parents=True)
    pbody = b"name=EskiProje\nengine=1.36.0\nmain_scene=scenes/main.mtscene\n"
    (d / "project.mtproj").write_bytes(
        b"mathot-project-v1\nchecksum=" + fnv1a_64(pbody).encode() + b"\n" + pbody
    )
    # 1.0f = 3f800000, 0.0f = 00000000
    sbody = b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|EskiNesne|sprites/box.png\n"
    (d / "scenes/main.mtscene").write_bytes(
        b"mathot-scene-v1\nchecksum=" + fnv1a_64(sbody).encode() + b"\n" + sbody
    )
    return d


with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    full_proj = root / "Tam Proje"
    legacy_proj = make_legacy_project(root)
    bad_ver = root / "Desteklenmeyen"
    shutil.copytree(legacy_proj, bad_ver)
    bad_rules = bad_ver / "scenes/main.mtscene.rules"
    bad_rules_bytes = b"mathot-rules-v99\nchecksum=0000000000000000\n"
    bad_rules.write_bytes(bad_rules_bytes)

    r1 = subprocess.run(
        [editor, "--test-persist-save", full_proj, legacy_proj, bad_ver],
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    save_line = [l for l in r1.stdout.splitlines() if l.startswith("persist_save")][0]
    scene_before = (full_proj / "scenes/main.mtscene").read_bytes()
    tiles_before = (full_proj / "scenes/main.mtscene.tiles").read_bytes()
    rules_before = (full_proj / "scenes/main.mtscene.rules").read_bytes()

    r2 = subprocess.run(
        [editor, "--test-persist-reload", full_proj, legacy_proj, bad_ver],
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    reload_line = [l for l in r2.stdout.splitlines() if l.startswith("persist_reload")][0]
    if save_line.split()[1:] != reload_line.split()[1:]:
        raise RuntimeError(f"Oynatma sonucu farklı: {save_line} != {reload_line}")
    if bad_rules.read_bytes() != bad_rules_bytes:
        raise RuntimeError("Desteklenmeyen sürüm kaynağı değişti")
    if (
        (full_proj / "scenes/main.mtscene").read_bytes() != scene_before
        or (full_proj / "scenes/main.mtscene.tiles").read_bytes() != tiles_before
        or (full_proj / "scenes/main.mtscene.rules").read_bytes() != rules_before
    ):
        raise RuntimeError("Kayıt hatasında mevcut proje dosyaları bozuldu")
    if list((full_proj / "scenes").glob("*.tmp*")):
        raise RuntimeError("Geçici .tmp artığı kaldı")
    print(f"persist_ok {reload_line}")
