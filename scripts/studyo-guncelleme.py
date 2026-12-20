"""#82: Oyun güncellemesinde 3 eski ilerleme kaydı, bozuk kayıt ayırma, yedekle dönüş ve iki platform uyumluluğu testi."""
import hashlib
from pathlib import Path
import platform
import shutil
import tempfile


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def write_save(path: Path, ver: int, level: int, score: int, inv: str) -> None:
    body = f"level={level}\nscore={score}\ninventory={inv}\n".encode("utf-8")
    out = f"mathot-save-v{ver}\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    tmp = Path(str(path) + ".tmp")
    tmp.write_bytes(out)
    tmp.replace(path)


def read_save(path: Path, max_ver: int) -> dict | None:
    raw = path.read_bytes()
    lines = raw.decode("utf-8", errors="strict").splitlines()
    if len(lines) < 3 or not lines[0].startswith("mathot-save-v") or not lines[1].startswith("checksum="):
        return None
    ver = int(lines[0].removeprefix("mathot-save-v"))
    if ver < 1 or ver > max_ver:
        return None
    expected = lines[1].removeprefix("checksum=")
    body = ("\n".join(lines[2:]) + "\n").encode("utf-8")
    if fnv1a_64(body) != expected:
        return None
    kv = {}
    for ln in lines[2:]:
        if "=" in ln:
            k, v = ln.split("=", 1)
            kv[k] = v
    if not {"level", "score", "inventory"} <= set(kv):
        return None
    return {"ver": ver, "level": int(kv["level"]), "score": int(kv["score"]), "inventory": kv["inventory"]}


with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    saves = root / "saves"
    bak = root / "saves.bak"
    saves.mkdir()

    # 1. Önceki paket (v1) ile 3 farklı ilerleme kaydı üret
    expected = [
        ("slot1.mtsave", 1, 100, "anahtar"),
        ("slot2.mtsave", 2, 450, "anahtar,kalkan"),
        ("slot3.mtsave", 3, 900, "anahtar,kalkan,harita"),
    ]
    orig_hashes = {}
    for name, lvl, sc, inv in expected:
        p = saves / name
        write_save(p, 1, lvl, sc, inv)
        orig_hashes[name] = hashlib.sha256(p.read_bytes()).hexdigest()

    # Geçiş öncesi yedek al
    shutil.copytree(saves, bak)

    # 2. Yeni paket (max_ver=2) tüm 3 kayıtta bölüm ve envanteri birebir okur
    for name, lvl, sc, inv in expected:
        got = read_save(saves / name, max_ver=2)
        if not got or got["level"] != lvl or got["score"] != sc or got["inventory"] != inv:
            raise RuntimeError(f"Yeni paket kaydı eşleşmedi: {name} -> {got}")

    # 3. Bozuk kaydı sağlam kayıtlardan ayır
    (saves / "slot4_bozuk.mtsave").write_bytes(b"mathot-save-v1\nchecksum=0000000000000000\nlevel=9\n")
    valid, corrupted = [], []
    for p in sorted(saves.glob("*.mtsave")):
        if read_save(p, max_ver=2) is not None:
            valid.append(p.name)
        else:
            corrupted.append(p.name)
    if len(valid) != 3 or corrupted != ["slot4_bozuk.mtsave"]:
        raise RuntimeError(f"Bozuk kayıt ayrımı hatalı: valid={valid} corrupted={corrupted}")

    # 4. Yarım kalan geçişten yedekle dön
    (saves / "slot2.mtsave.tmp").write_bytes(b"mathot-save-v2\nYARIM")
    (saves / "slot2.mtsave").write_bytes(b"KESILDI")
    if read_save(saves / "slot2.mtsave", max_ver=2) is not None:
        raise RuntimeError("Kesilmiş kayıt geçerli sayıldı")
    shutil.rmtree(saves)
    shutil.copytree(bak, saves)
    for name, h in orig_hashes.items():
        if hashlib.sha256((saves / name).read_bytes()).hexdigest() != h:
            raise RuntimeError(f"Yedek dönüşü SHA eşleşmedi: {name}")

    # 5. Eski sürüm okuyucu (max_ver=1) özgün kayıtları açar
    for name, lvl, sc, inv in expected:
        got = read_save(saves / name, max_ver=1)
        if not got or got["level"] != lvl or got["inventory"] != inv:
            raise RuntimeError(f"Eski sürüm özgün kaydı açamadı: {name}")

    print(
        f"update_saves_ok os={platform.system()} slots=3 valid=3 corrupted=1 "
        f"rollback=sha_match legacy_reopen=3"
    )
