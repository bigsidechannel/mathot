"""#76: Görsel atlasını ızgara+boşlukla dilimle, pivot ata, yeniden içe aktarımda kimlik koru ve hatalı aktarımı geri al."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import struct
import tempfile
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"
ATLAS_MAX_FRAMES = 256
ATLAS_PATH_MAX_BYTES = 256
PNG_MAX_DIM = 16384
PNG_COLOR_TYPES = {
    0: (1, frozenset((1, 2, 4, 8, 16))),
    2: (3, frozenset((8, 16))),
    3: (1, frozenset((1, 2, 4, 8))),
    4: (2, frozenset((8, 16))),
    6: (4, frozenset((8, 16))),
}
FRAME_ID_CHARS = frozenset("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")


def _is_strict_int(val: object) -> bool:
    return isinstance(val, int) and not isinstance(val, bool)


def is_valid_atlas_image_path(rel: str) -> bool:
    if not isinstance(rel, str) or not rel:
        return False
    encoded = rel.encode("utf-8")
    if len(encoded) >= ATLAS_PATH_MAX_BYTES:
        return False
    if rel.startswith(("/", "\\")) or rel.endswith("/") or "\\" in rel or ":" in rel or "|" in rel:
        return False
    if any(ord(ch) < 32 or ord(ch) == 127 for ch in rel):
        return False
    parts = rel.split("/")
    if any(part in ("", ".", "..") for part in parts):
        return False
    last = parts[-1]
    return len(last) > 4 and last.lower().endswith(".png")


def is_valid_frame_id(frame_id: str) -> bool:
    return (
        isinstance(frame_id, str)
        and 1 <= len(frame_id) < 64
        and all(ch in FRAME_ID_CHARS for ch in frame_id)
    )


def validate_pivot(pivot: object) -> list[float]:
    if not isinstance(pivot, (list, tuple)) or len(pivot) != 2:
        raise ValueError(f"Geçersiz pivot biçimi: {pivot!r}")
    out: list[float] = []
    for item in pivot:
        if isinstance(item, bool) or not isinstance(item, (int, float)):
            raise ValueError(f"Geçersiz pivot sayısı: {pivot!r}")
        fv = float(item)
        if not math.isfinite(fv) or not (0.0 <= fv <= 1.0):
            raise ValueError(f"Pivot [0.0, 1.0] aralığında olmalı: {pivot!r}")
        out.append(fv)
    return out


def _atomic_write_bytes(target: Path, data: bytes) -> None:
    if not target.parent.is_dir():
        raise ValueError(f"Hedef dizin bulunamadı: {target.parent}")
    tmp_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb",
            dir=target.parent,
            prefix=f".{target.name}.",
            suffix=".tmp",
            delete=False,
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(data)
            fh.flush()
            os.fsync(fh.fileno())
        os.replace(tmp_path, target)
        tmp_path = None
    finally:
        if tmp_path is not None and tmp_path.exists():
            tmp_path.unlink()


def _restore_bytes(path: Path, previous: bytes | None) -> None:
    if previous is None:
        if path.exists() or path.is_symlink():
            path.unlink()
    else:
        _atomic_write_bytes(path, previous)


def _validate_png_bytes(data: bytes, label: str) -> tuple[int, int]:
    if len(data) < 33 or data[:8] != PNG_SIG:
        raise ValueError(f"Geçersiz PNG: {label}")
    pos = 8
    seen_ihdr = False
    seen_plte = False
    idat_chunks: list[bytes] = []
    seen_iend = False
    w = h = bit_depth = color_type = interlace = channels = 0

    while pos < len(data):
        if pos + 8 > len(data):
            raise ValueError(f"Kesik PNG chunk başlığı: {label}")
        length, ctype = struct.unpack(">I4s", data[pos:pos + 8])
        pos += 8
        if pos + length + 4 > len(data):
            raise ValueError(f"Kesik PNG chunk verisi: {label}")
        cdata = data[pos:pos + length]
        pos += length
        (crc_expected,) = struct.unpack(">I", data[pos:pos + 4])
        pos += 4
        crc_actual = zlib.crc32(ctype + cdata) & 0xFFFFFFFF
        if crc_actual != crc_expected:
            raise ValueError(f"PNG CRC32 uyuşmuyor ({ctype!r}): {label}")
        if seen_iend:
            raise ValueError(f"IEND sonrası beklenmeyen veri: {label}")
        if not seen_ihdr:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"PNG ilk chunk IHDR (13 bayt) olmalı: {label}")
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", cdata)
            if not (1 <= w <= PNG_MAX_DIM and 1 <= h <= PNG_MAX_DIM):
                raise ValueError(f"Geçersiz PNG boyutu ({w}x{h}): {label}")
            spec = PNG_COLOR_TYPES.get(color_type)
            if spec is None or bit_depth not in spec[1]:
                raise ValueError(
                    f"Desteklenmeyen PNG renk/derinlik ({color_type}/{bit_depth}): {label}"
                )
            if comp != 0 or filt != 0 or interlace not in (0, 1):
                raise ValueError(f"Geçersiz PNG sıkıştırma/filtre/interlace: {label}")
            channels = spec[0]
            seen_ihdr = True
        elif ctype == b"IHDR":
            raise ValueError(f"Yinelenen PNG IHDR chunk: {label}")
        elif ctype == b"PLTE":
            if seen_plte or idat_chunks or length == 0 or (length % 3) != 0:
                raise ValueError(f"Geçersiz PNG PLTE chunk: {label}")
            seen_plte = True
        elif ctype == b"IDAT":
            if color_type == 3 and not seen_plte:
                raise ValueError(f"İndeksli PNG için IDAT öncesi PLTE zorunlu: {label}")
            idat_chunks.append(cdata)
        elif ctype == b"IEND":
            if length != 0:
                raise ValueError(f"PNG IEND sıfır uzunlukta olmalı: {label}")
            seen_iend = True

    if not seen_ihdr or not idat_chunks or not seen_iend or pos != len(data):
        raise ValueError(f"Eksik veya kesik PNG yapısı: {label}")
    if color_type == 3 and not seen_plte:
        raise ValueError(f"İndeksli PNG PLTE eksik: {label}")
    try:
        raw_pixels = zlib.decompress(b"".join(idat_chunks))
    except zlib.error as exc:
        raise ValueError(f"Bozuk PNG IDAT zlib akışı: {label}") from exc
    if interlace == 0:
        row_bytes = (w * channels * bit_depth + 7) // 8
        expected_len = h * (1 + row_bytes)
        if len(raw_pixels) != expected_len:
            raise ValueError(f"PNG piksel verisi uzunluğu uyuşmuyor: {label}")
    return w, h


def png_size(path: Path) -> tuple[int, int]:
    if not path.is_file():
        raise ValueError(f"PNG dosyası bulunamadı veya düzenli dosya değil: {path}")
    return _validate_png_bytes(path.read_bytes(), str(path))


def sha256_file(path: Path) -> str:
    if not path.is_file():
        raise ValueError(f"Dosya bulunamadı: {path}")
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _validate_grid_params(cell_w: int, cell_h: int, margin: int, spacing: int) -> None:
    if not _is_strict_int(cell_w) or not _is_strict_int(cell_h) or cell_w <= 0 or cell_h <= 0:
        raise ValueError("Hücre boyutları (cell_w, cell_h) pozitif tam sayı olmalı")
    if not _is_strict_int(margin) or not _is_strict_int(spacing) or margin < 0 or spacing < 0:
        raise ValueError("Kenar boşluğu ve aralık (margin, spacing) negatif olamaz")


def slice_grid(
    img_w: int,
    img_h: int,
    cell_w: int,
    cell_h: int,
    margin: int,
    spacing: int,
    frame_ids: list[str],
    pivots: dict[str, tuple[float, float]],
) -> list[dict]:
    if not _is_strict_int(img_w) or not _is_strict_int(img_h) or img_w <= 0 or img_h <= 0:
        raise ValueError("Görsel boyutları pozitif tam sayı olmalı")
    _validate_grid_params(cell_w, cell_h, margin, spacing)
    if img_w < 2 * margin + cell_w or img_h < 2 * margin + cell_h:
        raise ValueError("Izgara ölçüsü görsele sığmıyor")
    if not isinstance(frame_ids, list) or not frame_ids:
        raise ValueError("Kare kimlik listesi boş olamaz")
    if len(frame_ids) > ATLAS_MAX_FRAMES:
        raise ValueError(f"Kare sayısı sınırı ({ATLAS_MAX_FRAMES}) aşıldı")
    seen_ids: set[str] = set()
    for fid in frame_ids:
        if not is_valid_frame_id(fid):
            raise ValueError(f"Geçersiz kare kimliği: {fid!r}")
        if fid in seen_ids:
            raise ValueError(f"Yinelenen kare kimliği: {fid}")
        seen_ids.add(fid)
    if not isinstance(pivots, dict):
        raise ValueError("Pivot eşlemesi sözlük olmalı")
    clean_pivots: dict[str, list[float]] = {}
    for fid, pval in pivots.items():
        if not is_valid_frame_id(fid):
            raise ValueError(f"Pivot için geçersiz kare kimliği: {fid!r}")
        clean_pivots[fid] = validate_pivot(pval)

    cols = (img_w - 2 * margin + spacing) // (cell_w + spacing)
    rows = (img_h - 2 * margin + spacing) // (cell_h + spacing)
    if cols <= 0 or rows <= 0:
        raise ValueError("Izgara ölçüsü görsele sığmıyor")
    if len(frame_ids) > cols * rows:
        raise ValueError(
            f"Kare sayısı ({len(frame_ids)}) ızgara kapasitesini ({cols * rows}) aşıyor"
        )

    frames = []
    idx = 0
    for r in range(rows):
        for c in range(cols):
            if idx >= len(frame_ids):
                break
            fid = frame_ids[idx]
            pv = clean_pivots.get(fid, [0.5, 0.5])
            frames.append(
                {
                    "id": fid,
                    "index": idx,
                    "col": c,
                    "row": r,
                    "x": margin + c * (cell_w + spacing),
                    "y": margin + r * (cell_h + spacing),
                    "w": cell_w,
                    "h": cell_h,
                    "pivot": [pv[0], pv[1]],
                }
            )
            idx += 1
    return frames


def _validate_clips(clips: object) -> dict[str, list[str]]:
    if not isinstance(clips, dict):
        raise ValueError("Klip tanımı sözlük olmalı")
    clean: dict[str, list[str]] = {}
    for cname, fids in clips.items():
        if (
            not isinstance(cname, str)
            or not cname
            or any(ord(ch) < 32 or ord(ch) == 127 for ch in cname)
        ):
            raise ValueError(f"Geçersiz klip adı: {cname!r}")
        if not isinstance(fids, list):
            raise ValueError(f"Klip kare listesi dizi olmalı ({cname})")
        clean_ids: list[str] = []
        for fid in fids:
            if not is_valid_frame_id(fid):
                raise ValueError(f"Klip içinde geçersiz kare kimliği ({cname}): {fid!r}")
            clean_ids.append(fid)
        clean[cname] = clean_ids
    return clean


def resolve_clips(frames: list[dict], clips: dict[str, list[str]]) -> tuple[dict, dict]:
    clean_clips = _validate_clips(clips)
    by_id = {f["id"]: f for f in frames}
    resolved = {}
    broken = {}
    for cname, fids in clean_clips.items():
        missing = [fid for fid in fids if fid not in by_id]
        if missing:
            broken[cname] = missing
        resolved[cname] = [by_id[fid]["index"] for fid in fids if fid in by_id]
    return resolved, broken


def _load_json_object(path: Path, label: str) -> tuple[bytes, dict]:
    if not path.is_file():
        raise ValueError(f"{label} dosyası bulunamadı veya düzenli dosya değil: {path}")
    raw = path.read_bytes()
    try:
        doc = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise ValueError(f"Bozuk {label} JSON verisi: {path}") from exc
    if not isinstance(doc, dict):
        raise ValueError(f"{label} kök değeri JSON nesnesi olmalı: {path}")
    return raw, doc


def validate_atlas_doc(doc: dict, atlas_dir: Path) -> Path:
    if not isinstance(doc, dict):
        raise ValueError("Atlas belgesi JSON nesnesi olmalı")
    if doc.get("format") != "mathot-atlas-v1":
        raise ValueError(f"Desteklenmeyen atlas biçimi: {doc.get('format')!r}")
    image = doc.get("image")
    if not is_valid_atlas_image_path(image):
        raise ValueError(f"Geçersiz veya güvensiz atlas görsel yolu: {image!r}")
    img_path = atlas_dir / image
    if img_path.is_symlink():
        raise ValueError(f"Atlas görsel yolu sembolik bağlantı olamaz: {img_path}")
    base_dir = atlas_dir.resolve()
    if not img_path.resolve().is_relative_to(base_dir):
        raise ValueError(f"Atlas görsel yolu dizin dışına çıkıyor: {image}")
    frames = doc.get("frames")
    if not isinstance(frames, list) or len(frames) > ATLAS_MAX_FRAMES:
        raise ValueError("Atlas frames alanı geçersiz veya sınır dışı")
    seen_ids: set[str] = set()
    for f in frames:
        if not isinstance(f, dict):
            raise ValueError("Atlas kare girişi nesne olmalı")
        fid = f.get("id")
        if not is_valid_frame_id(fid):
            raise ValueError(f"Atlas içinde geçersiz kare kimliği: {fid!r}")
        if fid in seen_ids:
            raise ValueError(f"Atlas içinde yinelenen kare kimliği: {fid}")
        seen_ids.add(fid)
        validate_pivot(f.get("pivot", [0.5, 0.5]))
    _validate_clips(doc.get("clips"))
    return img_path


def _write_atlas_with_backup(
    img_path: Path,
    atlas_path: Path,
    new_img_bytes: bytes,
    new_atlas_bytes: bytes,
) -> None:
    bak_img = Path(str(img_path) + ".bak")
    bak_atlas = Path(str(atlas_path) + ".bak")
    old_img_bytes = img_path.read_bytes()
    old_atlas_bytes = atlas_path.read_bytes()
    prev_bak_img = bak_img.read_bytes() if bak_img.is_file() else None
    prev_bak_atlas = bak_atlas.read_bytes() if bak_atlas.is_file() else None
    if bak_img.is_symlink() or (bak_img.exists() and not bak_img.is_file()):
        raise ValueError(f"Yedek görsel yolu düzenli dosya değil: {bak_img}")
    if bak_atlas.is_symlink() or (bak_atlas.exists() and not bak_atlas.is_file()):
        raise ValueError(f"Yedek atlas yolu düzenli dosya değil: {bak_atlas}")
    try:
        _atomic_write_bytes(bak_img, old_img_bytes)
        _atomic_write_bytes(bak_atlas, old_atlas_bytes)
        _atomic_write_bytes(img_path, new_img_bytes)
        _atomic_write_bytes(atlas_path, new_atlas_bytes)
    except Exception:
        _restore_bytes(img_path, old_img_bytes)
        _restore_bytes(atlas_path, old_atlas_bytes)
        _restore_bytes(bak_img, prev_bak_img)
        _restore_bytes(bak_atlas, prev_bak_atlas)
        raise


def init_atlas(
    atlas_path: Path,
    src_png: Path,
    cell_w: int,
    cell_h: int,
    margin: int,
    spacing: int,
    frame_ids: list[str],
    clips: dict[str, list[str]] | None = None,
    pivots: dict[str, tuple[float, float]] | None = None,
) -> dict:
    if not atlas_path.parent.is_dir():
        raise ValueError(f"Atlas dizini bulunamadı: {atlas_path.parent}")
    if atlas_path.exists() and not atlas_path.is_file():
        raise ValueError(f"Atlas yolu düzenli dosya değil: {atlas_path}")
    if atlas_path.is_symlink():
        raise ValueError(f"Atlas yolu sembolik bağlantı olamaz: {atlas_path}")
    if src_png.is_symlink() or any(p.is_symlink() for p in src_png.parents) or not src_png.is_file():
        raise ValueError(f"Kaynak PNG bulunamadı veya düzenli dosya değil: {src_png}")
    png_bytes = src_png.read_bytes()
    w, h = _validate_png_bytes(png_bytes, str(src_png))
    img_name = src_png.name
    if not is_valid_atlas_image_path(img_name):
        raise ValueError(f"Geçersiz kaynak PNG dosya adı: {img_name!r}")
    img_path = atlas_path.parent / img_name
    if img_path.is_symlink() or (img_path.exists() and not img_path.is_file()):
        raise ValueError(f"Hedef görsel yolu düzenli dosya değil: {img_path}")
    if not img_path.resolve().is_relative_to(atlas_path.parent.resolve()):
        raise ValueError(f"Hedef görsel yolu dizin dışına çıkıyor: {img_name}")

    clean_clips = _validate_clips(clips or {})
    frames = slice_grid(w, h, cell_w, cell_h, margin, spacing, frame_ids, pivots or {})
    resolved, broken = resolve_clips(frames, clean_clips)
    doc = {
        "format": "mathot-atlas-v1",
        "image": img_name,
        "image_sha256": _sha256_bytes(png_bytes),
        "cell_w": cell_w,
        "cell_h": cell_h,
        "margin": margin,
        "spacing": spacing,
        "frames": frames,
        "clips": clean_clips,
        "resolved_clips": resolved,
        "broken_clips": broken,
    }
    doc_bytes = json.dumps(doc, ensure_ascii=False, indent=2).encode("utf-8")
    prev_img = img_path.read_bytes() if img_path.is_file() else None
    prev_atlas = atlas_path.read_bytes() if atlas_path.is_file() else None
    try:
        if src_png.resolve() != img_path.resolve():
            _atomic_write_bytes(img_path, png_bytes)
        _atomic_write_bytes(atlas_path, doc_bytes)
    except Exception:
        if src_png.resolve() != img_path.resolve():
            _restore_bytes(img_path, prev_img)
        _restore_bytes(atlas_path, prev_atlas)
        raise
    return doc


def reimport(
    atlas_path: Path,
    new_png: Path,
    cell_w: int,
    cell_h: int,
    margin: int,
    spacing: int,
    new_order: list[str],
    *,
    strict_clips: bool = False,
) -> dict:
    if atlas_path.is_symlink():
        raise ValueError(f"Atlas yolu sembolik bağlantı olamaz: {atlas_path}")
    _, old = _load_json_object(atlas_path, "atlas")
    img_path = validate_atlas_doc(old, atlas_path.parent)
    if not img_path.is_file():
        raise ValueError(f"Mevcut atlas görseli bulunamadı: {img_path}")
    _validate_png_bytes(img_path.read_bytes(), str(img_path))
    if new_png.is_symlink() or any(p.is_symlink() for p in new_png.parents) or not new_png.is_file():
        raise ValueError(f"Yeni PNG bulunamadı veya düzenli dosya değil: {new_png}")
    new_png_bytes = new_png.read_bytes()
    w, h = _validate_png_bytes(new_png_bytes, str(new_png))

    pivots = {f["id"]: tuple(validate_pivot(f.get("pivot", [0.5, 0.5]))) for f in old["frames"]}
    frames = slice_grid(w, h, cell_w, cell_h, margin, spacing, new_order, pivots)
    resolved, broken = resolve_clips(frames, old["clips"])
    if strict_clips and broken:
        raise ValueError(f"Silinen kare nedeniyle kırılan klipler var: {broken}")

    updated = {
        "format": "mathot-atlas-v1",
        "image": old["image"],
        "image_sha256": _sha256_bytes(new_png_bytes),
        "cell_w": cell_w,
        "cell_h": cell_h,
        "margin": margin,
        "spacing": spacing,
        "frames": frames,
        "clips": old["clips"],
        "resolved_clips": resolved,
        "broken_clips": broken,
    }
    updated_bytes = json.dumps(updated, ensure_ascii=False, indent=2).encode("utf-8")
    _write_atlas_with_backup(img_path, atlas_path, new_png_bytes, updated_bytes)
    return updated


def rollback(atlas_path: Path) -> dict:
    if atlas_path.is_symlink():
        raise ValueError(f"Atlas yolu sembolik bağlantı olamaz: {atlas_path}")
    _, old = _load_json_object(atlas_path, "atlas")
    img_path = validate_atlas_doc(old, atlas_path.parent)
    bak_img = Path(str(img_path) + ".bak")
    bak_atlas = Path(str(atlas_path) + ".bak")
    if bak_img.is_symlink() or not bak_img.is_file():
        raise ValueError(f"Yedek görsel bulunamadı veya düzenli dosya değil: {bak_img}")
    if bak_atlas.is_symlink() or not bak_atlas.is_file():
        raise ValueError(f"Yedek atlas bulunamadı veya düzenli dosya değil: {bak_atlas}")

    bak_atlas_bytes, bak_doc = _load_json_object(bak_atlas, "atlas yedeği")
    validate_atlas_doc(bak_doc, atlas_path.parent)
    if bak_doc["image"] != old["image"]:
        raise ValueError(
            f"Yedek atlas görsel adı eşleşmiyor: {bak_doc['image']} != {old['image']}"
        )
    bak_img_bytes = bak_img.read_bytes()
    _validate_png_bytes(bak_img_bytes, str(bak_img))
    expected_sha = bak_doc.get("image_sha256")
    if expected_sha is not None and (
        not isinstance(expected_sha, str) or _sha256_bytes(bak_img_bytes) != expected_sha.lower()
    ):
        raise ValueError(f"Yedek görsel SHA-256 özeti uyuşmuyor: {bak_img}")

    prev_img = img_path.read_bytes() if img_path.is_file() else None
    prev_atlas = atlas_path.read_bytes()
    try:
        _atomic_write_bytes(img_path, bak_img_bytes)
        _atomic_write_bytes(atlas_path, bak_atlas_bytes)
    except Exception:
        _restore_bytes(img_path, prev_img)
        _restore_bytes(atlas_path, prev_atlas)
        raise
    return bak_doc


def _parse_frames_arg(raw: str) -> list[str]:
    if not raw:
        raise ValueError("--frames boş olamaz")
    return raw.split(",")


def _parse_clip_args(items: list[str]) -> dict[str, list[str]]:
    clips: dict[str, list[str]] = {}
    for item in items:
        if "=" not in item:
            raise ValueError(f"Geçersiz --clip biçimi (<ad>=<id1,id2>): {item!r}")
        name, raw_ids = item.split("=", 1)
        if not name or not raw_ids:
            raise ValueError(f"Geçersiz --clip değeri: {item!r}")
        if name in clips:
            raise ValueError(f"Yinelenen klip adı: {name}")
        clips[name] = raw_ids.split(",")
    return clips


def _parse_pivot_args(items: list[str]) -> dict[str, tuple[float, float]]:
    pivots: dict[str, tuple[float, float]] = {}
    for item in items:
        if "=" not in item:
            raise ValueError(f"Geçersiz --pivot biçimi (<id>=<px,py>): {item!r}")
        fid, raw_xy = item.split("=", 1)
        parts = raw_xy.split(",")
        if len(parts) != 2:
            raise ValueError(f"Geçersiz --pivot koordinatı: {item!r}")
        try:
            px, py = float(parts[0]), float(parts[1])
        except ValueError as exc:
            raise ValueError(f"Geçersiz --pivot sayısı: {item!r}") from exc
        if fid in pivots:
            raise ValueError(f"Yinelenen pivot tanımı: {fid}")
        pv = validate_pivot((px, py))
        pivots[fid] = (pv[0], pv[1])
    return pivots


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--atlas", required=True)
    p.add_argument("--rollback", action="store_true")
    p.add_argument("--reimport", default="")
    p.add_argument("--init", default="")
    p.add_argument("--cell-w", type=int, default=None)
    p.add_argument("--cell-h", type=int, default=None)
    p.add_argument("--margin", type=int, default=0)
    p.add_argument("--spacing", type=int, default=0)
    p.add_argument("--frames", default="")
    p.add_argument("--clip", action="append", default=[])
    p.add_argument("--pivot", action="append", default=[])
    p.add_argument("--strict-clips", action="store_true")
    args = p.parse_args()

    try:
        actions = int(bool(args.rollback)) + int(bool(args.reimport)) + int(bool(args.init))
        if actions != 1:
            raise ValueError("Tam bir eylem seçilmeli: --rollback, --reimport veya --init")
        atlas_path = Path(args.atlas)
        if args.rollback:
            if (
                args.cell_w is not None
                or args.cell_h is not None
                or args.margin != 0
                or args.spacing != 0
                or args.frames
                or args.clip
                or args.pivot
                or args.strict_clips
            ):
                raise ValueError("--rollback diğer aktarım seçenekleriyle birlikte kullanılamaz")
            res = rollback(atlas_path)
        elif args.reimport:
            if args.clip or args.pivot:
                raise ValueError("--clip ve --pivot yalnızca --init ile kullanılabilir")
            if args.cell_w is None or args.cell_h is None or not args.frames:
                raise ValueError("--reimport için --cell-w, --cell-h ve --frames zorunludur")
            res = reimport(
                atlas_path,
                Path(args.reimport),
                args.cell_w,
                args.cell_h,
                args.margin,
                args.spacing,
                _parse_frames_arg(args.frames),
                strict_clips=args.strict_clips,
            )
        else:
            if args.strict_clips:
                raise ValueError("--strict-clips yalnızca --reimport ile kullanılabilir")
            if args.cell_w is None or args.cell_h is None or not args.frames:
                raise ValueError("--init için --cell-w, --cell-h ve --frames zorunludur")
            res = init_atlas(
                atlas_path,
                Path(args.init),
                args.cell_w,
                args.cell_h,
                args.margin,
                args.spacing,
                _parse_frames_arg(args.frames),
                clips=_parse_clip_args(args.clip),
                pivots=_parse_pivot_args(args.pivot),
            )
    except (ValueError, OSError) as exc:
        raise SystemExit(f"Hata: {exc}") from exc

    print(json.dumps(res, ensure_ascii=False))


if __name__ == "__main__":
    main()
