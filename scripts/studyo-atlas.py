"""#76: Görsel atlası dilimleme, pivot, yeniden sıralamada kimlik koruma, silinen kare bildirimi ve geri alma testi."""
import importlib.util
import json
from pathlib import Path
import struct
import tempfile
import zlib


def make_png(path: Path, w: int, h: int, color: tuple[int, int, int, int]) -> None:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    row = b"\x00" + bytes(color) * w
    idat = zlib.compress(row * h)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b""))


repo = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("atlas_aktar", repo / "scripts/atlas-aktar.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    img = root / "hero.png"
    atlas = root / "hero.atlas"
    # 72x36 görsel: 2px kenar boşluğu, 4px aralık, 32x32 iki kare + 2x2 için 72x72
    make_png(img, 72, 72, (200, 80, 40, 255))
    orig_sha = mod.sha256_file(img)

    pivots = {"walk_0": (0.5, 1.0), "walk_1": (0.4, 0.9), "jump_0": (0.5, 0.5)}
    frames = mod.slice_grid(72, 72, 32, 32, 2, 4, ["walk_0", "walk_1", "jump_0"], pivots)
    if frames[0]["x"] != 2 or frames[1]["x"] != 38 or frames[2]["y"] != 38 or frames[1]["pivot"] != [0.4, 0.9]:
        raise RuntimeError(f"Izgara/boşluk/pivot hatalı: {frames}")

    clips = {"yurume": ["walk_0", "walk_1"], "ziplama": ["jump_0"]}
    resolved, broken = mod.resolve_clips(frames, clips)
    atlas.write_text(
        json.dumps(
            {
                "format": "mathot-atlas-v1",
                "image": "hero.png",
                "image_sha256": orig_sha,
                "cell_w": 32,
                "cell_h": 32,
                "margin": 2,
                "spacing": 4,
                "frames": frames,
                "clips": clips,
                "resolved_clips": resolved,
                "broken_clips": broken,
            },
            indent=2,
        ),
        encoding="utf-8",
    )

    # 1. Atlas sırası değişsin (jump_0 -> 0, walk_1 -> 1, walk_0 -> 2): kimlikler ve pivotlar korunmalı
    v2_png = root / "hero_v2.png"
    make_png(v2_png, 72, 72, (40, 200, 120, 255))
    u1 = mod.reimport(atlas, v2_png, 32, 32, 2, 4, ["jump_0", "walk_1", "walk_0"])
    if u1["resolved_clips"]["yurume"] != [2, 1] or u1["resolved_clips"]["ziplama"] != [0]:
        raise RuntimeError(f"Sıra değişiminde kimlik eşlemesi bozuldu: {u1['resolved_clips']}")
    if u1["frames"][1]["pivot"] != [0.4, 0.9] or u1["broken_clips"]:
        raise RuntimeError("Pivot korunmadı veya beklenmeyen kırık klip")

    # 2. Silinen kare (jump_0 çıkarıldı): etkilenen klip ("ziplama") listelenmeli
    u2 = mod.reimport(atlas, v2_png, 32, 32, 2, 4, ["walk_0", "walk_1"])
    if u2["broken_clips"] != {"ziplama": ["jump_0"]}:
        raise RuntimeError(f"Silinen kare bildirimi hatalı: {u2['broken_clips']}")

    # 3. Hatalı aktarım (bozuk PNG) reddedilmeli ve önceki görüntü SHA-256 korunmalı
    bad_png = root / "bozuk.png"
    bad_png.write_bytes(b"BOZUK-PNG-VERISI")
    v2_sha = mod.sha256_file(img)
    failed = False
    try:
        mod.reimport(atlas, bad_png, 32, 32, 2, 4, ["walk_0", "walk_1"])
    except ValueError:
        failed = True
    if not failed or mod.sha256_file(img) != v2_sha:
        raise RuntimeError("Hatalı aktarım geri alınamadı")

    # 4. Açık rollback ile önceki v2 -> v1 dönüşünü doğrula
    mod.reimport(atlas, v2_png, 32, 32, 2, 4, ["walk_0", "walk_1"])
    restored = mod.rollback(atlas)
    if mod.sha256_file(img) != restored["image_sha256"]:
        raise RuntimeError("Rollback sonrası görüntü özeti eşleşmedi")

    print("atlas_ok grid=32x32+m2s4 reorder=yurume[2,1] broken=ziplama[jump_0] bad_rollback=sha_match")
