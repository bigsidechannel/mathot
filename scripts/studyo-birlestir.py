"""#74: Proje değişikliklerini karşılaştırma, ayrı birleştirme, çakışma seçimi ve iptal bayt koruma testi."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
repo = Path(__file__).resolve().parents[1]
merger = repo / "scripts/sahne-birlestir.py"


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def fhex(val: float) -> str:
    return struct.pack("<f", val).hex()


def make_scene(path: Path, rows: list[tuple]) -> None:
    lines = []
    for r in rows:
        nid, pid, x, y, rad, sx, sy, vis, name, asset = r
        lines.append(
            f"{nid}|{pid}|{fhex(x)}|{fhex(y)}|{fhex(rad)}|{fhex(sx)}|{fhex(sy)}|{vis}|{name}|{asset}"
        )
    body = ("\n".join(lines) + "\n").encode("utf-8")
    path.write_bytes(f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode() + body)


def make_mtproj(proj: Path) -> None:
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(exist_ok=True)
    pbody = b"name=BirlestirTest\nengine=1.36.0\nmain_scene=scenes/main.mtscene\n"
    (proj / "project.mtproj").write_bytes(
        b"mathot-project-v1\nchecksum=" + fnv1a_64(pbody).encode() + b"\n" + pbody
    )


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    base_s = root / "base.mtscene"
    left_s = root / "left.mtscene"
    right_s = root / "right.mtscene"
    proj = root / "merged_proj"
    make_mtproj(proj)
    out_s = proj / "scenes/main.mtscene"

    # Başlangıç: 4 nesne (1..4)
    base_rows = [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Oyuncu", "sprites/player.png"),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Sandik", "sprites/box.png"),
        (3, 0, 2.0, 0.0, 0.0, 1.0, 1.0, 1, "Hedef", "sprites/goal.png"),
        (4, 0, 3.0, 0.0, 0.0, 1.0, 1.0, 1, "Engel", "sprites/box.png"),
    ]
    # Sol: id=1 x->1.5 (ayrı), id=3 x->4.0 (çakışma), id=4 silindi
    left_rows = [
        (1, 0, 1.5, 0.0, 0.0, 1.0, 1.0, 1, "Oyuncu", "sprites/player.png"),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Sandik", "sprites/box.png"),
        (3, 0, 4.0, 0.0, 0.0, 1.0, 1.0, 1, "Hedef", "sprites/goal.png"),
    ]
    # Sağ: id=2 ad->"Hazine" (ayrı), id=3 x->5.0 (çakışma), id=4 x->3.5 (düzenlendi)
    right_rows = [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Oyuncu", "sprites/player.png"),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Hazine", "sprites/box.png"),
        (3, 0, 5.0, 0.0, 0.0, 1.0, 1.0, 1, "Hedef", "sprites/goal.png"),
        (4, 0, 3.5, 0.0, 0.0, 1.0, 1.0, 1, "Engel", "sprites/box.png"),
    ]
    make_scene(base_s, base_rows)
    make_scene(left_s, left_rows)
    make_scene(right_s, right_rows)
    orig_hashes = (sha(base_s), sha(left_s), sha(right_s))

    # 1. İptal durumunda özgün dosyaların baytları değişmemeli ve çıktı yazılmamalı
    r_cancel = subprocess.run(
        [sys.executable, merger, "--base", base_s, "--left", left_s, "--right", right_s, "--out", out_s, "--cancel", "--json"],
        capture_output=True, text=True, check=True, timeout=30,
    )
    rep_c = json.loads(r_cancel.stdout)
    if (
        rep_c["changed_ids"] != [1, 2, 3, 4]
        or len(rep_c["field_conflicts"]) != 1
        or rep_c["field_conflicts"][0]["left"] != "4.0000"
        or rep_c["field_conflicts"][0]["right"] != "5.0000"
        or len(rep_c["delete_edit_conflicts"]) != 1
        or rep_c["written"]
        or out_s.exists()
        or (sha(base_s), sha(left_s), sha(right_s)) != orig_hashes
    ):
        raise RuntimeError(f"İptal/karşılaştırma başarısız:\n{r_cancel.stdout}")

    # 2. Kullanıcı seçimiyle (id=3 -> right 5.0, id=4 -> keep) birleştir
    r_keep = subprocess.run(
        [
            sys.executable, merger, "--base", base_s, "--left", left_s, "--right", right_s,
            "--out", out_s, "--choose", "3=right", "--choose", "4=keep", "--json",
        ],
        capture_output=True, text=True, check=True, timeout=30,
    )
    rep_k = json.loads(r_keep.stdout)
    if not rep_k["written"] or rep_k["merged_count"] != 4:
        raise RuntimeError(r_keep.stdout)

    # Gerçek editörde birleşik sahneyi yeni süreçte aç ve doğrula
    v1 = subprocess.run(
        [editor, "--test-recovery-verify", proj],
        capture_output=True, text=True, check=True, timeout=30,
    )
    if "verify_state engine=1.36.0 nodes=4 rules=0" not in v1.stdout:
        raise RuntimeError(v1.stdout + v1.stderr)

    # 3. Silme seçimi (id=4 -> delete) ile 3 nesneye düşüşü doğrula
    r_del = subprocess.run(
        [
            sys.executable, merger, "--base", base_s, "--left", left_s, "--right", right_s,
            "--out", out_s, "--choose", "3=left", "--choose", "4=delete", "--json",
        ],
        capture_output=True, text=True, check=True, timeout=30,
    )
    rep_d = json.loads(r_del.stdout)
    if not rep_d["written"] or rep_d["merged_count"] != 3:
        raise RuntimeError(r_del.stdout)
    v2 = subprocess.run(
        [editor, "--test-recovery-verify", proj],
        capture_output=True, text=True, check=True, timeout=30,
    )
    if "verify_state engine=1.36.0 nodes=3 rules=0" not in v2.stdout:
        raise RuntimeError(v2.stdout + v2.stderr)

    print("merge_ok changed=[1,2,3,4] field_conflict=(4.0 vs 5.0) keep=4 del=3 cancel_bytes=unchanged")
