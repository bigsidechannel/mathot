"""#76: Görsel atlası dilimleme, pivot, yeniden sıralamada kimlik koruma, silinen kare bildirimi ve geri alma testi."""
import sys

sys.dont_write_bytecode = True

import argparse
import errno
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import stat
import struct
import tempfile
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"
VERSION_RE = re.compile(r"^\d+\.\d+\.\d+$")
WIN_RESERVED = frozenset(
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
PROTECTED_REPO_SUBDIRS = (
    "src",
    "include",
    "docs",
    "scripts",
    "tests",
    "examples",
    "tools",
    "cmake",
    "assets",
    "third_party",
    ".git",
)
SHOT_CLEAN_EXTS = (".png",)
EXPECTED_SHOT_NAMES = ("atlas-v1.png", "atlas-v2.png")
REQUIRED_ATLAS_CALLABLES = (
    "init_atlas",
    "reimport",
    "rollback",
    "slice_grid",
    "resolve_clips",
    "sha256_file",
)


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str):
        raise ValueError(f"Geçersiz komut argümanı: {message}")


def _require_safe_path_str(raw: Path | str, label: str) -> tuple[Path, str]:
    text = str(raw)
    if not text or not text.strip():
        raise ValueError(f"{label} boş olamaz.")
    if any(ord(ch) < 32 or ord(ch) == 127 for ch in text):
        raise ValueError(f"{label} geçersiz kontrol karakteri içeriyor: {text!r}")
    return Path(text), text


def _is_blocked_system_path(path: Path, raw_text: str) -> bool:
    if raw_text.startswith(("\\\\.\\", "\\\\?\\")):
        return True
    norm = str(path).replace("\\", "/")
    if norm in ("/dev", "/proc", "/sys") or norm.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    for part in norm.split("/"):
        if not part:
            continue
        stem = part.split(".", 1)[0].upper()
        if stem in WIN_RESERVED:
            return True
    return False


def _walk_check_no_symlinks(abs_raw: Path, expect_final_dir: bool, label: str) -> tuple[bool, Path]:
    anchor = Path(abs_raw.anchor) if abs_raw.anchor else Path("/")
    parts = [p for p in abs_raw.parts[1:] if p != ""]
    if not parts:
        st = os.lstat(anchor)
        if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
            raise ValueError(f"{label} kök dizini geçersiz: {abs_raw}")
        return True, anchor.resolve(strict=True)
    cur = anchor
    last_idx = len(parts) - 1
    for idx, part in enumerate(parts):
        if part == ".":
            continue
        if part == "..":
            cur = cur.parent
            continue
        cur = cur / part
        if os.path.lexists(cur):
            st = os.lstat(cur)
            if stat.S_ISLNK(st.st_mode):
                raise ValueError(f"Sembolik bağlantı {label} yolunda kullanılamaz: {cur}")
            is_last = idx == last_idx
            if not is_last or expect_final_dir:
                if not stat.S_ISDIR(st.st_mode):
                    raise ValueError(f"{label} yolu veya üst yolu bir klasör değil: {cur}")
            else:
                if not stat.S_ISREG(st.st_mode):
                    raise ValueError(f"{label} normal bir dosya değil: {cur}")
    existed = os.path.lexists(abs_raw)
    if existed:
        return True, abs_raw.resolve(strict=True)
    parent = abs_raw
    missing: list[str] = []
    while not os.path.lexists(parent):
        if parent == parent.parent:
            raise ValueError(f"Geçersiz {label}: {abs_raw}")
        missing.append(parent.name)
        parent = parent.parent
    resolved = parent.resolve(strict=True)
    for part in reversed(missing):
        resolved = resolved / part
    return False, resolved


def _is_protected_repo_path(resolved: Path, repo_resolved: Path) -> bool:
    if resolved == repo_resolved:
        return True
    for sub in PROTECTED_REPO_SUBDIRS:
        sub_path = repo_resolved / sub
        if resolved == sub_path or resolved.is_relative_to(sub_path):
            return True
    return False


