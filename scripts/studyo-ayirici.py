"""#160: Panel ayırıcıları, Content Drawer filtre/kaydırma ve iki boyut testi."""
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
import stat
import struct
import subprocess
import tempfile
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
EXPECTED_SHOT_NAMES = ("layout-drawer-1360x824.png", "layout-drawer-960x660.png")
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
    ver_txt = resolved / "VERSION.txt"
    if os.path.lexists(ver_txt):
        vf = _validate_regular_file(ver_txt, "VERSION.txt", require_nonempty=True)
        for line in vf.read_text(encoding="utf-8", errors="strict").splitlines():
            if line.startswith("mathot="):
                cand = line.split("=", 1)[1].strip()
                if not VERSION_RE.fullmatch(cand):
                    raise ValueError(f"Geçersiz VERSION.txt sürümü: {cand!r}")
                return resolved, cand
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


def _validate_studio_binary(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if _is_windows():
        _validate_pe64_binary(resolved, label)
        sdl_path = resolved.parent / "SDL3.dll"
        if os.path.lexists(sdl_path):
            sdl_resolved = _validate_regular_file(sdl_path, "SDL3.dll", require_nonempty=True)
            _validate_pe64_binary(sdl_resolved, "SDL3.dll")
    else:
        _validate_elf64_binary(resolved, label)
    _validate_dir_tree_no_symlinks(resolved.parent / "editor-data", "editor-data", require_nonempty=True)
    return resolved


def _resolve_fixtures_dir(repo_root: Path, editor: Path) -> Path:
    candidates = [repo_root / "tests" / "fixtures", editor.parent / "fixtures"]
    for cand in candidates:
        if os.path.lexists(cand):
            return _validate_dir_tree_no_symlinks(cand, "fixtures", require_nonempty=True)
    raise ValueError(f"fixtures dizini bulunamadı: {candidates[0]}")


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


def _read_png_validated(
    path: Path, label: str, *, require_rgb_8bit: bool = True
) -> tuple[int, int, bytes, str]:
    resolved = _validate_regular_file(path, label, require_nonempty=True)
    data = resolved.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise ValueError(f"Geçersiz PNG dosyası ({label}): {resolved}")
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
            raise ValueError(f"PNG parçası kesik ({label}): {resolved}")
        payload = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        if crc_got != (zlib.crc32(ctype + payload) & 0xFFFFFFFF):
            raise ValueError(f"PNG CRC32 uyuşmuyor ({label}): {resolved}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"PNG IHDR geçersiz ({label}): {resolved}")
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
                raise ValueError(
                    f"Desteklenmeyen PNG biçimi ({label}): {width}x{height} "
                    f"depth={bit_depth} color={color_type} comp={comp} filt={filt} interlace={interlace}"
                )
            if require_rgb_8bit and (bit_depth != 8 or color_type not in (2, 6)):
                raise ValueError(
                    f"Ekran görüntüsü 8-bit RGB/RGBA olmalı ({label}): "
                    f"depth={bit_depth} color={color_type}"
                )
            ihdr_seen = True
        elif ctype == b"PLTE":
            if length == 0 or length % 3 != 0 or length > 768:
                raise ValueError(f"PNG PLTE geçersiz ({label}): {resolved}")
            plte_data = payload
        elif ctype == b"IDAT" and length > 0:
            idat_parts.append(payload)
        elif ctype == b"IEND":
            if length != 0:
                raise ValueError(f"PNG IEND geçersiz ({label}): {resolved}")
            offset = crc_end
            iend_seen = True
            break
        offset = crc_end
    if not ihdr_seen or not iend_seen or offset != len(data) or not idat_parts:
        raise ValueError(f"PNG yapısı eksik veya fazladan veri içeriyor ({label}): {resolved}")
    if color_type == 3 and plte_data is None:
        raise ValueError(f"İndeksli PNG için PLTE eksik ({label}): {resolved}")
    channels = PNG_COLOR_TYPES[color_type][0]
    bits_per_px = channels * bit_depth
    stride = (width * bits_per_px + 7) // 8
    bpp = max(1, bits_per_px // 8)
    try:
        raw = zlib.decompress(b"".join(idat_parts))
    except zlib.error as exc:
        raise ValueError(f"PNG IDAT açılamadı ({label}): {resolved}") from exc
    expected_len = height * (1 + stride)
    if len(raw) != expected_len:
        raise ValueError(
            f"PNG piksel verisi uzunluğu tutarsız ({label}): {len(raw)} != {expected_len}"
        )
    prev = bytearray(stride)
    cur = bytearray(stride)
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
            raise ValueError(f"Bilinmeyen PNG filtresi ({flt}, {label}): {resolved}")
        px_hasher.update(cur)
        prev, cur = cur, prev
    return width, height, data, px_hasher.hexdigest()


def _validate_wav_fixture(raw: Path | str, label: str) -> Path:
    path = _validate_regular_file(raw, label, require_nonempty=True)
    data = path.read_bytes()
    if len(data) < 44 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError(f"{label} geçerli bir RIFF/WAVE dosyası değil: {path}")
    (riff_size,) = struct.unpack_from("<I", data, 4)
    if riff_size < 36 or riff_size + 8 > len(data):
        raise ValueError(f"{label} WAV RIFF boyutu geçersiz: {path}")
    pos = 12
    end = riff_size + 8
    has_fmt = False
    has_data = False
    while pos + 8 <= end:
        cid = data[pos : pos + 4]
        (csize,) = struct.unpack_from("<I", data, pos + 4)
        cstart = pos + 8
        cend = cstart + csize
        if cend > end:
            raise ValueError(f"{label} WAV parçası kesik: {path}")
        if cid == b"fmt " and csize >= 16:
            has_fmt = True
        elif cid == b"data" and csize > 0:
            has_data = True
        pos = cend + (csize & 1)
    if not has_fmt or not has_data:
        raise ValueError(f"{label} WAV içinde fmt veya boş olmayan data parçası eksik: {path}")
    return path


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


def _validate_layout_cfg(path: Path) -> dict[str, str]:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk düzen dosyası (NUL baytı): {resolved}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Düzen dosyası geçersiz UTF-8: {resolved}") from exc
    lines = text.splitlines()
    if not lines or lines[0] != "mathot-layout-v1":
        raise RuntimeError(f"Geçersiz düzen başlığı (mathot-layout-v1 bekleniyordu): {resolved}")
    fields: dict[str, str] = {}
    for ln in lines[1:]:
        if "=" not in ln:
            raise RuntimeError(f"Geçersiz düzen satırı ({ln!r}): {resolved}")
        k, v = ln.split("=", 1)
        fields[k] = v
    required = {
        "custom": "0",
        "hide": "0,0,1",
        "swap": "0",
        "console": "0",
    }
    for k, want in required.items():
        if fields.get(k) != want:
            raise RuntimeError(
                f"Düzen sıfırlama değişmezi uyuşmuyor ({k}: beklenen={want}, gerçek={fields.get(k)!r}): {resolved}"
            )
    for num_key in ("left_w", "right_w", "bottom_h"):
        val_str = fields.get(num_key)
        if val_str is None:
            raise RuntimeError(f"Düzen dosyasında alan eksik ({num_key}): {resolved}")
        try:
            fv = float(val_str)
        except ValueError as exc:
            raise RuntimeError(f"Düzen alanında geçersiz sayı ({num_key}={val_str!r}): {resolved}") from exc
        if not math.isfinite(fv) or fv < 0.0:
            raise RuntimeError(f"Düzen alanında sonlu olmayan/negatif sayı ({num_key}={val_str!r}): {resolved}")
    return fields


def parse_panels_line(stdout: str) -> dict[str, str]:
    for line in stdout.splitlines():
        parts = line.strip().split()
        if parts and parts[0] == "PANELS_160_OK":
            fields: dict[str, str] = {}
            for token in parts[1:]:
                if "=" in token:
                    key, val = token.split("=", 1)
                    fields[key] = val
            return fields
    return {}


def run_mode(
    editor: Path,
    flag: str,
    tag: str,
    expected_w: int,
    expected_h: int,
    cfg: Path,
    proj: Path,
    png: Path,
    wav: Path,
    stage_shots: Path | None,
    env: dict[str, str],
) -> tuple[dict[str, object], Path | None]:
    cmd = [str(editor), flag, str(cfg), str(proj), str(png), str(wav)]
    shot: Path | None = None
    if stage_shots is not None:
        shot = stage_shots / f"layout-drawer-{tag}.png"
        cmd.append(str(shot))
    res = subprocess.run(
        cmd, env=env, capture_output=True, text=True, timeout=60, check=False
    )
    if res.returncode != 0:
        raise RuntimeError(f"exit={res.returncode}\n{res.stdout}{res.stderr}")
    compact = "1" if "compact" in flag else "0"
    expected = {
        "compact": compact,
        "size": tag,
        "min_max": "1",
        "focus_hist": "1",
        "console_save": "1",
        "corrupt": "1",
        "restore": "1",
        "folders_scroll": "1",
        "editor_filter": "1",
        "drag_ok": "1",
        "shot": "1" if stage_shots is not None else "0",
        "clipped": "0",
        "overlap": "0",
    }
    fields = parse_panels_line(res.stdout)
    if not fields:
        raise RuntimeError(f"PANELS_160_OK satırı bulunamadı:\n{res.stdout}{res.stderr}")
    mismatches = [
        f"{k}: beklenen={v}, gerçek={fields.get(k)!r}"
        for k, v in expected.items()
        if fields.get(k) != v
    ]
    if mismatches:
        raise RuntimeError(
            "PANELS_160_OK alan uyuşmazlığı: "
            + ", ".join(mismatches)
            + f"\n{res.stdout}{res.stderr}"
        )
    _validate_checksummed_file(proj / "project.mtproj", "mathot-project-v1")
    _validate_checksummed_file(proj / "scenes" / "main.mtscene", "mathot-scene-v1")
    layout_fields = _validate_layout_cfg(cfg)

    info: dict[str, object] = {
        "compact": compact == "1",
        "size": tag,
        "layout": layout_fields,
    }
    if shot is not None:
        w, h, data, px_sha = _read_png_validated(shot, shot.name, require_rgb_8bit=True)
        if w < expected_w or h < expected_h:
            raise RuntimeError(
                f"Ekran görüntüsü boyutu pencereden küçük ({tag}): {w}x{h} < {expected_w}x{expected_h}"
            )
        info["png_size"] = [w, h]
        info["png_sha256"] = hashlib.sha256(data).hexdigest()
        info["pixels_sha256"] = px_sha
    print(res.stdout.strip())
    return info, shot


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(
        description="Panel ayırıcıları, Content Drawer filtre/kaydırma ve iki boyut doğrulaması."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--shots-dir", default=None, help="İki boyut PNG ekran görüntüleri dizini")
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo veya paket kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "mathot-editor")
    fixtures = _resolve_fixtures_dir(repo_root, editor)
    png = _validate_regular_file(fixtures / "images" / "red.png", "red.png", require_nonempty=True)
    _read_png_validated(png, "red.png", require_rgb_8bit=False)
    wav = _validate_wav_fixture(fixtures / "audio" / "tone.wav", "tone.wav")

    forbidden_dirs = {editor.parent, editor.parent / "editor-data", fixtures}
    shots_plan = None
    shots_resolved = None
    if args.shots_dir is not None:
        shots_plan = _validate_shots_dir(args.shots_dir, repo_root, forbidden_dirs, SHOT_CLEAN_EXTS)
        shots_resolved = shots_plan[1]

    forbidden_files = {editor, png, wav}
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

    env = {
        **os.environ,
        "SDL_AUDIO_DRIVER": "dummy",
        "SDL_AUDIODRIVER": "dummy",
    }

    modes_info: dict[str, dict[str, object]] = {}
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        stage_shots = root / "stage_shots" if shots_plan is not None else None
        if stage_shots is not None:
            stage_shots.mkdir(parents=True, exist_ok=True)
        normal_info, normal_shot = run_mode(
            editor,
            "--test-panels-160",
            "1360x824",
            1360,
            824,
            root / "layout_normal.cfg",
            root / "proj_normal",
            png,
            wav,
            stage_shots,
            env,
        )
        compact_info, compact_shot = run_mode(
            editor,
            "--test-panels-160-compact",
            "960x660",
            960,
            660,
            root / "layout_compact.cfg",
            root / "proj_compact",
            png,
            wav,
            stage_shots,
            env,
        )
        modes_info["normal"] = normal_info
        modes_info["compact"] = compact_info

        if stage_shots is not None:
            if normal_shot is None or compact_shot is None:
                raise RuntimeError("Tam iki PNG bekleniyordu.")
            if normal_info["png_size"] == compact_info["png_size"]:
                raise RuntimeError(
                    f"Normal ve kompakt ekran görüntüsü boyutları farklı olmalı: {normal_info['png_size']}"
                )
            if normal_info["pixels_sha256"] == compact_info["pixels_sha256"]:
                raise RuntimeError("Normal ve kompakt ekran görüntüsü piksel özetleri aynı olamaz.")

        committed_shots: list[str] = []
        shots_rollback = None
        if shots_plan is not None and stage_shots is not None:
            committed_shots, shots_rollback = _commit_staged_outputs(
                shots_plan[0], stage_shots, EXPECTED_SHOT_NAMES, SHOT_CLEAN_EXTS
            )

        if json_out_plan is not None:
            summary = {
                "version": version,
                "modes": modes_info,
                "shots": sorted(committed_shots),
            }
            try:
                _write_json_atomic(json_out_plan[0], summary)
            except Exception:
                if shots_rollback is not None:
                    shots_rollback()
                raise

    print(f"PANELS_160_ALL_OK shots_count={len(committed_shots)}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
