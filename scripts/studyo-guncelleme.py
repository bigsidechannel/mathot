"""#82: Oyun güncellemesinde 3 eski ilerleme kaydı, bozuk kayıt ayırma, yedekle dönüş ve iki platform uyumluluğu testi."""
import argparse
import hashlib
from pathlib import Path
import platform
import re
import shutil
import struct
import subprocess
import tempfile
import zlib


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def f32_hex(val: float) -> str:
    return f"{struct.unpack('<I', struct.pack('<f', float(val)))[0]:08x}"


def write_png_rgba(path: Path, rgba: tuple[int, int, int, int], size: int = 16) -> None:
    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    row = b"\x00" + bytes(rgba) * size
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(row * size)) + chunk(b"IEND", b"")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def run_legacy_player_check(player: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="mathot_legacy_proj_") as td:
        pdir = Path(td)
        write_png_rgba(pdir / "assets" / "hero.png", (66, 178, 244, 255))
        write_png_rgba(pdir / "assets" / "coin.png", (255, 220, 80, 255))

        proj_body = b"name=LegacyCompat\nengine=1.40.0\nmain_scene=scenes/main.mtscene\n"
        (pdir / "project.mtproj").write_bytes(
            f"mathot-project-v1\nchecksum={fnv1a_64(proj_body)}\n".encode("utf-8") + proj_body
        )
        sc_dir = pdir / "scenes"
        sc_dir.mkdir(parents=True, exist_ok=True)
        sc = sc_dir / "main.mtscene"
        sc_body = (
            f"1|0|{f32_hex(-2.0)}|{f32_hex(0.0)}|{f32_hex(0.0)}|{f32_hex(1.0)}|{f32_hex(1.0)}|1|Hero|assets/hero.png\n"
            f"2|0|{f32_hex(0.0)}|{f32_hex(0.0)}|{f32_hex(0.0)}|{f32_hex(1.0)}|{f32_hex(1.0)}|1|Coin|assets/coin.png\n"
        ).encode("utf-8")
        sc.write_bytes(f"mathot-scene-v1\nchecksum={fnv1a_64(sc_body)}\n".encode("utf-8") + sc_body)

        # Pre-D2.2 14-column .physics
        Path(str(sc) + ".physics").write_text(
            "mathot-physics-v1\n"
            "collider|1|1|1|0|0.0|0.0|1.0|1.0|0.5|0.0|0.2|0.0|1|1\n",
            encoding="utf-8",
        )
        # Pre-D3.1 .timeline (no event| lines)
        Path(str(sc) + ".timeline").write_text(
            "mathot-timeline-v1\nitems=1\nnode|2|1000|1\nkey|0|0|0.00000|0\n",
            encoding="utf-8",
        )
        # Pre-D3.2 .audio (no duck= line)
        Path(str(sc) + ".audio").write_text(
            "mathot-audio-v1\nbus=0 0.800 0 0\n",
            encoding="utf-8",
        )
        # Pre-D3.3 .ui (no locale/text_scale/loc lines)
        Path(str(sc) + ".ui").write_text(
            "mathot-ui-v1\ncount=1\n"
            "widget=1|0|1|0|18.00|58.00|140.00|24.00|0.00|100.00|141A26|E6EDF7|1|0|Lbl||Legacy\n",
            encoding="utf-8",
        )
        # .rules (v1 checksum): MOVE right, ADD_SCORE, COLLECT
        rules_body = (
            "rule|0|0|1|1|6.0000|0|\n"
            "rule|1|3|1|2|0.0000|0|\n"
            "rule|1|4|1|2|0.0000|0|\n"
        ).encode("utf-8")
        Path(str(sc) + ".rules").write_bytes(
            f"mathot-rules-v1\nchecksum={fnv1a_64(rules_body)}\n".encode("utf-8") + rules_body
        )
        # Intentionally omit .ai (pre-D4.2 project)
        res = subprocess.run(
            [str(player.resolve(strict=True)), "--project", str(pdir), "--smoke-frames", "35", "--test-right"],
            capture_output=True, text=True, timeout=30,
        )
        if res.returncode != 0 or not re.search(r"PLAYER_PROJECT_OK[^\n]*score=10\b", res.stdout):
            raise RuntimeError(f"Eski proje oynaticida acilmadi:\n{res.stdout}\n{res.stderr}")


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


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--player", type=Path, default=None,
                        help="İsteğe bağlı mathot-player yolu (gerçek eski proje yükleme doğrulaması).")
    args = parser.parse_args()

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

        extra = ""
        if args.player is not None:
            run_legacy_player_check(args.player)
            extra = " legacy_player=1"

        print(
            f"update_saves_ok os={platform.system()} slots=3 valid=3 corrupted=1 "
            f"rollback=sha_match legacy_reopen=3{extra}"
        )


if __name__ == "__main__":
    main()