def _fsync_directory(path: Path) -> None:
    if os.name == "nt":
        return
    try:
        fd = os.open(path, os.O_RDONLY)
    except OSError:
        return
    try:
        os.fsync(fd)
    except OSError as exc:
        if exc.errno not in (errno.EINVAL, errno.EROFS, errno.EBADF):
            raise
    finally:
        os.close(fd)


def _ensure_dir_tracked(abs_raw: Path) -> list[Path]:
    created: list[Path] = []
    missing: list[Path] = []
    cur = abs_raw
    while not os.path.lexists(cur):
        if cur == cur.parent:
            break
        missing.append(cur)
        cur = cur.parent
    for directory in reversed(missing):
        directory.mkdir(exist_ok=False)
        created.append(directory)
    return created


def _cleanup_created_dirs(created: list[Path]) -> None:
    for directory in reversed(created):
        try:
            directory.rmdir()
        except OSError:
            pass


def _validate_regular_file(raw: Path | str, label: str, *, require_nonempty: bool = True) -> Path:
    path_raw, path_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(path_raw, path_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {path_raw}")
    abs_raw = path_raw if path_raw.is_absolute() else (Path.cwd() / path_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, False, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {path_raw}")
    st = os.lstat(abs_raw)
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
        raise ValueError(f"{label} geçerli bir normal dosya değil: {path_raw}")
    if require_nonempty and st.st_size <= 0:
        raise ValueError(f"{label} boş olamaz: {path_raw}")
    if _is_blocked_system_path(resolved, path_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {path_raw}")
    return resolved


def _validate_repo_root(raw: str | None) -> tuple[Path, str]:
    if raw is None:
        root_raw = Path(__file__).resolve().parents[1]
        root_text = str(root_raw)
    else:
        root_raw, root_text = _require_safe_path_str(raw, "Depo kökü")
    if _is_blocked_system_path(root_raw, root_text):
        raise ValueError(f"Sistem veya aygıt yolu depo kökü olamaz: {root_raw}")
    abs_raw = root_raw if root_raw.is_absolute() else (Path.cwd() / root_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, "depo kökü")
    if not existed:
        raise ValueError(f"Depo kökü bulunamadı: {root_raw}")
    if _is_blocked_system_path(resolved, root_text):
        raise ValueError(f"Sistem veya aygıt yolu depo kökü olamaz: {root_raw}")
    version_file = _validate_regular_file(resolved / "VERSION", "VERSION", require_nonempty=True)
    version = version_file.read_text(encoding="utf-8", errors="strict").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION biçimi: {version!r}")
    return resolved, version


def _validate_shots_dir(
    raw: str,
    repo_resolved: Path,
    clean_exts: tuple[str, ...],
) -> tuple[Path, Path]:
    dir_raw, dir_text = _require_safe_path_str(raw, "--shots-dir")
    if _is_blocked_system_path(dir_raw, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu --shots-dir olamaz: {dir_raw}")
    abs_raw = dir_raw if dir_raw.is_absolute() else (Path.cwd() / dir_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, "--shots-dir")
    if _is_blocked_system_path(resolved, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu --shots-dir olamaz: {dir_raw}")
    if _is_protected_repo_path(resolved, repo_resolved):
        raise ValueError(f"--shots-dir korumalı depo dizininde olamaz: {resolved}")
    if existed:
        for entry in resolved.iterdir():
            if entry.name.endswith(clean_exts):
                st = os.lstat(entry)
                if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                    raise ValueError(
                        f"--shots-dir içindeki mevcut PNG yolu normal dosya değil: {entry}"
                    )
    return abs_raw, resolved


def _validate_json_out(
    raw: str,
    flag_name: str,
    repo_resolved: Path,
    forbidden_files: set[Path],
    shots_resolved: Path | None,
    clean_exts: tuple[str, ...] = (),
) -> tuple[Path, Path]:
    out_raw, out_text = _require_safe_path_str(raw, flag_name)
    if _is_blocked_system_path(out_raw, out_text):
        raise ValueError(f"Sistem veya aygıt yolu {flag_name} olamaz: {out_raw}")
    abs_raw = out_raw if out_raw.is_absolute() else (Path.cwd() / out_raw)
    _, resolved = _walk_check_no_symlinks(abs_raw, False, flag_name)
    if _is_blocked_system_path(resolved, out_text):
        raise ValueError(f"Sistem veya aygıt yolu {flag_name} olamaz: {out_raw}")
    if _is_protected_repo_path(resolved, repo_resolved):
        raise ValueError(f"{flag_name} korumalı depo dizininde olamaz: {resolved}")
    if resolved in forbidden_files:
        raise ValueError(f"{flag_name} diğer dosyayla çakışamaz: {resolved}")
    if shots_resolved is not None and resolved.parent == shots_resolved and resolved.name.endswith(clean_exts):
        raise ValueError(f"{flag_name} --shots-dir içindeki PNG çıktısıyla çakışamaz: {resolved}")
    return abs_raw, resolved


def _write_bytes_atomic(path: Path, data: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if os.path.lexists(path):
        st = os.lstat(path)
        if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
            raise ValueError(f"Hedef dosya sembolik bağlantı veya normal olmayan dosya: {path}")
    tmp_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb", prefix=f".{path.name}.", suffix=".tmp", dir=path.parent, delete=False
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(data)
            fh.flush()
            os.fsync(fh.fileno())
        if os.path.lexists(path):
            st = os.lstat(path)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Hedef dosya sembolik bağlantı veya normal olmayan dosya: {path}")
        os.replace(tmp_path, path)
        tmp_path = None
        _fsync_directory(path.parent)
    finally:
        if tmp_path is not None:
            try:
                tmp_path.unlink()
            except OSError:
                pass


def _write_json_atomic(target_abs: Path, data: object) -> None:
    payload = (json.dumps(data, indent=2, ensure_ascii=False, allow_nan=False) + "\n").encode("utf-8")
    created_dirs = _ensure_dir_tracked(target_abs.parent)
    tmp_path: Path | None = None
    try:
        parent_dir = target_abs.parent.resolve(strict=True)
        final_path = parent_dir / target_abs.name
        if os.path.lexists(final_path):
            st = os.lstat(final_path)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Hedef JSON normal dosya değil: {final_path}")
        with tempfile.NamedTemporaryFile(
            mode="wb", prefix=f".{target_abs.name}.", suffix=".tmp", dir=parent_dir, delete=False
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(payload)
            fh.flush()
            os.fsync(fh.fileno())
        if os.path.lexists(final_path):
            st = os.lstat(final_path)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Hedef JSON normal dosya değil: {final_path}")
        os.replace(tmp_path, final_path)
        tmp_path = None
        _fsync_directory(parent_dir)
    except Exception:
        if tmp_path is not None:
            try:
                tmp_path.unlink()
            except OSError:
                pass
        _cleanup_created_dirs(created_dirs)
        raise


def _commit_staged_outputs(
    shots_abs: Path,
    stage_dir: Path,
    expected_names: tuple[str, ...],
    clean_exts: tuple[str, ...],
) -> tuple[list[str], object]:
    created_dirs = _ensure_dir_tracked(shots_abs)
    resolved_dir = shots_abs.resolve(strict=True)
    prior_files: dict[str, bytes] = {}
    for entry in sorted(resolved_dir.iterdir()):
        if entry.name.endswith(clean_exts):
            st = os.lstat(entry)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                _cleanup_created_dirs(created_dirs)
                raise RuntimeError(
                    f"--shots-dir içindeki mevcut PNG yolu normal dosya değil: {entry}"
                )
            prior_files[entry.name] = entry.read_bytes()

    staged_data = {name: (stage_dir / name).read_bytes() for name in expected_names}
    written_names: list[str] = []
    removed_names: list[str] = []

    def rollback() -> None:
        for name in written_names:
            target = resolved_dir / name
            if name in prior_files:
                try:
                    _write_bytes_atomic(target, prior_files[name])
                except OSError:
                    pass
            else:
                try:
                    target.unlink()
                except OSError:
                    pass
        for name in removed_names:
            try:
                _write_bytes_atomic(resolved_dir / name, prior_files[name])
            except OSError:
                pass
        _fsync_directory(resolved_dir)
        _cleanup_created_dirs(created_dirs)

    try:
        for name, data in staged_data.items():
            _write_bytes_atomic(resolved_dir / name, data)
            written_names.append(name)
        for old_name in sorted(prior_files):
            if old_name not in staged_data:
                (resolved_dir / old_name).unlink()
                removed_names.append(old_name)
        _fsync_directory(resolved_dir)
    except Exception:
        rollback()
        raise
    return list(expected_names), rollback


def _fnv1a64_hex(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def _read_png_validated(path: Path, label: str) -> tuple[int, int, bytes, bytes, str]:
    resolved = _validate_regular_file(path, label, require_nonempty=True)
    data = resolved.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG dosyası ({label}): {resolved}")
    offset = 8
    ihdr_seen = iend_seen = False
    width = height = bit_depth = color_type = interlace = 0
    idat_parts: list[bytes] = []
    while offset + 12 <= len(data):
        (length,) = struct.unpack_from(">I", data, offset)
        ctype = data[offset + 4 : offset + 8]
        p_start = offset + 8
        p_end = p_start + length
        crc_end = p_end + 4
        if crc_end > len(data):
            raise RuntimeError(f"PNG parçası kesik ({label}): {resolved}")
        payload = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        if crc_got != (zlib.crc32(ctype + payload) & 0xFFFFFFFF):
            raise RuntimeError(f"PNG CRC32 uyuşmuyor ({label}): {resolved}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise RuntimeError(f"PNG IHDR geçersiz ({label}): {resolved}")
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(
                ">IIBBBBB", payload
            )
            if (
                width <= 0
                or height <= 0
                or bit_depth != 8
                or color_type != 6
                or comp != 0
                or filt != 0
                or interlace != 0
            ):
                raise RuntimeError(
                    f"Desteklenmeyen PNG biçimi ({label}): {width}x{height} "
                    f"depth={bit_depth} color={color_type}"
                )
            ihdr_seen = True
        elif ctype == b"IDAT" and length > 0:
            idat_parts.append(payload)
        elif ctype == b"IEND":
            if length != 0:
                raise RuntimeError(f"PNG IEND geçersiz ({label}): {resolved}")
            offset = crc_end
            iend_seen = True
            break
        offset = crc_end
    if not ihdr_seen or not iend_seen or offset != len(data) or not idat_parts:
        raise RuntimeError(f"PNG yapısı eksik veya fazladan veri içeriyor ({label}): {resolved}")
    bpp = 4
    stride = width * bpp
    try:
        raw = zlib.decompress(b"".join(idat_parts))
    except zlib.error as exc:
        raise RuntimeError(f"PNG IDAT açılamadı ({label}): {resolved}") from exc
    expected_len = height * (1 + stride)
    if len(raw) != expected_len:
        raise RuntimeError(
            f"PNG piksel verisi uzunluğu tutarsız ({label}): {len(raw)} != {expected_len}"
        )
    prev = bytearray(stride)
    cur = bytearray(stride)
    pixels = bytearray()
    px_hasher = hashlib.sha256()
    off = 0
    for _ in range(height):
        flt = raw[off]
        off += 1
        line = raw[off : off + stride]
        off += stride
        if flt == 0:
            cur[:] = line
        elif flt == 1:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + left) & 0xFF
        elif flt == 2:
            for i in range(stride):
                cur[i] = (line[i] + prev[i]) & 0xFF
        elif flt == 3:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif flt == 4:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                up = prev[i]
                ul = prev[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + _paeth(left, up, ul)) & 0xFF
        else:
            raise RuntimeError(f"Bilinmeyen PNG filtresi ({flt}, {label}): {resolved}")
        pixels.extend(cur)
        px_hasher.update(cur)
        prev, cur = cur, prev
    return width, height, data, bytes(pixels), px_hasher.hexdigest()


def make_quadrant_png(
    path: Path,
    w: int,
    h: int,
    colors: tuple[tuple[int, int, int, int], tuple[int, int, int, int], tuple[int, int, int, int], tuple[int, int, int, int]],
    bg: tuple[int, int, int, int] = (16, 18, 24, 255),
) -> None:
    def chunk(tag: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + tag
            + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        )

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            if 2 <= x < 34 and 2 <= y < 34:
                c = colors[0]
            elif 38 <= x < 70 and 2 <= y < 34:
                c = colors[1]
            elif 2 <= x < 34 and 38 <= y < 70:
                c = colors[2]
            elif 38 <= x < 70 and 38 <= y < 70:
                c = colors[3]
            else:
                c = bg
            raw.extend(c)
    idat = zlib.compress(bytes(raw))
    path.write_bytes(PNG_MAGIC + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b""))


def _load_atlas_module(path: Path):
    spec = importlib.util.spec_from_file_location("atlas_aktar", path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"atlas-aktar modülü yüklenemedi: {path}")
    mod = importlib.util.module_from_spec(spec)
    try:
        spec.loader.exec_module(mod)
    except Exception as exc:
        raise RuntimeError(f"atlas-aktar modülü çalıştırılamadı: {exc}") from exc
    for fn_name in REQUIRED_ATLAS_CALLABLES:
        if not callable(getattr(mod, fn_name, None)):
            raise RuntimeError(f"atlas-aktar modülünde gerekli fonksiyon eksik: {fn_name}")
    return mod


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(
        description="Görsel atlası dilimleme, pivot, yeniden sıralama, kırık klip ve geri alma testi."
    )
    parser.add_argument("--shots-dir", default=None, help="Atlas PNG çıktı dizini")
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    atlas_script = _validate_regular_file(
        repo_root / "scripts" / "atlas-aktar.py", "atlas-aktar.py", require_nonempty=True
    )

    shots_plan = None
    shots_resolved = None
    if args.shots_dir is not None:
        shots_plan = _validate_shots_dir(args.shots_dir, repo_root, SHOT_CLEAN_EXTS)
        shots_resolved = shots_plan[1]

    forbidden_files = {repo_root / "VERSION", atlas_script}
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out,
            "--json-out",
            repo_root,
            forbidden_files,
            shots_resolved,
            SHOT_CLEAN_EXTS,
        )

    mod = _load_atlas_module(atlas_script)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        stage_shots = root / "stage_shots"
        stage_shots.mkdir(parents=True, exist_ok=True)
        v1_src = stage_shots / "atlas-v1.png"
        v2_src = stage_shots / "atlas-v2.png"
        img = root / "atlas-v1.png"
        atlas = root / "hero.atlas"
        atlas_bak = root / "hero.atlas.bak"
        img_bak = root / "atlas-v1.png.bak"

        make_quadrant_png(
            v1_src,
            72,
            72,
            (
                (200, 80, 40, 255),
                (220, 160, 50, 255),
                (70, 130, 210, 255),
                (140, 90, 200, 255),
            ),
        )
        make_quadrant_png(
            v2_src,
            72,
            72,
            (
                (40, 200, 120, 255),
                (50, 190, 210, 255),
                (190, 210, 60, 255),
                (210, 70, 160, 255),
            ),
        )
        w1, h1, v1_bytes, v1_pixels, v1_px_sha = _read_png_validated(v1_src, "atlas-v1.png")
        w2, h2, v2_bytes, v2_pixels, v2_px_sha = _read_png_validated(v2_src, "atlas-v2.png")
        if (w1, h1) != (72, 72) or (w2, h2) != (72, 72) or v1_px_sha == v2_px_sha:
            raise RuntimeError("Atlas kaynak görüntüleri geçersiz veya birbirinin aynısı.")
        v1_sha256 = hashlib.sha256(v1_bytes).hexdigest()
        v1_fnv = _fnv1a64_hex(v1_bytes)
        v2_sha256 = hashlib.sha256(v2_bytes).hexdigest()
        v2_fnv = _fnv1a64_hex(v2_bytes)

        pivots = {"walk_0": (0.5, 1.0), "walk_1": (0.4, 0.9), "jump_0": (0.5, 0.5)}
        clips = {"yurume": ["walk_0", "walk_1"], "ziplama": ["jump_0"]}
        init_doc = mod.init_atlas(
            atlas, v1_src, 32, 32, 2, 4, ["walk_0", "walk_1", "jump_0"], clips=clips, pivots=pivots
        )
        frames = init_doc["frames"]
        if frames[0]["x"] != 2 or frames[0]["y"] != 2 or frames[1]["x"] != 38 or frames[2]["y"] != 38:
            raise RuntimeError(f"Izgara/boşluk koordinatları hatalı: {frames}")
        if frames[1]["pivot"] != [0.4, 0.9] or init_doc["broken_clips"]:
            raise RuntimeError(f"İlk atlas pivot veya kırık klip hatalı: {init_doc}")
        if init_doc["resolved_clips"] != {"yurume": [0, 1], "ziplama": [2]}:
            raise RuntimeError(f"İlk klip çözümlemesi hatalı: {init_doc['resolved_clips']}")
        _, _, init_bytes, init_pixels, _ = _read_png_validated(img, "atlas-v1.png")
        if (
            init_bytes != v1_bytes
            or init_pixels != v1_pixels
            or _fnv1a64_hex(init_bytes) != v1_fnv
            or mod.sha256_file(img) != v1_sha256
        ):
            raise RuntimeError("İlk atlas görüntüsü v1 kaynağıyla eşleşmiyor.")
        disk_doc = json.loads(atlas.read_text(encoding="utf-8", errors="strict"))
        if disk_doc.get("format") != "mathot-atlas-v1" or disk_doc.get("image_sha256") != v1_sha256:
            raise RuntimeError(f"İlk atlas JSON şeması hatalı: {disk_doc}")

        # 1. Atlas sırası değişsin (jump_0 -> 0, walk_1 -> 1, walk_0 -> 2): kimlikler ve pivotlar korunmalı
        u1 = mod.reimport(atlas, v2_src, 32, 32, 2, 4, ["jump_0", "walk_1", "walk_0"])
        if u1["resolved_clips"] != {"yurume": [2, 1], "ziplama": [0]}:
            raise RuntimeError(f"Sıra değişiminde kimlik eşlemesi bozuldu: {u1['resolved_clips']}")
        if u1["frames"][1]["pivot"] != [0.4, 0.9] or u1["broken_clips"]:
            raise RuntimeError("Pivot korunmadı veya beklenmeyen kırık klip.")
        _, _, cur_v2_bytes, cur_v2_pixels, _ = _read_png_validated(img, "atlas-v1.png")
        if (
            cur_v2_bytes != v2_bytes
            or cur_v2_pixels != v2_pixels
            or _fnv1a64_hex(cur_v2_bytes) != v2_fnv
            or mod.sha256_file(img) != v2_sha256
        ):
            raise RuntimeError("Yeniden içe aktarım sonrası görüntü v2 kaynağıyla eşleşmiyor.")
        if not atlas_bak.is_file() or not img_bak.is_file():
            raise RuntimeError("Yeniden içe aktarım sonrası yedek dosyalar oluşturulamadı.")
        bak_atlas_bytes = atlas_bak.read_bytes()
        bak_img_bytes = img_bak.read_bytes()
        if hashlib.sha256(bak_img_bytes).hexdigest() != v1_sha256 or _fnv1a64_hex(bak_img_bytes) != v1_fnv:
            raise RuntimeError("Yedek görüntü v1 özetiyle eşleşmiyor.")
        cur_v2_atlas_bytes = atlas.read_bytes()

        # 2. strict_clips=True ile silinen kare reddedilmeli ve v2 + v1 yedeği korunmalı
        strict_failed = False
        try:
            mod.reimport(atlas, v2_src, 32, 32, 2, 4, ["walk_0", "walk_1"], strict_clips=True)
        except ValueError:
            strict_failed = True
        if (
            not strict_failed
            or atlas.read_bytes() != cur_v2_atlas_bytes
            or img.read_bytes() != v2_bytes
            or atlas_bak.read_bytes() != bak_atlas_bytes
            or img_bak.read_bytes() != bak_img_bytes
        ):
            raise RuntimeError("strict_clips reddi mevcut atlas veya yedeği koruyamadı.")

        # 3. Bozuk/eksik/sembolik bağlantı PNG girdileri reddedilmeli ve v2 + v1 yedeği korunmalı
        bad_sig = root / "bozuk_imza.png"
        bad_sig.write_bytes(b"BOZUK-PNG-VERISI")
        bad_crc = root / "bozuk_crc.png"
        corrupted = bytearray(v2_bytes)
        corrupted[-20] ^= 0xFF
        bad_crc.write_bytes(bytes(corrupted))
        tiny_png = root / "kucuk.png"
        make_quadrant_png(
            tiny_png,
            16,
            16,
            ((1, 2, 3, 255), (4, 5, 6, 255), (7, 8, 9, 255), (10, 11, 12, 255)),
        )
        sym_png = root / "sembolik.png"
        bad_inputs: list[Path] = [bad_sig, bad_crc, tiny_png]
        try:
            os.symlink(v2_src, sym_png)
            bad_inputs.append(sym_png)
        except OSError:
            pass
        for bad_png in bad_inputs:
            failed = False
            try:
                mod.reimport(atlas, bad_png, 32, 32, 2, 4, ["walk_0", "walk_1"])
            except ValueError:
                failed = True
            if (
                not failed
                or mod.sha256_file(img) != v2_sha256
                or atlas.read_bytes() != cur_v2_atlas_bytes
                or img_bak.read_bytes() != bak_img_bytes
            ):
                raise RuntimeError(f"Hatalı aktarım ({bad_png.name}) reddedilmedi veya yedek bozuldu.")

        # 4. Gerçek v2 -> v1 rollback doğrulanmalı (SHA-256, FNV-1a ve çözülmüş piksel eşliği)
        restored = mod.rollback(atlas)
        _, _, rb_bytes, rb_pixels, rb_px_sha = _read_png_validated(img, "atlas-v1.png")
        if (
            restored.get("image_sha256") != v1_sha256
            or mod.sha256_file(img) != v1_sha256
            or _fnv1a64_hex(rb_bytes) != v1_fnv
            or rb_pixels != v1_pixels
            or rb_px_sha != v1_px_sha
        ):
            raise RuntimeError("Rollback v2 -> v1 dönüşünde özet veya piksel eşleşmedi.")

        # 5. Silinen kare (jump_0 çıkarıldı): kırık klip listelenmeli ve tekrar rollback v1'e dönmeli
        u2 = mod.reimport(atlas, v2_src, 32, 32, 2, 4, ["walk_0", "walk_1"])
        if u2["broken_clips"] != {"ziplama": ["jump_0"]}:
            raise RuntimeError(f"Silinen kare bildirimi hatalı: {u2['broken_clips']}")
        restored2 = mod.rollback(atlas)
        _, _, rb2_bytes, rb2_pixels, _ = _read_png_validated(img, "atlas-v1.png")
        if (
            restored2.get("image_sha256") != v1_sha256
            or _fnv1a64_hex(rb2_bytes) != v1_fnv
            or rb2_pixels != v1_pixels
        ):
            raise RuntimeError("İkinci rollback v2 -> v1 dönüşü başarısız.")

        committed_shots: list[str] = []
        shots_rollback = None
        if shots_plan is not None:
            committed_shots, shots_rollback = _commit_staged_outputs(
                shots_plan[0], stage_shots, EXPECTED_SHOT_NAMES, SHOT_CLEAN_EXTS
            )

        if json_out_plan is not None:
            summary = {
                "version": version,
                "grid": {"cell_w": 32, "cell_h": 32, "margin": 2, "spacing": 4},
                "reorder_resolved_clips": u1["resolved_clips"],
                "broken_clips": u2["broken_clips"],
                "v1_sha256": v1_sha256,
                "v1_fnv1a": v1_fnv,
                "v2_sha256": v2_sha256,
                "v2_fnv1a": v2_fnv,
                "rollback_verified": True,
                "shots": sorted(committed_shots),
            }
            try:
                _write_json_atomic(json_out_plan[0], summary)
            except Exception:
                if shots_rollback is not None:
                    shots_rollback()
                raise

    print("atlas_ok grid=32x32+m2s4 reorder=yurume[2,1] broken=ziplama[jump_0] bad_rollback=sha_match")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
