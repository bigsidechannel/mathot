"""#73 teknik hazırlık: iki sahneli (menü + bölüm) örnek paketleme ve iki platform kontrolü."""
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
import tarfile
import tempfile
import zipfile
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
SHA256_HEX_RE = re.compile(r"^[0-9a-f]{64}$")
UINT_RE = re.compile(r"^[0-9]+$")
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


def _validate_repo_root(raw: str | None) -> Path:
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
    return resolved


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


def _validate_executable(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if os.name != "nt" and not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {raw}")
    return resolved


def _validate_pe64_bytes(data: bytes, label: str) -> None:
    if len(data) < 68 or data[:2] != b"MZ":
        raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (MZ imzası yok).")
    (pe_offset,) = struct.unpack_from("<I", data, 0x3C)
    if pe_offset < 64 or pe_offset > len(data) - 6:
        raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (bozuk PE ofseti).")
    if data[pe_offset : pe_offset + 4] != b"PE\x00\x00":
        raise ValueError(f"{label} geçerli bir PE64 ikilisi değil (PE imzası yok).")
    (machine,) = struct.unpack_from("<H", data, pe_offset + 4)
    if machine != 0x8664:
        raise ValueError(f"{label} x86_64 PE64 ikilisi değil (machine=0x{machine:04x}).")


def _validate_pe64_binary(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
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


def _resolve_fixtures_dir(repo_root: Path, editor: Path) -> Path:
    candidates = (repo_root / "tests/fixtures", repo_root / "fixtures", editor.parent / "fixtures")
    for cand in candidates:
        if os.path.lexists(cand):
            existed, resolved = _walk_check_no_symlinks(cand, True, "fixtures")
            if existed:
                return resolved
    raise ValueError(f"fixtures dizini bulunamadı: {candidates[0]}")


def _validate_png_fixture(raw: Path | str, label: str) -> Path:
    path = _validate_regular_file(raw, label, require_nonempty=True)
    data = path.read_bytes()
    if len(data) <= 33 or not data.startswith(PNG_SIGNATURE):
        raise ValueError(f"{label} geçerli PNG imzasına sahip değil: {path}")
    offset = 8
    ihdr_seen = iend_seen = False
    idat_parts: list[bytes] = []
    while offset + 12 <= len(data):
        (length,) = struct.unpack_from(">I", data, offset)
        ctype = data[offset + 4 : offset + 8]
        p_start = offset + 8
        p_end = p_start + length
        crc_end = p_end + 4
        if crc_end > len(data):
            raise ValueError(f"{label} PNG parçası kesik: {path}")
        payload = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        if crc_got != (zlib.crc32(ctype + payload) & 0xFFFFFFFF):
            raise ValueError(f"{label} PNG CRC32 uyuşmuyor: {path}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"{label} PNG IHDR geçersiz: {path}")
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if w <= 0 or h <= 0 or bit_depth == 0 or comp != 0 or filt != 0 or interlace not in (0, 1):
                raise ValueError(f"{label} PNG IHDR alanları geçersiz: {path}")
            if color_type not in (0, 2, 3, 4, 6):
                raise ValueError(f"{label} PNG renk türü geçersiz: {path}")
            ihdr_seen = True
        elif ctype == b"IDAT" and length > 0:
            idat_parts.append(payload)
        elif ctype == b"IEND":
            if length != 0:
                raise ValueError(f"{label} PNG IEND geçersiz: {path}")
            offset = crc_end
            iend_seen = True
            break
        offset = crc_end
    if not ihdr_seen or not iend_seen or offset != len(data) or not idat_parts:
        raise ValueError(f"{label} PNG yapısı eksik veya fazladan veri içeriyor: {path}")
    try:
        raw_pixels = zlib.decompress(b"".join(idat_parts))
    except zlib.error as exc:
        raise ValueError(f"{label} PNG IDAT açılamadı: {path}") from exc
    if not raw_pixels:
        raise ValueError(f"{label} PNG piksel verisi boş: {path}")
    return path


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


def _validate_json_out(
    raw: str,
    flag_name: str,
    repo_resolved: Path,
    forbidden_files: set[Path],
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


def _fnv1a64(data: bytes) -> int:
    checksum = 14695981039346656037
    for byte in data:
        checksum = ((checksum ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return checksum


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


def _sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def _verify_sha256_sidecar(archive: Path, sha_file: Path) -> str:
    _validate_regular_file(archive, archive.name, require_nonempty=True)
    _validate_regular_file(sha_file, sha_file.name, require_nonempty=True)
    actual = _sha256_file(archive)
    expected_line = f"{actual}  {archive.name}\n"
    raw_text = sha_file.read_text(encoding="utf-8", errors="strict")
    if raw_text != expected_line:
        parts = raw_text.strip().split()
        if len(parts) != 2 or not SHA256_HEX_RE.fullmatch(parts[0]) or parts[1] != archive.name:
            raise RuntimeError(f"Geçersiz .sha256 yan dosyası: {sha_file}")
        raise RuntimeError(f"SHA-256 uyuşmazlığı: {archive.name} (beklenen={parts[0]}, bulunan={actual})")
    return actual


def _validate_archive_member_path(name: str, expected_prefix: str, *, allow_root: bool) -> str:
    if not name or any(ord(ch) < 32 for ch in name):
        raise RuntimeError(f"Arşiv üye adı boş veya denetim karakteri içeriyor: {name!r}")
    if name.startswith("/") or "\\" in name or ":" in name:
        raise RuntimeError(f"Güvensiz arşiv üye yolu: {name!r}")
    stripped = name.rstrip("/")
    if not stripped:
        raise RuntimeError(f"Geçersiz arşiv üye yolu: {name!r}")
    parts = stripped.split("/")
    if any(part in ("", ".", "..") for part in parts):
        raise RuntimeError(f"Dizin geçişi veya geçersiz arşiv yolu: {name!r}")
    normalized = "/".join(parts)
    if normalized == expected_prefix:
        if not allow_root:
            raise RuntimeError(f"Beklenmeyen arşiv kök girişi: {name!r}")
        return normalized
    if not normalized.startswith(expected_prefix + "/"):
        raise RuntimeError(f"Arşiv üyesi beklenen kök dışında ({expected_prefix}): {name!r}")
    return normalized


def _extract_and_validate_linux_tar(archive: Path, clean: Path, pkg_prefix: str) -> Path:
    _validate_regular_file(archive, archive.name, require_nonempty=True)
    clean_resolved = clean.resolve(strict=True)
    seen: set[str] = set()
    file_modes: dict[str, int] = {}
    with tarfile.open(archive, "r:gz") as tf:
        members = tf.getmembers()
        if not members:
            raise RuntimeError(f"Linux arşivi boş: {archive}")
        for m in members:
            norm = _validate_archive_member_path(m.name, pkg_prefix, allow_root=True)
            if norm in seen:
                raise RuntimeError(f"Linux arşivinde yinelenen üye: {norm}")
            seen.add(norm)
            if m.issym() or m.islnk() or m.isdev() or m.ischr() or m.isblk() or m.isfifo():
                raise RuntimeError(f"Linux arşivinde yasak üye türü: {norm}")
            if not (m.isdir() or m.isfile()):
                raise RuntimeError(f"Linux arşivinde desteklenmeyen üye türü: {norm}")
            if m.size < 0:
                raise RuntimeError(f"Linux arşivinde negatif dosya boyutu: {norm}")
            if m.isfile():
                file_modes[norm] = m.mode
        for exec_rel in (f"{pkg_prefix}/oyna.sh", f"{pkg_prefix}/mathot-player"):
            if exec_rel not in file_modes:
                raise RuntimeError(f"Linux arşivinde çalıştırılabilir dosya eksik: {exec_rel}")
            if (file_modes[exec_rel] & 0o100) == 0:
                raise RuntimeError(f"Linux arşivinde çalıştırma izni eksik: {exec_rel}")
        for m in members:
            norm = _validate_archive_member_path(m.name, pkg_prefix, allow_root=True)
            dest = (clean_resolved / norm).resolve(strict=False)
            if not dest.is_relative_to(clean_resolved):
                raise RuntimeError(f"Arşiv çıkarma hedefi sınır dışında: {norm}")
            if m.isdir():
                dest.mkdir(parents=True, exist_ok=True)
            else:
                dest.parent.mkdir(parents=True, exist_ok=True)
                extracted = tf.extractfile(m)
                if extracted is None:
                    raise RuntimeError(f"Linux arşiv üyesi okunamadı: {norm}")
                with extracted:
                    content = extracted.read()
                if len(content) != m.size:
                    raise RuntimeError(f"Linux arşiv üyesi boyutu uyuşmuyor: {norm}")
                dest.write_bytes(content)
                dest.chmod(0o755 if (m.mode & 0o100) else 0o644)
    return clean_resolved / pkg_prefix


def _validate_windows_zip(
    win_zip: Path,
    win_prefix: str,
    version: str,
    *,
    require_sdl_dll: bool,
) -> None:
    _validate_regular_file(win_zip, win_zip.name, require_nonempty=True)
    with zipfile.ZipFile(win_zip, "r") as zf:
        try:
            bad_member = zf.testzip()
        except (zlib.error, RuntimeError, zipfile.BadZipFile) as exc:
            raise RuntimeError(f"Windows arşivi bozuk veya açılamıyor: {exc}") from exc
        if bad_member is not None:
            raise RuntimeError(f"Windows arşivinde bozuk CRC32: {bad_member}")
        infos = zf.infolist()
        if not infos:
            raise RuntimeError(f"Windows arşivi boş: {win_zip}")
        seen: set[str] = set()
        file_names: set[str] = set()
        for zi in infos:
            norm = _validate_archive_member_path(zi.filename, win_prefix, allow_root=True)
            if norm in seen:
                raise RuntimeError(f"Windows arşivinde yinelenen üye: {norm}")
            seen.add(norm)
            unix_mode = (zi.external_attr >> 16) & 0o170000
            if unix_mode == stat.S_IFLNK:
                raise RuntimeError(f"Windows arşivinde sembolik bağlantı yasak: {norm}")
            if not zi.is_dir():
                if zi.file_size < 0:
                    raise RuntimeError(f"Windows arşivinde negatif dosya boyutu: {norm}")
                file_names.add(norm)
        pref = f"{win_prefix}/"
        for forbidden in ("project/scenes/main.mtscene.selection", "project/scenes/level2.mtscene.autosave"):
            if pref + forbidden in file_names:
                raise RuntimeError(f"Windows paketine editör durumu girdi: {forbidden}")
        for rel in (
            "oyna.bat",
            "mathot-player.exe",
            "VERSION.txt",
            "LICENSES/third_party.md",
            "project/project.mtproj",
            "project/scenes/main.mtscene",
            "project/scenes/main.mtscene.rules",
            "project/scenes/level2.mtscene",
            "project/scenes/level2.mtscene.rules",
            "project/assets/red.png",
            "project/assets/green.png",
            "project/assets/tone.wav",
        ):
            if pref + rel not in file_names:
                raise RuntimeError(f"Windows paketinde eksik: {rel}")
        if not any(name.startswith(pref + "editor-data/") for name in file_names):
            raise RuntimeError("Windows paketinde editor-data dosyası yok.")
        ver_text = zf.read(pref + "VERSION.txt").decode("utf-8", errors="strict")
        for expected_line in ("game=iki-sahneli-ornek", f"mathot={version}", "target=windows"):
            if expected_line not in ver_text.splitlines():
                raise RuntimeError(f"Windows VERSION.txt beklenen satırı içermiyor: {expected_line}")
        _validate_pe64_bytes(zf.read(pref + "mathot-player.exe"), "Windows mathot-player.exe")
        if require_sdl_dll:
            if pref + "SDL3.dll" not in file_names:
                raise RuntimeError("Windows paketinde SDL3.dll eksik.")
            _validate_pe64_bytes(zf.read(pref + "SDL3.dll"), "Windows SDL3.dll")


def parse_player_project_ok(text: str) -> tuple[str, dict[str, int]]:
    matched_line: str | None = None
    for raw_line in text.splitlines():
        parts = raw_line.strip().split()
        if parts and parts[0] == "PLAYER_PROJECT_OK":
            if matched_line is not None:
                raise RuntimeError("Yinelenen PLAYER_PROJECT_OK satırı bulundu.")
            matched_line = raw_line.strip()
    if matched_line is None:
        raise RuntimeError(f"Beklenen PLAYER_PROJECT_OK satırı yok: {text}")
    parsed: dict[str, int] = {}
    for tok in matched_line.split()[1:]:
        if "=" not in tok:
            raise RuntimeError(f"Hatalı PLAYER_PROJECT_OK belirteci: {tok!r}")
        k, v = tok.split("=", 1)
        if not k or not UINT_RE.fullmatch(v):
            raise RuntimeError(f"Geçersiz PLAYER_PROJECT_OK alanı: {tok!r}")
        if k in parsed:
            raise RuntimeError(f"Yinelenen PLAYER_PROJECT_OK alanı: {k}")
        parsed[k] = int(v)
    for req in ("nodes", "rules", "frames"):
        if req not in parsed:
            raise RuntimeError(f"PLAYER_PROJECT_OK eksik alan: {req}")
    return matched_line, parsed


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("editor")
    parser.add_argument("player")
    parser.add_argument("win_player_pos", nargs="?", default=None)
    parser.add_argument("win_sdl_pos", nargs="?", default=None)
    parser.add_argument("--win-player", default=None)
    parser.add_argument("--win-sdl-dll", default=None)
    parser.add_argument("--json-out", default=None)
    parser.add_argument("--repo-root", default=None)
    args = parser.parse_args(argv)

    if args.win_player_pos is not None and args.win_player is not None:
        raise ValueError("win_player hem konumsal hem --win-player ile verilemez.")
    if args.win_sdl_pos is not None and args.win_sdl_dll is not None:
        raise ValueError("win_sdl hem konumsal hem --win-sdl-dll ile verilemez.")
    raw_win_player = args.win_player if args.win_player is not None else args.win_player_pos
    raw_win_sdl = args.win_sdl_dll if args.win_sdl_dll is not None else args.win_sdl_pos
    if raw_win_sdl is not None and raw_win_player is None:
        raise ValueError("--win-sdl-dll yalnız win_player ile kullanılabilir.")

    repo_root = _validate_repo_root(args.repo_root)
    editor = _validate_executable(args.editor, "editor")
    player = _validate_executable(args.player, "player")
    if editor == player:
        raise ValueError("editor ve player aynı dosya olamaz.")

    version_file = _validate_regular_file(repo_root / "VERSION", "VERSION", require_nonempty=True)
    version = version_file.read_text(encoding="utf-8", errors="strict").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    packager = _validate_regular_file(repo_root / "scripts/oyun-paketle.py", "oyun-paketle.py")
    _validate_regular_file(repo_root / "third_party/README.md", "third_party/README.md")

    fixtures = _resolve_fixtures_dir(repo_root, editor)
    red_png = _validate_png_fixture(fixtures / "images/red.png", "red.png")
    green_png = _validate_png_fixture(fixtures / "images/green.png", "green.png")
    tone_wav = _validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")

    editor_data = _validate_dir_tree_no_symlinks(player.parent / "editor-data", "editor-data", require_nonempty=True)

    win_player: Path | None = None
    win_sdl_dll: Path | None = None
    if raw_win_player is not None:
        win_player = _validate_pe64_binary(raw_win_player, "win_player")
        if win_player in (editor, player):
            raise ValueError("win_player editor veya player ile aynı dosya olamaz.")
    if raw_win_sdl is not None:
        win_sdl_dll = _validate_pe64_binary(raw_win_sdl, "win_sdl")
        if win_sdl_dll in (editor, player, win_player):
            raise ValueError("win_sdl diğer girdi dosyalarıyla aynı olamaz.")

    forbidden_files: set[Path] = {editor, player, packager, version_file, red_png, green_png, tone_wav}
    if win_player is not None:
        forbidden_files.add(win_player)
    if win_sdl_dll is not None:
        forbidden_files.add(win_sdl_dll)
    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, forbidden_files)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "iki-sahneli-ornek"
        dist = root / "dist"
        clean = root / "temiz"
        clean.mkdir()
        env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

        build_res = subprocess.run(
            [str(editor), "--test-nocode-build", str(proj), str(red_png), str(green_png), str(tone_wav)],
            env=env, capture_output=True, text=True, timeout=30, check=False,
        )
        if build_res.returncode != 0:
            raise RuntimeError(f"--test-nocode-build başarısız: {build_res.stdout} {build_res.stderr}")
        _validate_checksummed_file(proj / "project.mtproj", "mathot-project-v1")
        main_scene_bytes = _validate_checksummed_file(proj / "scenes/main.mtscene", "mathot-scene-v1")
        main_rules_bytes = _validate_checksummed_file(proj / "scenes/main.mtscene.rules", "mathot-rules-v1")
        selection = Path("scenes/main.mtscene.selection")
        _validate_regular_file(proj / selection, selection.as_posix(), require_nonempty=True)

        _write_bytes_atomic(proj / "scenes/level2.mtscene", main_scene_bytes)
        _write_bytes_atomic(proj / "scenes/level2.mtscene.rules", main_rules_bytes)
        autosave = Path("scenes/level2.mtscene.autosave")
        _write_bytes_atomic(proj / autosave, main_scene_bytes)

        lin_res = subprocess.run(
            [
                sys.executable, str(packager), "--target", "linux", "--project", str(proj),
                "--player", str(player), "--editor-data", str(editor_data),
                "--out", str(dist), "--name", "iki-sahneli-ornek",
            ],
            capture_output=True, text=True, timeout=30, check=False,
        )
        if lin_res.returncode != 0:
            raise RuntimeError(f"Linux paketleme başarısız: {lin_res.stdout} {lin_res.stderr}")

        pkg_prefix = f"iki-sahneli-ornek-{version}-linux-x86_64"
        lin_tar = dist / f"{pkg_prefix}.tar.gz"
        linux_sha256 = _verify_sha256_sidecar(lin_tar, dist / f"{pkg_prefix}.tar.gz.sha256")
        pkg = _extract_and_validate_linux_tar(lin_tar, clean, pkg_prefix)

        if os.path.lexists(pkg / "project" / selection) or not (proj / selection).is_file():
            raise RuntimeError("Editör seçimi Linux paketine girdi veya kaynak kayboldu.")
        if os.path.lexists(pkg / "project" / autosave) or not (proj / autosave).is_file():
            raise RuntimeError("Kurtarma kopyası Linux paketine girdi veya kaynak kayboldu.")
        for rel in (
            "oyna.sh",
            "mathot-player",
            "VERSION.txt",
            "LICENSES/third_party.md",
            "project/project.mtproj",
            "project/scenes/main.mtscene",
            "project/scenes/main.mtscene.rules",
            "project/scenes/level2.mtscene",
            "project/scenes/level2.mtscene.rules",
            "project/assets/red.png",
            "project/assets/green.png",
            "project/assets/tone.wav",
        ):
            _validate_regular_file(pkg / rel, rel, require_nonempty=True)
        _validate_dir_tree_no_symlinks(pkg / "editor-data", "pkg editor-data", require_nonempty=True)
        ver_lines = (pkg / "VERSION.txt").read_text(encoding="utf-8", errors="strict").splitlines()
        for expected_line in ("game=iki-sahneli-ornek", f"mathot={version}", "target=linux"):
            if expected_line not in ver_lines:
                raise RuntimeError(f"Linux VERSION.txt beklenen satırı içermiyor: {expected_line}")

        run = subprocess.run(
            [str(pkg / "oyna.sh"), "--smoke-frames", "5"],
            cwd=clean, env=env, capture_output=True, text=True, timeout=30, check=False,
        )
        if run.returncode != 0:
            raise RuntimeError(f"Temiz paket oynatma hatası: {run.stdout} {run.stderr}")
        player_ok_line, player_metrics = parse_player_project_ok(run.stdout)
        if player_metrics["frames"] != 5 or player_metrics["nodes"] < 1:
            raise RuntimeError(f"Beklenmeyen player ölçümleri: {player_metrics}")

        win_msg = ""
        windows_archive_name: str | None = None
        windows_sha256: str | None = None
        if win_player is not None:
            cmd = [
                sys.executable, str(packager), "--target", "windows", "--project", str(proj),
                "--player", str(win_player), "--editor-data", str(editor_data),
                "--out", str(dist), "--name", "iki-sahneli-ornek",
            ]
            if win_sdl_dll is not None:
                cmd += ["--sdl-dll", str(win_sdl_dll)]
            win_res = subprocess.run(cmd, capture_output=True, text=True, timeout=30, check=False)
            if win_res.returncode != 0:
                raise RuntimeError(f"Windows paketleme başarısız: {win_res.stdout} {win_res.stderr}")
            win_prefix = f"iki-sahneli-ornek-{version}-windows-x86_64"
            wzip = dist / f"{win_prefix}.zip"
            windows_sha256 = _verify_sha256_sidecar(wzip, dist / f"{win_prefix}.zip.sha256")
            _validate_windows_zip(wzip, win_prefix, version, require_sdl_dll=win_sdl_dll is not None)
            windows_archive_name = wzip.name
            win_msg = f" win_zip={wzip.name}"

        summary = {
            "version": version,
            "linux_archive": lin_tar.name,
            "linux_sha256": linux_sha256,
            "windows_archive": windows_archive_name,
            "windows_sha256": windows_sha256,
            "scenes": ["scenes/main.mtscene", "scenes/level2.mtscene"],
            "player": player_metrics,
        }
        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], summary)

    print(f"two_scene_prep_ok {player_ok_line}{win_msg}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)

