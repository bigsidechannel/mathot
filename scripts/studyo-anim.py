"""Animasyon zaman çizelgesi düzenleme, silme, iki pencere boyutu ve #30 eşleşme testi."""
import argparse
import errno
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import struct
import subprocess
import sys
import tempfile
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"
VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
HEX16_BYTES = b"0123456789abcdefABCDEF"
PROTECTED_REPO_SUBDIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
BLOCKED_SYS_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
RESERVED_WIN_NAMES = (
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
SHOT_CLEAN_EXTS = (".png",)
ANIM_SHOT_NAMES = (
    "anim-normal-before.png",
    "anim-normal-after.png",
    "anim-compact-before.png",
    "anim-compact-after.png",
)
EXPECTED_ANIM_LINES = [
    "mathot-anim-v1",
    "mode=1",
    "count=3",
    "frame 0 150000000",
    "frame 2 200000000",
    "frame 1 100000000",
]


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        self.exit(2, f"Hata: {message}\n")


def _has_reserved_win_name(raw_text: str) -> bool:
    for part in raw_text.replace("\\", "/").split("/"):
        if not part or part in (".", ".."):
            continue
        cleaned = part.rstrip(" .")
        stem = cleaned.split(".", 1)[0].upper()
        if stem in RESERVED_WIN_NAMES:
            return True
    return False


def _require_safe_path_str(raw: Path | str, label: str) -> tuple[Path, str]:
    try:
        text = os.fspath(raw)
    except TypeError as exc:
        raise ValueError(f"{label} boş veya geçersiz.") from exc
    if not isinstance(text, str) or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    if any(ch in text for ch in ("\x00", "\r", "\n")):
        raise ValueError(f"{label} geçersiz denetim karakteri içeriyor.")
    if _has_reserved_win_name(text):
        raise ValueError(f"{label} ayrılmış aygıt adı içeriyor: {text}")
    return Path(text), text


def _is_blocked_system_path(path: Path, raw_text: str) -> bool:
    normalized = raw_text.replace("\\", "/")
    if (
        normalized == "/"
        or normalized in ("/dev", "/proc", "/sys")
        or normalized.startswith(("/dev/", "/proc/", "/sys/"))
    ):
        return True
    if path == Path("/"):
        return True
    return any(path == root or path.is_relative_to(root) for root in BLOCKED_SYS_ROOTS)


def _walk_check_no_symlinks(abs_raw: Path, expect_final_dir: bool, label: str) -> tuple[bool, Path]:
    parts = abs_raw.parts
    if not parts:
        raise ValueError(f"Geçersiz {label}: {abs_raw}")
    cur = Path(parts[0])
    last_idx = len(parts) - 1
    for idx in range(1, len(parts)):
        part = parts[idx]
        if part in ("", "."):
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
    version_file = _validate_regular_file(resolved / "VERSION", "VERSION", require_nonempty=True)
    version = version_file.read_text(encoding="utf-8", errors="strict").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION biçimi: {version!r}")
    return resolved, version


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
    if os.name == "nt":
        _validate_pe64_binary(resolved, label)
        sdl_path = resolved.parent / "SDL3.dll"
        if os.path.lexists(sdl_path):
            sdl_resolved = _validate_regular_file(sdl_path, "SDL3.dll", require_nonempty=True)
            _validate_pe64_binary(sdl_resolved, "SDL3.dll")
    else:
        _validate_elf64_binary(resolved, label)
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


def _validate_anim_v1_file(path: Path) -> None:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk animasyon dosyası (NUL baytı): {resolved}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Animasyon dosyası geçersiz UTF-8: {resolved}") from exc
    lines = [ln.strip() for ln in text.splitlines()]
    if lines != EXPECTED_ANIM_LINES:
        raise RuntimeError(
            f"Animasyon dosyası içeriği beklenenle uyuşmuyor: {lines!r}"
        )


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


def _read_png_validated(path: Path, label: str) -> tuple[int, int, bytes, str]:
    resolved = _validate_regular_file(path, label, require_nonempty=True)
    data = resolved.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG ekran görüntüsü ({label}): {resolved}")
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
                or color_type not in (2, 6)
                or comp != 0
                or filt != 0
                or interlace != 0
            ):
                raise RuntimeError(
                    f"Desteklenmeyen PNG biçimi ({label}): {width}x{height} "
                    f"depth={bit_depth} color={color_type} comp={comp} filt={filt} interlace={interlace}"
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
    bpp = 3 if color_type == 2 else 4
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
        px_hasher.update(cur)
        prev, cur = cur, prev
    return width, height, data, px_hasher.hexdigest()


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(description="Animasyon sekmesi ve silme kabul testi")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument(
        "--shots-dir",
        default=None,
        help="Silme öncesi/sonrası PNG çıktı dizini (verilmezse geçici dizinde doğrulanır)",
    )
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo veya paket kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "mathot-editor")

    shots_plan = None
    shots_resolved = None
    if args.shots_dir is not None:
        shots_plan = _validate_shots_dir(
            args.shots_dir,
            repo_root,
            {editor.parent, editor.parent / "editor-data"},
            SHOT_CLEAN_EXTS,
        )
        shots_resolved = shots_plan[1]

    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out,
            "--json-out",
            repo_root,
            {editor, repo_root / "VERSION"},
            shots_resolved,
            SHOT_CLEAN_EXTS,
        )

    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")

    cases = (
        ("normal", "--test-anim-save", 1360, 824),
        ("compact", "--test-anim-save-compact", 960, 660),
    )
    mode_results: dict[str, dict[str, object]] = {}

    with tempfile.TemporaryDirectory() as tmp_str:
        temp_root = Path(tmp_str)
        stage_shots = temp_root / "stage_shots"
        stage_shots.mkdir(parents=True, exist_ok=True)

        for label, save_flag, expected_w, expected_h in cases:
            case_dir = temp_root / f"case_{label}"
            case_dir.mkdir(parents=True, exist_ok=True)
            before_png = stage_shots / f"anim-{label}-before.png"
            after_png = stage_shots / f"anim-{label}-after.png"
            save_proc = subprocess.run(
                [str(editor), save_flag, str(before_png), str(after_png)],
                cwd=case_dir,
                env=env,
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            if save_proc.returncode != 0:
                raise RuntimeError(
                    f"Animasyon kayıt testi başarısız ({save_flag}, rc={save_proc.returncode}):\n"
                    f"{save_proc.stdout}{save_proc.stderr}"
                )
            save_lines = save_proc.stdout.splitlines()
            expected_ok = "anim_save_ok frames=3 del=1 play_guard=1 mode=1"
            expected_detail = (
                f"anim_save_detail size={expected_w}x{expected_h} frames=3 del=1 "
                "empty_reset=1 clean_dirty=1 play_guard=1 mode=1"
            )
            if expected_ok not in save_lines or expected_detail not in save_lines:
                raise RuntimeError(
                    f"Beklenen kayıt kanıt satırları eksik ({label}):\n{save_proc.stdout}"
                )
            _validate_checksummed_file(case_dir / "editor_scene.mtscene", "mathot-scene-v1")
            _validate_anim_v1_file(case_dir / "editor_scene.mtscene.anim")

            bw, bh, bdata, b_px_sha = _read_png_validated(before_png, before_png.name)
            aw, ah, adata, a_px_sha = _read_png_validated(after_png, after_png.name)
            if (bw, bh) != (aw, ah):
                raise RuntimeError(
                    f"Öncesi/sonrası PNG boyutları uyuşmuyor ({label}): {bw}x{bh} != {aw}x{ah}"
                )
            if bw < expected_w or bh < expected_h:
                raise RuntimeError(
                    f"PNG boyutu mantıksal pencereden küçük ({label}): "
                    f"{bw}x{bh} < {expected_w}x{expected_h}"
                )
            if bdata == adata or b_px_sha == a_px_sha:
                raise RuntimeError(f"Silme öncesi ve sonrası ekran görüntüsü aynı ({label})")

            reload_proc = subprocess.run(
                [str(editor), "--test-anim-reload"],
                cwd=case_dir,
                env=env,
                capture_output=True,
                text=True,
                timeout=30,
                check=False,
            )
            if reload_proc.returncode != 0:
                raise RuntimeError(
                    f"Animasyon yeniden açma testi başarısız (rc={reload_proc.returncode}):\n"
                    f"{reload_proc.stdout}{reload_proc.stderr}"
                )
            expected_reload = "anim_reload_ok frames=3 order=0,2,1 ms=150,200,100 samples=18"
            if expected_reload not in reload_proc.stdout.splitlines():
                raise RuntimeError(
                    f"Beklenen yeniden açma kanıt satırı eksik ({label}):\n{reload_proc.stdout}"
                )
            mode_results[label] = {
                "size": [bw, bh],
                "before_sha256": hashlib.sha256(bdata).hexdigest(),
                "after_sha256": hashlib.sha256(adata).hexdigest(),
                "before_pixels_sha256": b_px_sha,
                "after_pixels_sha256": a_px_sha,
            }
            print(f"anim_shot_ok mode={label} png={bw}x{bh}")

        committed_shots: list[str] = []
        shots_rollback = None
        if shots_plan is not None:
            committed_shots, shots_rollback = _commit_staged_outputs(
                shots_plan[0], stage_shots, ANIM_SHOT_NAMES, SHOT_CLEAN_EXTS
            )
        if json_out_plan is not None:
            summary = {
                "version": version,
                "modes": mode_results,
                "frames": 3,
                "order": [0, 2, 1],
                "durations_ms": [150, 200, 100],
                "samples": 18,
                "shots": sorted(committed_shots),
            }
            try:
                _write_json_atomic(json_out_plan[0], summary)
            except Exception:
                if shots_rollback is not None:
                    shots_rollback()
                raise

    print(
        "Animasyon zaman çizelgesi, iki boyutta silme/ekran görüntüsü, "
        "yeni süreçte açma ve #30 eşleşmesi doğrulandı."
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
