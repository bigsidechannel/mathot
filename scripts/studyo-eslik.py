"""Editör önizlemesi ile bağımsız çalıştırıcının sabit adım ve piksel eşliği."""
import sys

sys.dont_write_bytecode = True

import argparse
import errno
import hashlib
import json
import math
import os
from pathlib import Path
import re
import selectors
import shutil
import stat
import struct
import subprocess
import tempfile
import time
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"
HEX16_BYTES = frozenset(b"0123456789abcdefABCDEF")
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
EXPECTED_SHOT_NAMES = ("parity-preview.png", "parity-preview-crop.png", "parity-player.png")
PNG_COLOR_TYPES = {
    0: (1, frozenset((1, 2, 4, 8, 16))),
    2: (3, frozenset((8, 16))),
    3: (1, frozenset((1, 2, 4, 8))),
    4: (2, frozenset((8, 16))),
    6: (4, frozenset((8, 16))),
}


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


def _is_windows() -> bool:
    return os.name == "nt"


def _fsync_directory(path: Path) -> None:
    if _is_windows():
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


def _validate_dir_tree_no_symlinks(raw: Path | str, label: str, *, require_nonempty: bool = True) -> Path:
    dir_raw, dir_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(dir_raw, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {dir_raw}")
    abs_raw = dir_raw if dir_raw.is_absolute() else (Path.cwd() / dir_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {dir_raw}")
    if _is_blocked_system_path(resolved, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {dir_raw}")
    file_count = 0
    for dirpath, dirnames, filenames in os.walk(resolved, topdown=True, followlinks=False):
        parent = Path(dirpath)
        for dname in dirnames:
            dp = parent / dname
            st = os.lstat(dp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
                raise ValueError(f"{label} içinde sembolik bağlantı veya geçersiz klasör var: {dp}")
        for fname in filenames:
            fp = parent / fname
            st = os.lstat(fp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise ValueError(f"{label} içinde sembolik bağlantı veya normal olmayan dosya var: {fp}")
            file_count += 1
    if require_nonempty and file_count == 0:
        raise ValueError(f"{label} boş olamaz: {resolved}")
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
    version_path = resolved / "VERSION"
    if os.path.lexists(version_path):
        version_file = _validate_regular_file(version_path, "VERSION", require_nonempty=True)
        version = version_file.read_text(encoding="utf-8", errors="strict").strip()
        if not VERSION_RE.fullmatch(version):
            raise ValueError(f"Geçersiz VERSION biçimi: {version!r}")
        return resolved, version
    return resolved, "0.0.0"


def _validate_pe64_binary(resolved: Path, label: str) -> Path:
    size = resolved.stat().st_size
    if size < 68:
        raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (çok küçük): {resolved}")
    with resolved.open("rb") as fp:
        header = fp.read(64)
        if len(header) < 64 or header[:2] != b"MZ":
            raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (MZ imzası yok): {resolved}")
        (pe_offset,) = struct.unpack_from("<I", header, 0x3C)
        if pe_offset < 64 or pe_offset > size - 6:
            raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (bozuk PE ofseti): {resolved}")
        fp.seek(pe_offset)
        pe_sig = fp.read(6)
        if len(pe_sig) < 6 or pe_sig[:4] != b"PE\x00\x00":
            raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (PE imzası yok): {resolved}")
        (machine,) = struct.unpack_from("<H", pe_sig, 4)
        if machine != 0x8664:
            raise ValueError(f"{label} x86_64 PE64 ikilisi değil (machine=0x{machine:04x}): {resolved}")
    return resolved


def _validate_elf64_binary(resolved: Path, label: str) -> Path:
    if not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {resolved}")
    with resolved.open("rb") as fp:
        header = fp.read(20)
    if (
        len(header) < 20
        or header[:4] != b"\x7fELF"
        or header[4] != 2
        or header[5] != 1
        or struct.unpack_from("<H", header, 18)[0] != 0x3E
    ):
        raise ValueError(f"{label} geçerli bir Linux x86_64 ELF64 ikilisi değil: {resolved}")
    return resolved


def _validate_studio_binary(raw: Path | str, label: str, *, require_editor_data: bool) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if _is_windows():
        _validate_pe64_binary(resolved, label)
        sdl_path = resolved.parent / "SDL3.dll"
        if os.path.lexists(sdl_path):
            sdl_resolved = _validate_regular_file(sdl_path, "SDL3.dll", require_nonempty=True)
            _validate_pe64_binary(sdl_resolved, "SDL3.dll")
    else:
        _validate_elf64_binary(resolved, label)
    if require_editor_data:
        _validate_dir_tree_no_symlinks(resolved.parent / "editor-data", "editor-data", require_nonempty=True)
    return resolved


def _validate_shots_dir(
    raw: str,
    repo_resolved: Path,
    forbidden_dirs: set[Path],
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
    if resolved in forbidden_dirs:
        raise ValueError(f"--shots-dir girdi diziniyle çakışamaz: {resolved}")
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


def _fnv1a64(data: bytes) -> int:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def _validate_checksummed_file(path: Path, tag: str) -> bytes:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk ikili içerik (NUL baytı): {resolved}")
    hdr = f"{tag}\nchecksum=".encode("utf-8")
    if not raw.startswith(hdr) or len(raw) < len(hdr) + 17:
        raise RuntimeError(f"Geçersiz dosya başlığı ({tag}): {resolved}")
    sum_bytes = raw[len(hdr) : len(hdr) + 16]
    if raw[len(hdr) + 16 : len(hdr) + 17] != b"\n":
        raise RuntimeError(f"Geçersiz sağlama toplamı satırı: {resolved}")
    if not all(b in HEX16_BYTES for b in sum_bytes):
        raise RuntimeError(f"Geçersiz sağlama toplamı biçimi: {resolved}")
    body = raw[len(hdr) + 17 :]
    if body and not body.endswith(b"\n"):
        raise RuntimeError(f"Eksik satır sonu: {resolved}")
    if f"{_fnv1a64(body):016x}" != sum_bytes.decode("ascii").lower():
        raise RuntimeError(f"FNV-1a sağlama toplamı uyuşmuyor: {resolved}")
    try:
        body.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Geçersiz UTF-8 içeriği: {resolved}") from exc
    return raw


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


def _sample_to_u8(val: int, bit_depth: int) -> int:
    if bit_depth == 8:
        return val
    if bit_depth == 16:
        return (val + 128) // 257
    max_val = (1 << bit_depth) - 1
    return (val * 255 + (max_val // 2)) // max_val


def _unpack_samples(row: bytes, count: int, bit_depth: int) -> list[int]:
    if bit_depth == 8:
        return list(row[:count])
    if bit_depth == 16:
        return [struct.unpack_from(">H", row, i * 2)[0] for i in range(count)]
    mask = (1 << bit_depth) - 1
    per_byte = 8 // bit_depth
    out: list[int] = []
    for i in range(count):
        b = row[i // per_byte]
        shift = 8 - bit_depth * ((i % per_byte) + 1)
        out.append((b >> shift) & mask)
    return out


def _decode_png_rgb8(path: Path, label: str) -> tuple[int, int, bytes, bytes]:
    resolved = _validate_regular_file(path, label, require_nonempty=True)
    data = resolved.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG dosyası ({label}): {resolved}")
    offset = 8
    ihdr_seen = iend_seen = False
    width = height = bit_depth = color_type = interlace = 0
    plte_data: bytes | None = None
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
            spec = PNG_COLOR_TYPES.get(color_type)
            if (
                width <= 0
                or height <= 0
                or spec is None
                or bit_depth not in spec[1]
                or comp != 0
                or filt != 0
                or interlace != 0
            ):
                raise RuntimeError(
                    f"Desteklenmeyen PNG biçimi ({label}): {width}x{height} "
                    f"depth={bit_depth} color={color_type} comp={comp} filt={filt} interlace={interlace}"
                )
            ihdr_seen = True
        elif ctype == b"PLTE":
            if length == 0 or length % 3 != 0 or length > 768:
                raise RuntimeError(f"PNG PLTE geçersiz ({label}): {resolved}")
            plte_data = payload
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
    if color_type == 3 and plte_data is None:
        raise RuntimeError(f"İndeksli PNG için PLTE eksik ({label}): {resolved}")
    channels = PNG_COLOR_TYPES[color_type][0]
    bits_per_px = channels * bit_depth
    stride = (width * bits_per_px + 7) // 8
    bpp = max(1, bits_per_px // 8)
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
    rgb = bytearray(width * height * 3)
    num_plte = (len(plte_data) // 3) if plte_data is not None else 0
    off = 0
    dst = 0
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
        if color_type == 2 and bit_depth == 8:
            rgb[dst : dst + width * 3] = cur
            dst += width * 3
        elif color_type == 6 and bit_depth == 8:
            for px in range(width):
                si = px * 4
                rgb[dst] = cur[si]
                rgb[dst + 1] = cur[si + 1]
                rgb[dst + 2] = cur[si + 2]
                dst += 3
        elif color_type == 3:
            indices = _unpack_samples(cur, width, bit_depth)
            assert plte_data is not None
            for idx in indices:
                if idx >= num_plte:
                    raise RuntimeError(
                        f"PNG palet indeksi aralık dışı ({idx} >= {num_plte}, {label}): {resolved}"
                    )
                pi = idx * 3
                rgb[dst] = plte_data[pi]
                rgb[dst + 1] = plte_data[pi + 1]
                rgb[dst + 2] = plte_data[pi + 2]
                dst += 3
        elif color_type == 0:
            samples = _unpack_samples(cur, width, bit_depth)
            for s_val in samples:
                g = _sample_to_u8(s_val, bit_depth)
                rgb[dst] = g
                rgb[dst + 1] = g
                rgb[dst + 2] = g
                dst += 3
        elif color_type == 4:
            samples = _unpack_samples(cur, width * 2, bit_depth)
            for px in range(width):
                g = _sample_to_u8(samples[px * 2], bit_depth)
                rgb[dst] = g
                rgb[dst + 1] = g
                rgb[dst + 2] = g
                dst += 3
        elif color_type == 2 and bit_depth == 16:
            samples = _unpack_samples(cur, width * 3, 16)
            for px in range(width):
                rgb[dst] = _sample_to_u8(samples[px * 3], 16)
                rgb[dst + 1] = _sample_to_u8(samples[px * 3 + 1], 16)
                rgb[dst + 2] = _sample_to_u8(samples[px * 3 + 2], 16)
                dst += 3
        elif color_type == 6 and bit_depth == 16:
            samples = _unpack_samples(cur, width * 4, 16)
            for px in range(width):
                rgb[dst] = _sample_to_u8(samples[px * 4], 16)
                rgb[dst + 1] = _sample_to_u8(samples[px * 4 + 1], 16)
                rgb[dst + 2] = _sample_to_u8(samples[px * 4 + 2], 16)
                dst += 3
        prev, cur = cur, prev
    return width, height, data, bytes(rgb)


def _crop_rgb8(rgb: bytes, w: int, h: int, vx: int, vy: int, vw: int, vh: int) -> bytes:
    if vx < 0 or vy < 0 or vw < 240 or vh < 160 or vx + vw > w or vy + vh > h:
        raise RuntimeError(
            f"Viewport kırpma sınırı ekran görüntüsünü aşıyor: "
            f"crop={vw}x{vh}+{vx}+{vy} image={w}x{h}"
        )
    out = bytearray(vw * vh * 3)
    src_stride = w * 3
    dst_stride = vw * 3
    x_off = vx * 3
    for row in range(vh):
        s_start = (vy + row) * src_stride + x_off
        d_start = row * dst_stride
        out[d_start : d_start + dst_stride] = rgb[s_start : s_start + dst_stride]
    return bytes(out)


def _encode_png_rgb8(w: int, h: int, rgb: bytes) -> bytes:
    if w <= 0 or h <= 0 or len(rgb) != w * h * 3:
        raise RuntimeError(f"Geçersiz RGB8 tampon boyutu: {w}x{h}, len={len(rgb)}")

    def chunk(tag: bytes, payload: bytes) -> bytes:
        return (
            struct.pack(">I", len(payload))
            + tag
            + payload
            + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
        )

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    stride = w * 3
    raw = bytearray()
    for row in range(h):
        raw.append(0)
        start = row * stride
        raw.extend(rgb[start : start + stride])
    idat = zlib.compress(bytes(raw))
    return PNG_MAGIC + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")


def _compute_pae_mae(rgb_a: bytes, rgb_b: bytes, w: int, h: int) -> dict[str, float | int]:
    total = w * h * 3
    if len(rgb_a) != total or len(rgb_b) != total:
        raise RuntimeError("Piksel karşılaştırma boyutları uyuşmuyor.")
    max_diff = 0
    sum_diff = 0
    for a, b in zip(rgb_a, rgb_b):
        d = abs(a - b)
        sum_diff += d
        if d > max_diff:
            max_diff = d
    pae_q16 = max_diff * 257.0
    pae_norm = max_diff / 255.0
    mae_8 = sum_diff / total
    mae_q16 = mae_8 * 257.0
    mae_norm = mae_8 / 255.0
    return {
        "max_diff_8": max_diff,
        "pae_q16": pae_q16,
        "pae_norm": pae_norm,
        "mae_8": mae_8,
        "mae_q16": mae_q16,
        "mae_norm": mae_norm,
    }


def _parse_ready_line(line: str, prefix: str) -> tuple[int, int, int, int]:
    parts = line.strip().split()
    if len(parts) != 5 or parts[0] != prefix:
        raise RuntimeError(f"Geçersiz {prefix} satırı: {line!r}")
    try:
        vals = tuple(int(p) for p in parts[1:])
    except ValueError as exc:
        raise RuntimeError(f"{prefix} koordinatları tam sayı değil: {line!r}") from exc
    return vals  # type: ignore[return-value]


def _validate_state_file(
    path: Path, label: str, expected_viewport: tuple[int, int, int, int]
) -> list[str]:
    resolved = _validate_regular_file(path, label, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk durum dosyası (NUL baytı): {resolved}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Durum dosyası geçersiz UTF-8: {resolved}") from exc
    lines = text.splitlines()
    if len(lines) < 4:
        raise RuntimeError(f"Durum dosyası eksik satır içeriyor ({label}): {resolved}")
    evx, evy, evw, evh = expected_viewport
    if lines[0] != f"viewport {evx} {evy} {evw} {evh}":
        raise RuntimeError(
            f"Durum dosyası viewport satırı uyuşmuyor ({label}): "
            f"beklenen='viewport {evx} {evy} {evw} {evh}', gerçek={lines[0]!r}"
        )
    score_parts = lines[1].split()
    if len(score_parts) != 2 or score_parts[0] != "score":
        raise RuntimeError(f"Geçersiz score satırı ({label}): {lines[1]!r}")
    try:
        int(score_parts[1])
    except ValueError as exc:
        raise RuntimeError(f"score tam sayı değil ({label}): {lines[1]!r}") from exc
    steps_parts = lines[2].split()
    if len(steps_parts) != 2 or steps_parts[0] != "steps" or steps_parts[1] != "60":
        raise RuntimeError(f"steps 60 bekleniyordu ({label}): {lines[2]!r}")
    node_lines = lines[3:]
    for nl in node_lines:
        parts = nl.split()
        if len(parts) != 7 or parts[0] != "node":
            raise RuntimeError(f"Geçersiz node satırı ({label}): {nl!r}")
        try:
            node_id = int(parts[1])
        except ValueError as exc:
            raise RuntimeError(f"node kimliği tam sayı değil ({label}): {nl!r}") from exc
        if node_id < 0:
            raise RuntimeError(f"node kimliği negatif olamaz ({label}): {nl!r}")
        for ftok in parts[2:]:
            try:
                fv = float(ftok)
            except ValueError as exc:
                raise RuntimeError(f"node sayısı geçersiz ({label}): {nl!r}") from exc
            if not math.isfinite(fv):
                raise RuntimeError(f"node sayısı sonlu değil ({label}): {nl!r}")
    return lines[1:]


def _read_ready_with_timeout(
    proc: subprocess.Popen[bytes], prefix: str, timeout_s: float = 30.0
) -> str:
    if proc.stdout is None:
        raise RuntimeError(f"{prefix} için stdout borusu açılamadı.")
    fd = proc.stdout.fileno()
    buf = bytearray()
    deadline = time.monotonic() + timeout_s
    sel = selectors.DefaultSelector()
    try:
        sel.register(fd, selectors.EVENT_READ)
        while True:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise RuntimeError(f"{prefix} zaman aşımına uğradı ({timeout_s:.0f}s).")
            events = sel.select(timeout=min(remaining, 0.5))
            if not events:
                if proc.poll() is not None:
                    break
                continue
            chunk = os.read(fd, 4096)
            if not chunk:
                break
            buf.extend(chunk)
            while b"\n" in buf:
                idx = buf.index(b"\n")
                raw_line = bytes(buf[:idx])
                del buf[: idx + 1]
                line = raw_line.decode("utf-8", errors="replace").strip()
                if line.startswith(prefix):
                    return line
    finally:
        sel.close()
    if buf:
        line = buf.decode("utf-8", errors="replace").strip()
        if line.startswith(prefix):
            return line
    stderr_text = ""
    if proc.stderr is not None:
        try:
            stderr_text = proc.stderr.read().decode("utf-8", errors="replace")
        except OSError:
            pass
    raise RuntimeError(f"Hazır sinyali alınamadı ({prefix}): {stderr_text.strip()}")


def _stop_process(proc: subprocess.Popen[bytes]) -> None:
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=3)
    for stream in (proc.stdout, proc.stderr):
        if stream is not None:
            try:
                stream.close()
            except OSError:
                pass


def _run_and_capture(
    cmd: list[str],
    prefix: str,
    title: str,
    import_bin: str,
    out_png: Path,
    env: dict[str, str],
) -> tuple[int, int, int, int]:
    proc = subprocess.Popen(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        env=env,
    )
    try:
        ready_line = _read_ready_with_timeout(proc, prefix, timeout_s=30.0)
        coords = _parse_ready_line(ready_line, prefix)
        time.sleep(0.25)
        if proc.poll() is not None:
            raise RuntimeError(f"{prefix} sonrası süreç erken kapandı (rc={proc.returncode}).")
        cap = subprocess.run(
            [import_bin, "-window", title, str(out_png)],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if cap.returncode != 0:
            raise RuntimeError(
                f"Ekran görüntüsü alınamadı ({title}, rc={cap.returncode}): "
                f"{cap.stdout}{cap.stderr}".strip()
            )
        return coords
    finally:
        _stop_process(proc)


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(
        description="Editör önizlemesi ile bağımsız çalıştırıcının sabit adım ve piksel eşliği."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("player", help="mathot-player ikili yolu")
    parser.add_argument("--shots-dir", default=None, help="PNG çıktı dizini")
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo veya paket kök dizini")
    parser.add_argument(
        "--pae-max",
        type=float,
        default=257.0,
        help="İzin verilen en yüksek Q16 PAE değeri (varsayılan: 257.0)",
    )
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    if not math.isfinite(args.pae_max) or not (0.0 <= args.pae_max <= 65535.0):
        raise ValueError(f"Geçersiz --pae-max değeri (0..65535 sonlu olmalı): {args.pae_max!r}")

    repo_root, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "mathot-editor", require_editor_data=True)
    player = _validate_studio_binary(args.player, "mathot-player", require_editor_data=False)
    if editor == player:
        raise ValueError(f"mathot-editor ve mathot-player aynı dosya olamaz: {editor}")

    forbidden_dirs = {editor.parent, player.parent, editor.parent / "editor-data"}
    shots_plan = None
    shots_resolved = None
    if args.shots_dir is not None:
        shots_plan = _validate_shots_dir(args.shots_dir, repo_root, forbidden_dirs, SHOT_CLEAN_EXTS)
        shots_resolved = shots_plan[1]

    forbidden_files = {editor, player}
    if os.path.lexists(repo_root / "VERSION"):
        forbidden_files.add((repo_root / "VERSION").resolve())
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

    display_val = os.environ.get("DISPLAY", "")
    if not _is_windows():
        if not display_val or not display_val.strip() or any(ord(c) < 32 or ord(c) == 127 for c in display_val):
            raise ValueError("X11 ekran yakalama için geçerli DISPLAY ortam değişkeni gerekli.")
    import_bin = shutil.which("import")
    if not import_bin or not os.access(import_bin, os.X_OK):
        raise ValueError("X11 ekran yakalama için çalıştırılabilir 'import' aracı bulunamadı.")

    env = {
        **os.environ,
        "SDL_VIDEO_DRIVER": "x11",
        "SDL_VIDEODRIVER": "x11",
        "SDL_AUDIO_DRIVER": "dummy",
        "SDL_AUDIODRIVER": "dummy",
    }

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        stage_shots = root / "stage_shots"
        stage_shots.mkdir(parents=True, exist_ok=True)
        scene_file = root / "parity.mtscene"
        input_file = root / "input.log"
        preview_state = root / "preview.state"
        player_state = root / "player.state"
        preview_png = stage_shots / "parity-preview.png"
        preview_crop_png = stage_shots / "parity-preview-crop.png"
        player_png = stage_shots / "parity-player.png"

        lines: list[str] = []
        for step in range(60):
            dx = 1 if step < 25 else (-1 if step < 45 else 0)
            dy = 1 if 10 <= step < 35 else (-1 if step >= 45 else 0)
            lines.append(f"16666667 {dx} {dy}\n")
        input_file.write_text("".join(lines), encoding="utf-8")

        vx, vy, vw, vh = _run_and_capture(
            [str(editor), "--parity-preview", str(scene_file), str(input_file), str(preview_state)],
            "PARITY_READY",
            "mathot   ·   2D Editor",
            import_bin,
            preview_png,
            env,
        )
        if vx < 0 or vy < 0 or vw < 240 or vh < 160:
            raise RuntimeError(f"Geçersiz editör viewport değeri: {vx},{vy},{vw},{vh}")
        _validate_checksummed_file(scene_file, "mathot-scene-v1")

        pw0, ph0, prev_bytes, prev_rgb = _decode_png_rgb8(preview_png, preview_png.name)
        crop_rgb = _crop_rgb8(prev_rgb, pw0, ph0, vx, vy, vw, vh)
        crop_png_bytes = _encode_png_rgb8(vw, vh, crop_rgb)
        _write_bytes_atomic(preview_crop_png, crop_png_bytes)
        cw, ch, crop_checked_bytes, crop_checked_rgb = _decode_png_rgb8(
            preview_crop_png, preview_crop_png.name
        )
        if (cw, ch) != (vw, vh):
            raise RuntimeError(f"Kırpılan PNG boyutu uyuşmuyor: {cw}x{ch} != {vw}x{vh}")

        px, py, pw, ph = _run_and_capture(
            [str(player), str(scene_file), str(input_file), str(player_state), str(vw), str(vh)],
            "PLAYER_READY",
            "mathot   ·   Bağımsız Oyuncu",
            import_bin,
            player_png,
            env,
        )
        if (px, py, pw, ph) != (0, 0, vw, vh):
            raise RuntimeError(
                f"Oyuncu viewport boyutu uyuşmuyor: {(px, py, pw, ph)} != {(0, 0, vw, vh)}"
            )

        p_lines = _validate_state_file(preview_state, "preview.state", (vx, vy, vw, vh))
        s_lines = _validate_state_file(player_state, "player.state", (0, 0, vw, vh))
        if p_lines != s_lines:
            raise RuntimeError(f"Sabit adım durumu farklı:\n{p_lines}\n!=\n{s_lines}")

        pw1, ph1, player_bytes, player_rgb = _decode_png_rgb8(player_png, player_png.name)
        if (pw1, ph1) != (vw, vh):
            raise RuntimeError(
                f"Oyuncu PNG boyutu viewport ile uyuşmuyor: {pw1}x{ph1} != {vw}x{vh}"
            )

        metrics = _compute_pae_mae(crop_checked_rgb, player_rgb, vw, vh)
        pae_q16 = float(metrics["pae_q16"])
        pae_norm = float(metrics["pae_norm"])
        mae_q16 = float(metrics["mae_q16"])
        mae_norm = float(metrics["mae_norm"])
        pae_text = f"{pae_q16:g} ({pae_norm:.6f})"
        mae_text = f"{mae_q16:.3f} ({mae_norm:.6f})"
        if pae_q16 > args.pae_max:
            raise RuntimeError(
                f"Piksel farkı toleransı aştı: PAE={pae_text} > {args.pae_max:g}"
            )

        committed_shots: list[str] = []
        shots_rollback = None
        if shots_plan is not None:
            committed_shots, shots_rollback = _commit_staged_outputs(
                shots_plan[0], stage_shots, EXPECTED_SHOT_NAMES, SHOT_CLEAN_EXTS
            )

        if json_out_plan is not None:
            summary = {
                "version": version,
                "viewport": {"x": vx, "y": vy, "width": vw, "height": vh},
                "steps": 60,
                "state_diff": 0,
                "pae_q16": pae_q16,
                "pae_norm": pae_norm,
                "pae_max": args.pae_max,
                "mae_q16": mae_q16,
                "mae_norm": mae_norm,
                "shots": sorted(committed_shots),
                "sha256": {
                    "parity-preview.png": hashlib.sha256(prev_bytes).hexdigest(),
                    "parity-preview-crop.png": hashlib.sha256(crop_checked_bytes).hexdigest(),
                    "parity-player.png": hashlib.sha256(player_bytes).hexdigest(),
                },
            }
            try:
                _write_json_atomic(json_out_plan[0], summary)
            except Exception:
                if shots_rollback is not None:
                    shots_rollback()
                raise

    print(f"parity_ok viewport={vw}x{vh} state_diff=0 PAE={pae_text} MAE={mae_text}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
