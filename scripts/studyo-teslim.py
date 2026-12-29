"""#67 ve #152: Temiz kurulum editör arşivinden bağımlılık, lisans, kodsuz örnek,
iki ölçek ve birleşik 2D oyun teslimi (PNG+Atlas animasyon, WAV, kural, paketleme,
taşınan başlatıcı eşliği ve hata korumaları) testi."""
import argparse
import errno
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import wave
import zipfile
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"
VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
SHA256_HEX_RE = re.compile(r"^[0-9a-f]{64}$")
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
LINUX_APPS = ("mathot-editor", "mathot-player", "mathot-cube3d", "mathot-arcade")
SHOT_NAMES = (
    "delivery-editor-1360x824.png",
    "delivery-editor-960x660.png",
    "delivery-player-f12.png",
    "delivery-player-f23.png",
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


def _validate_existing_dir(raw: Path | str, label: str) -> Path:
    dir_raw, dir_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(dir_raw, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {dir_raw}")
    abs_raw = dir_raw if dir_raw.is_absolute() else (Path.cwd() / dir_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {dir_raw}")
    if _is_blocked_system_path(resolved, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {dir_raw}")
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


def _validate_elf64_executable(raw: Path | str, label: str) -> Path:
    resolved = _validate_executable(raw, label)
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
    resolved = _validate_existing_dir(raw, label)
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


def _validate_png_fixture(raw: Path | str, label: str) -> Path:
    path = _validate_regular_file(raw, label, require_nonempty=True)
    data = path.read_bytes()
    if len(data) <= 33 or not data.startswith(PNG_MAGIC):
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


def _validate_shots_dir(
    raw: str,
    repo_resolved: Path,
    forbidden_dirs: set[Path],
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
            if entry.name.endswith(".png"):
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
    if shots_resolved is not None and resolved.parent == shots_resolved and resolved.name.endswith(".png"):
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


def _commit_staged_shots(shots_abs: Path, stage_shots: Path) -> tuple[list[str], object]:
    created_dirs = _ensure_dir_tracked(shots_abs)
    resolved_dir = shots_abs.resolve(strict=True)
    prior_pngs: dict[str, bytes] = {}
    for entry in sorted(resolved_dir.iterdir()):
        if entry.name.endswith(".png"):
            st = os.lstat(entry)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                _cleanup_created_dirs(created_dirs)
                raise RuntimeError(f"--shots-dir içindeki mevcut PNG yolu normal dosya değil: {entry}")
            prior_pngs[entry.name] = entry.read_bytes()

    staged_data = {name: (stage_shots / name).read_bytes() for name in SHOT_NAMES}
    written_names: list[str] = []
    removed_names: list[str] = []

    def rollback() -> None:
        for name in written_names:
            target = resolved_dir / name
            if name in prior_pngs:
                try:
                    _write_bytes_atomic(target, prior_pngs[name])
                except OSError:
                    pass
            else:
                try:
                    target.unlink()
                except OSError:
                    pass
        for name in removed_names:
            try:
                _write_bytes_atomic(resolved_dir / name, prior_pngs[name])
            except OSError:
                pass
        _fsync_directory(resolved_dir)
        _cleanup_created_dirs(created_dirs)

    try:
        for name, data in staged_data.items():
            _write_bytes_atomic(resolved_dir / name, data)
            written_names.append(name)
        for old_name in sorted(prior_pngs):
            if old_name not in staged_data:
                (resolved_dir / old_name).unlink()
                removed_names.append(old_name)
        _fsync_directory(resolved_dir)
    except Exception:
        rollback()
        raise
    return list(SHOT_NAMES), rollback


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


def _extract_and_validate_linux_tar(
    archive: Path,
    clean: Path,
    pkg_prefix: str,
    required_execs: tuple[str, ...],
) -> Path:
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
        for rel in required_execs:
            exec_rel = f"{pkg_prefix}/{rel}"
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


def _validate_windows_apps_zip(win_zip: Path, win_prefix: str, version: str) -> None:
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
        for rel in (
            "editor.bat",
            "mathot-editor.exe",
            "mathot-player.exe",
            "SDL3.dll",
            "VERSION.txt",
            "LICENSES/third_party.md",
        ):
            if pref + rel not in file_names:
                raise RuntimeError(f"Windows editör arşivinde eksik: {rel}")
        if not any(name.startswith(pref + "editor-data/") for name in file_names):
            raise RuntimeError("Windows editör arşivinde editor-data klasörü eksik.")
        for forbidden in ("include", "libmathot.a", "CTestTestfile.cmake"):
            if (
                pref + forbidden in seen
                or any(name.startswith(pref + forbidden + "/") for name in seen)
            ):
                raise RuntimeError(f"SDK/test dosyası Windows editör arşivine sızmış: {forbidden}")
        ver_text = zf.read(pref + "VERSION.txt").decode("utf-8", errors="strict")
        for expected_line in ("app=mathot-editor", f"mathot={version}", "target=windows-x86_64"):
            if expected_line not in ver_text.splitlines():
                raise RuntimeError(f"Windows VERSION.txt beklenen satırı içermiyor: {expected_line}")
        for pe_rel in ("mathot-editor.exe", "mathot-player.exe", "SDL3.dll"):
            _validate_pe64_bytes(zf.read(pref + pe_rel), f"Windows {pe_rel}")


def _png_chunk(ctype: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def _write_rgba_png(path: Path, width: int, height: int, row_bytes: bytes) -> None:
    raw = bytearray()
    for _ in range(height):
        raw.append(0)
        raw.extend(row_bytes)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    data = (
        PNG_MAGIC
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + _png_chunk(b"IEND", b"")
    )
    _write_bytes_atomic(path, data)


def write_solid_rgba_png(path: Path, width: int, height: int, rgba: bytes) -> None:
    _write_rgba_png(path, width, height, rgba * width)


def write_split_rgba_png(
    path: Path, width: int, height: int, left_rgba: bytes, right_rgba: bytes
) -> None:
    half = width // 2
    _write_rgba_png(path, width, height, left_rgba * half + right_rgba * (width - half))


def write_pcm_wav(path: Path) -> None:
    """Bağımlılıksız stdlib ile 16-bit mono PCM WAV yazar."""
    rate = 22050
    frames = int(rate * 0.12)
    samples = bytearray()
    for i in range(frames):
        val = int(16000 * math.sin(2.0 * math.pi * 440.0 * i / rate))
        samples.extend(struct.pack("<h", val))
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        wf.writeframes(bytes(samples))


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


def read_png_rgba(path: Path) -> tuple[int, int, bytes]:
    """8-bit RGB veya RGBA PNG dosyasını tam bütünlük doğrulamasıyla RGBA8 baytlarına çözer."""
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    data = resolved.read_bytes()
    if len(data) <= 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG: {resolved}")
    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    ihdr_seen = iend_seen = False
    idat = bytearray()
    while pos + 12 <= len(data):
        (length,) = struct.unpack_from(">I", data, pos)
        ctype = data[pos + 4 : pos + 8]
        p_start = pos + 8
        p_end = p_start + length
        crc_end = p_end + 4
        if crc_end > len(data):
            raise RuntimeError(f"Kesik PNG parçası: {resolved}")
        chunk = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        if crc_got != (zlib.crc32(ctype + chunk) & 0xFFFFFFFF):
            raise RuntimeError(f"PNG CRC32 uyuşmuyor: {resolved}")
        pos = crc_end
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise RuntimeError(f"PNG IHDR ilk parça değil veya geçersiz: {resolved}")
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(
                ">IIBBBBB", chunk
            )
            if width <= 0 or height <= 0 or comp != 0 or filt != 0:
                raise RuntimeError(f"Geçersiz PNG IHDR alanları: {resolved}")
            ihdr_seen = True
        elif ctype == b"IDAT":
            if length > 0:
                idat.extend(chunk)
        elif ctype == b"IEND":
            if length != 0:
                raise RuntimeError(f"Geçersiz PNG IEND parçası: {resolved}")
            iend_seen = True
            break
    if not ihdr_seen or not iend_seen or pos != len(data) or not idat:
        raise RuntimeError(f"PNG yapısı eksik veya fazladan veri içeriyor: {resolved}")
    if bit_depth != 8 or interlace != 0 or color_type not in (2, 6):
        raise RuntimeError(f"Desteklenmeyen PNG biçimi: {resolved}")
    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    try:
        raw = zlib.decompress(bytes(idat))
    except zlib.error as exc:
        raise RuntimeError(f"PNG IDAT açılamadı: {resolved}") from exc
    expected_len = height * (1 + stride)
    if len(raw) != expected_len:
        raise RuntimeError(f"PNG piksel boyutu uyuşmuyor ({len(raw)} != {expected_len}): {resolved}")
    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    cur = bytearray(stride)
    off = 0
    for y in range(height):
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
            raise RuntimeError(f"Bilinmeyen PNG filtresi ({flt}): {resolved}")
        if bpp == 4:
            out[y * width * 4 : (y + 1) * width * 4] = cur
        else:
            dst = y * width * 4
            for x in range(width):
                out[dst + x * 4 : dst + x * 4 + 3] = cur[x * 3 : x * 3 + 3]
                out[dst + x * 4 + 3] = 255
        prev, cur = cur, prev
    return width, height, bytes(out)


def sample_world_rgba(
    width: int, height: int, rgba: bytes, wx: float, wy: float
) -> tuple[int, int, int, int]:
    zoom = min(width / 16.0, height / 9.0)
    px = int(round(width * 0.5 + wx * zoom))
    py = int(round(height * 0.5 - wy * zoom))
    if px < 0 or py < 0 or px >= width or py >= height:
        raise RuntimeError(f"Dünya noktası ({wx},{wy}) ekran dışında ({px},{py})")
    off = (py * width + px) * 4
    return rgba[off], rgba[off + 1], rgba[off + 2], rgba[off + 3]


def _check_color(c: tuple[int, int, int, int], expect: str, label: str) -> None:
    r, g, b, a = c
    checks = {
        "red": a > 200 and r > 180 and g < 80 and b < 80,
        "green": a > 200 and g > 180 and r < 80 and b < 80,
        "blue": a > 200 and b > 180 and r < 80 and g < 80,
        "yellow": a > 200 and r > 180 and g > 180 and b < 80,
        "cyan": a > 200 and r < 100 and g > 160 and b > 180,
    }
    if not checks[expect]:
        raise RuntimeError(f"Piksel rengi hatalı ({label}): expect={expect} got={c}")


def _run_checked(cmd: list[str], cwd: Path, env: dict[str, str], label: str) -> str:
    res = subprocess.run(
        cmd, cwd=str(cwd), env=env, capture_output=True, text=True, timeout=45, check=False
    )
    if res.returncode != 0:
        raise RuntimeError(
            f"{label} başarısız (rc={res.returncode}):\n"
            f"CMD: {' '.join(cmd)}\n{res.stdout}\n{res.stderr}"
        )
    return res.stdout


def _parse_frame_x(frame_line: str) -> float:
    for part in frame_line.split():
        if part.startswith("x="):
            val = float(part.split("=", 1)[1])
            if not math.isfinite(val):
                raise RuntimeError(f"Sonlu olmayan x değeri: {frame_line}")
            return val
    raise RuntimeError(f"project_frame satırında x= yok: {frame_line}")


def _validate_exported_pkg_dir(bundle_dir: Path, required_rels: tuple[str, ...]) -> None:
    resolved = _validate_dir_tree_no_symlinks(bundle_dir, "dışa aktarılan paket", require_nonempty=True)
    _validate_elf64_executable(resolved / "mathot-player", "paket mathot-player")
    _validate_executable(resolved / "oyna.sh", "paket oyna.sh")
    for rel in required_rels:
        _validate_regular_file(resolved / rel, rel, require_nonempty=True)
    _validate_dir_tree_no_symlinks(resolved / "editor-data", "paket editor-data", require_nonempty=True)


def run_integrated_delivery(
    editor: Path, root: Path, clean: Path, env: dict[str, str], stage_shots: Path
) -> dict[str, object]:
    """#152: Tek boş projeden 2 boyut UI, PNG+Atlas animasyon, WAV/kural, ayrı
    süreç yeniden açma + File/Tools Package Game, taşınan Unicode paket başlatıcı
    eşliği, görünür piksel kanıtı ve eksik kaynak/kayıt hatası korumaları."""
    ext = root / "dis_varliklar"
    ext.mkdir(parents=True, exist_ok=True)
    stage_shots.mkdir(parents=True, exist_ok=True)
    prop_png = ext / "prop.png"
    png_a = ext / "png_a.png"
    png_b = ext / "png_b.png"
    atlas_sheet = ext / "atlas_sheet.png"
    atlas_json = ext / "atlas_hero.atlas.json"
    hit_wav = ext / "hit.wav"

    write_solid_rgba_png(prop_png, 16, 16, b"\x00\xdc\xdc\xff")
    write_solid_rgba_png(png_a, 16, 16, b"\xff\x00\x00\xff")
    write_solid_rgba_png(png_b, 16, 16, b"\x00\xff\x00\xff")
    write_split_rgba_png(
        atlas_sheet, 32, 16, b"\x00\x00\xff\xff", b"\xff\xff\x00\xff"
    )
    _write_bytes_atomic(
        atlas_json,
        json.dumps(
            {
                "format": "mathot-atlas-v1",
                "image": "atlas_sheet.png",
                "cell_w": 16,
                "cell_h": 16,
                "margin": 0,
                "spacing": 0,
                "frames": [
                    {"id": "pose_a", "x": 0, "y": 0, "w": 16, "h": 16, "pivot": [0.5, 0.5]},
                    {"id": "pose_b", "x": 16, "y": 0, "w": 16, "h": 16, "pivot": [0.5, 0.5]},
                ],
            }
        ).encode("utf-8"),
    )
    write_pcm_wav(hit_wav)

    shot_normal = stage_shots / "delivery-editor-1360x824.png"
    shot_compact = stage_shots / "delivery-editor-960x660.png"

    proj_normal = root / "entegre_proje_normal"
    proj_compact = root / "entegre_proje_compact"
    for label, flag, proj, exp_compact, exp_w, exp_h, shot in [
        ("normal", "--test-delivery-build", proj_normal, 0, 1360, 824, shot_normal),
        ("compact", "--test-delivery-build-compact", proj_compact, 1, 960, 660, shot_compact),
    ]:
        out = _run_checked(
            [
                str(editor), flag, str(proj), str(prop_png), str(png_a), str(png_b),
                str(atlas_json), str(hit_wav), str(shot),
            ],
            clean, env, f"delivery_build({label})",
        )
        expected = (
            f"DELIVERY_BUILD_OK compact={exp_compact} size={exp_w}x{exp_h} "
            "scenes=2 nodes=3 clips=2 rules=3 tab=rules rules_hits_ok=1 clipped=0"
        )
        if expected not in out.splitlines():
            raise RuntimeError(f"Beklenen build satırı eksik ({label}):\n{out}")
        sw, sh, _ = read_png_rgba(shot)
        if sw < exp_w or sh < exp_h:
            raise RuntimeError(f"Editör ekran görüntüsü küçük ({label}): {sw}x{sh}")
        anim_txt = (proj / "scenes/main.mtscene.anim").read_text(encoding="utf-8")
        rules_txt = (proj / "scenes/main.mtscene.rules").read_text(encoding="utf-8")
        if (
            not anim_txt.startswith("mathot-anim-v2\n")
            or "|png|assets/png_a.png" not in anim_txt
            or "|atlas|assets/atlas_hero.atlas.json|pose_a" not in anim_txt
            or not rules_txt.startswith("mathot-rules-v1\n")
            or not (proj / "scenes/scene2.mtscene").is_file()
        ):
            raise RuntimeError(f"Kaydedilen proje dosyaları eksik ({label})")
        print(f"{expected} shot={sw}x{sh}")

    pkg_out = root / "entegre_paket"
    pkg_compact_out = root / "entegre_paket_compact"
    for label, proj, out_dir in [
        ("normal", proj_normal, pkg_out),
        ("compact", proj_compact, pkg_compact_out),
    ]:
        re_out = _run_checked(
            [str(editor), "--test-delivery-reopen", str(proj / "project.mtproj"), str(out_dir)],
            clean, env, f"delivery_reopen_export({label})",
        )
        exp_re = (
            "DELIVERY_REOPEN_EXPORT_OK scenes=2 nodes=3 clips=2 rules=3 "
            "file_export=1 tools_guard=1"
        )
        if exp_re not in re_out.splitlines():
            raise RuntimeError(f"Beklenen reopen/export satırı eksik ({label}):\n{re_out}")
        print(f"{exp_re} variant={label}")

    required_pkg_files = (
        "VERSION.txt",
        "LICENSES/third_party.md",
        "project/project.mtproj",
        "project/scenes/main.mtscene",
        "project/scenes/main.mtscene.anim",
        "project/scenes/main.mtscene.rules",
        "project/scenes/scene2.mtscene",
        "project/assets/prop.png",
        "project/assets/png_a.png",
        "project/assets/png_b.png",
        "project/assets/atlas_sheet.png",
        "project/assets/atlas_hero.atlas.json",
        "project/assets/hit.wav",
    )
    _validate_exported_pkg_dir(pkg_out, required_pkg_files)
    _validate_exported_pkg_dir(pkg_compact_out, required_pkg_files)

    ed_anim_trace = root / "delivery-editor.anim.trace"
    ed_parity_out = _run_checked(
        [str(editor), "--test-delivery-parity", str(proj_normal / "project.mtproj"), str(ed_anim_trace)],
        clean, env, "delivery_parity_editor",
    )
    exp_ed = (
        "DELIVERY_PARITY_EDITOR_OK frames=24 clips=2 audio_fires=1 "
        "audio_stream=1 score=10 colors_ok=1"
    )
    ed_lines = ed_parity_out.splitlines()
    if exp_ed not in ed_lines:
        raise RuntimeError(f"Editör eşlik kanıtı eksik:\n{ed_parity_out}")
    ed_rule_frames = [ln for ln in ed_lines if ln.startswith("project_frame=")]
    ed_anim_lines = ed_anim_trace.read_text(encoding="utf-8").splitlines()
    if len(ed_rule_frames) != 24 or len(ed_anim_lines) != 48:
        raise RuntimeError(
            f"Editör iz satır sayısı hatalı: rule={len(ed_rule_frames)} anim={len(ed_anim_lines)}"
        )
    print(exp_ed)

    err_root = root / "hata_korumalari"
    err_root.mkdir(parents=True, exist_ok=True)
    missing_cases = [
        ("missing_png_frame", "assets/png_b.png", lambda d: (d / "assets/png_b.png").unlink()),
        ("missing_atlas_file", "assets/atlas_hero.atlas.json", lambda d: (d / "assets/atlas_hero.atlas.json").unlink()),
        (
            "missing_atlas_frame_id",
            "pose_b",
            lambda d: (d / "assets/atlas_hero.atlas.json").write_text(
                json.dumps(
                    {
                        **json.loads((d / "assets/atlas_hero.atlas.json").read_text(encoding="utf-8")),
                        "frames": [
                            f
                            for f in json.loads((d / "assets/atlas_hero.atlas.json").read_text(encoding="utf-8"))["frames"]
                            if f["id"] != "pose_b"
                        ],
                    }
                ),
                encoding="utf-8",
            ),
        ),
        ("missing_wav_rule", "assets/hit.wav", lambda d: (d / "assets/hit.wav").unlink()),
        ("missing_sprite", "assets/prop.png", lambda d: (d / "assets/prop.png").unlink()),
    ]
    for case_name, needle, mutator in missing_cases:
        cdir = err_root / case_name
        shutil.copytree(proj_normal, cdir)
        mutator(cdir)
        mout = _run_checked(
            [str(editor), "--test-delivery-missing", str(cdir / "project.mtproj"), needle],
            clean, env, f"delivery_missing({case_name})",
        )
        if not any(ln.startswith(f"DELIVERY_MISSING_OK needle={needle} ") for ln in mout.splitlines()):
            raise RuntimeError(f"Eksik kaynak tanısı eksik ({case_name}):\n{mout}")

    sf_dir = err_root / "save_fail"
    shutil.copytree(proj_normal, sf_dir)
    sf_out = _run_checked(
        [str(editor), "--test-delivery-save-fail", str(sf_dir / "project.mtproj")],
        clean, env, "delivery_save_fail",
    )
    exp_sf = (
        "DELIVERY_SAVE_FAIL_OK anim_preserved=1 rules_preserved=1 "
        "scene_preserved=1 dirty_kept=1"
    )
    if exp_sf not in sf_out.splitlines():
        raise RuntimeError(f"Başarısız kayıt atomik koruması eksik:\n{sf_out}")
    sf_trace = err_root / "save_fail_verify.trace"
    sf_verify = _run_checked(
        [str(editor), "--test-delivery-parity", str(sf_dir / "project.mtproj"), str(sf_trace)],
        clean, env, "delivery_save_fail_reverify",
    )
    if exp_ed not in sf_verify.splitlines():
        raise RuntimeError(f"Save-fail sonrası yeniden açma başarısız:\n{sf_verify}")
    print(f"{exp_sf} missing_guards={len(missing_cases)}")

    moved_pkg = root / "Temiz Sistem" / "Taşınmış Oyun Şölen 152"
    moved_pkg.parent.mkdir(parents=True, exist_ok=True)
    shutil.move(str(pkg_out), str(moved_pkg))
    for obsolete in (proj_normal, proj_compact, pkg_compact_out, ext, err_root):
        shutil.rmtree(obsolete)

    pl_anim_trace = root / "delivery-player.anim.trace"
    pl_shot0 = root / "delivery-player-f0.png"
    pl_shot1 = stage_shots / "delivery-player-f12.png"
    pl_shot2 = stage_shots / "delivery-player-f23.png"
    pl_out = _run_checked(
        [
            str(moved_pkg / "oyna.sh"), "--smoke-frames", "24", "--test-right",
            "--anim-trace", str(pl_anim_trace), str(pl_shot0), str(pl_shot1), str(pl_shot2),
        ],
        root, env, "delivery_moved_launcher",
    )
    pl_lines = pl_out.splitlines()
    for req in (
        "PLAYER_PROJECT_OK nodes=3 rules=3 frames=24 score=10",
        "PLAYER_AUDIO_STREAM active=1 fires=1",
    ):
        if req not in pl_lines:
            raise RuntimeError(f"Taşınan paket çıktısında beklenen satır yok ({req}):\n{pl_out}")
    if not any(
        ln.startswith("nocode_player ") and "audio=1 score=10 restarts=0" in ln
        for ln in pl_lines
    ):
        raise RuntimeError(f"Taşınan paket kural/ses özeti hatalı:\n{pl_out}")

    pl_rule_frames = [ln for ln in pl_lines if ln.startswith("project_frame=")]
    pl_anim_lines = pl_anim_trace.read_text(encoding="utf-8").splitlines()
    if pl_rule_frames != ed_rule_frames:
        raise RuntimeError(
            "Editör ve taşınan paket kural/konum izleri eşleşmiyor!\n"
            f"EDITOR:\n{ed_rule_frames}\nPLAYER:\n{pl_rule_frames}"
        )
    if pl_anim_lines != ed_anim_lines:
        raise RuntimeError(
            "Editör ve taşınan paket animasyon izleri eşleşmiyor!\n"
            f"EDITOR:\n{ed_anim_lines}\nPLAYER:\n{pl_anim_lines}"
        )

    anim_by_key: dict[tuple[int, int], dict[str, str]] = {}
    for ln in pl_anim_lines:
        kv = dict(tok.split("=", 1) for tok in ln.split())
        anim_by_key[(int(kv["frame"]), int(kv["node"]))] = kv
    for fidx, cur, png_rel, atlas_ref in [
        (0, "0", "assets/png_a.png", "assets/atlas_hero.atlas.json#pose_a"),
        (12, "1", "assets/png_b.png", "assets/atlas_hero.atlas.json#pose_b"),
        (23, "0", "assets/png_a.png", "assets/atlas_hero.atlas.json#pose_a"),
    ]:
        h_row = anim_by_key[(fidx, 1)]
        b_row = anim_by_key[(fidx, 2)]
        if h_row["current"] != cur or h_row["finished"] != "0" or h_row["asset"] != png_rel:
            raise RuntimeError(f"PNG animasyon karesi hatalı (f={fidx}): {h_row}")
        if b_row["current"] != cur or b_row["finished"] != "0" or b_row["atlas"] != atlas_ref:
            raise RuntimeError(f"Atlas animasyon karesi hatalı (f={fidx}): {b_row}")

    for fidx, shot_path, h_col, b_col in [
        (0, pl_shot0, "red", "blue"),
        (12, pl_shot1, "green", "yellow"),
        (23, pl_shot2, "red", "blue"),
    ]:
        pw, ph, rgba = read_png_rgba(shot_path)
        hero_x = _parse_frame_x(pl_rule_frames[fidx])
        _check_color(sample_world_rgba(pw, ph, rgba, hero_x, 0.0), h_col, f"player-f{fidx}-hero")
        _check_color(sample_world_rgba(pw, ph, rgba, 0.5, 0.0), b_col, f"player-f{fidx}-beacon")
        _check_color(sample_world_rgba(pw, ph, rgba, 0.0, 2.5), "cyan", f"player-f{fidx}-prop")

    print(
        "DELIVERY_INTEGRATED_OK sizes=2 reopened=2 moved_unicode=1 "
        "parity_frames=24 anim_lines=48 audio_stream=1 audio_fires=1 "
        "score=10 pixels_ok=1 missing_guards=5 save_fail_guard=1"
    )
    return {
        "sizes": 2,
        "reopened": 2,
        "moved_unicode": True,
        "parity_frames": 24,
        "anim_lines": 48,
        "audio_stream": True,
        "audio_fires": 1,
        "score": 10,
        "pixels_ok": True,
        "missing_guards": len(missing_cases),
        "save_fail_guard": True,
    }


def main(argv: list[str] | None = None) -> int:
    p = _ErrorParser(description=__doc__)
    p.add_argument("build_dir")
    p.add_argument("--win-cross-dir", default=None)
    p.add_argument("--win-sdl-dll", default=None)
    p.add_argument("--shots-dir", default=None)
    p.add_argument("--json-out", default=None)
    p.add_argument("--repo-root", default=None)
    args = p.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    version_file = _validate_regular_file(repo_root / "VERSION", "VERSION", require_nonempty=True)
    version = version_file.read_text(encoding="utf-8", errors="strict").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    _validate_regular_file(repo_root / "third_party/README.md", "third_party/README.md")
    if os.path.lexists(repo_root / "LICENSE"):
        _validate_regular_file(repo_root / "LICENSE", "LICENSE")
    pack_apps_sh = _validate_regular_file(repo_root / "scripts/paketle-uygulamalar.sh", "paketle-uygulamalar.sh")
    scale_script = _validate_regular_file(repo_root / "scripts/studyo-olcek.py", "studyo-olcek.py")

    fixtures = _validate_existing_dir(repo_root / "tests/fixtures", "tests/fixtures")
    red_png = _validate_png_fixture(fixtures / "images/red.png", "red.png")
    green_png = _validate_png_fixture(fixtures / "images/green.png", "green.png")
    tone_wav = _validate_wav_fixture(fixtures / "audio/tone.wav", "tone.wav")

    build_dir = _validate_existing_dir(args.build_dir, "build_dir")
    build_bins: list[Path] = []
    for app in LINUX_APPS:
        build_bins.append(_validate_elf64_executable(build_dir / app, app))
    _validate_dir_tree_no_symlinks(build_dir / "editor-data", "editor-data", require_nonempty=True)

    if (args.win_cross_dir is None) != (args.win_sdl_dll is None):
        raise ValueError("--win-cross-dir ve --win-sdl-dll birlikte verilmelidir.")

    win_packager: Path | None = None
    win_cross_dir: Path | None = None
    win_sdl_dll: Path | None = None
    forbidden_files: set[Path] = {version_file, pack_apps_sh, scale_script, red_png, green_png, tone_wav, *build_bins}
    forbidden_dirs: set[Path] = {build_dir}
    if args.win_cross_dir is not None:
        win_packager = _validate_regular_file(
            repo_root / "scripts/paketle-windows-editor.py", "paketle-windows-editor.py"
        )
        win_cross_dir = _validate_existing_dir(args.win_cross_dir, "--win-cross-dir")
        win_ed = _validate_pe64_binary(win_cross_dir / "mathot-editor.exe", "mathot-editor.exe")
        win_pl = _validate_pe64_binary(win_cross_dir / "mathot-player.exe", "mathot-player.exe")
        win_sdl_dll = _validate_pe64_binary(args.win_sdl_dll, "--win-sdl-dll")
        if len({win_ed, win_pl, win_sdl_dll}) != 3:
            raise ValueError("Windows girdi dosyaları birbiriyle çakışamaz.")
        forbidden_files.update({win_packager, win_ed, win_pl, win_sdl_dll})
        forbidden_dirs.add(win_cross_dir)

    shots_plan: tuple[Path, Path] | None = None
    if args.shots_dir is not None:
        shots_plan = _validate_shots_dir(args.shots_dir, repo_root, forbidden_dirs)

    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out,
            "--json-out",
            repo_root,
            forbidden_files,
            shots_plan[1] if shots_plan is not None else None,
        )

    run_env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        dist = root / "dist"
        clean = root / "temiz-kurulum"
        clean.mkdir()
        stage_shots = root / "staged_shots"
        stage_shots.mkdir()

        incomplete = root / "eksik"
        incomplete.mkdir()
        for name in ("mathot-editor", "mathot-cube3d", "mathot-arcade", "editor-data"):
            (incomplete / name).symlink_to(build_dir / name)
        for case in ("eksik", "çalıştırılamaz"):
            if case == "çalıştırılamaz":
                (incomplete / "mathot-player").touch(mode=0o644)
            failed = subprocess.run(
                ["bash", str(pack_apps_sh), str(incomplete), str(dist)],
                capture_output=True, text=True, timeout=60, check=False,
            )
            if not failed.returncode or "mathot-player" not in failed.stderr or any(dist.glob("*.tar.gz")):
                raise RuntimeError(f"Oynatıcı {case} iken paketleme denetimi başarısız")

        pkg_run = subprocess.run(
            ["bash", str(pack_apps_sh), str(build_dir), str(dist)],
            capture_output=True, text=True, timeout=60, check=False,
        )
        if pkg_run.returncode != 0:
            raise RuntimeError(
                f"Linux editör paketleme başarısız (rc={pkg_run.returncode}):\n"
                f"{pkg_run.stdout}\n{pkg_run.stderr}"
            )
        app_prefix = f"mathot-{version}-Apps-Linux-x86_64"
        archive = dist / f"{app_prefix}.tar.gz"
        archive_sha = dist / f"{app_prefix}.tar.gz.sha256"
        linux_sha256 = _verify_sha256_sidecar(archive, archive_sha)
        app_dir = _extract_and_validate_linux_tar(
            archive,
            clean,
            app_prefix,
            required_execs=("editor.sh", *LINUX_APPS),
        )

        for rel in ("editor.sh", "VERSION.txt", "LICENSES/third_party.md", "README.txt", *LINUX_APPS):
            _validate_regular_file(app_dir / rel, rel, require_nonempty=True)
        _validate_dir_tree_no_symlinks(app_dir / "editor-data", "app editor-data", require_nonempty=True)
        ver_lines = (app_dir / "VERSION.txt").read_text(encoding="utf-8", errors="strict").splitlines()
        for expected_line in ("app=mathot-editor", f"mathot={version}", "target=linux-x86_64"):
            if expected_line not in ver_lines:
                raise RuntimeError(f"Linux VERSION.txt beklenen satırı içermiyor: {expected_line}")
        for forbidden in ("include", "libmathot.a", "CTestTestfile.cmake"):
            if os.path.lexists(app_dir / forbidden):
                raise RuntimeError(f"SDK/test dosyası editör arşivine sızmış: {forbidden}")

        for name in LINUX_APPS:
            binary = _validate_elf64_executable(app_dir / name, name)
            if name in ("mathot-editor", "mathot-player"):
                ldd = subprocess.run(
                    ["ldd", str(binary)],
                    capture_output=True, text=True, check=False, timeout=30,
                    env={**os.environ, "LC_ALL": "C"},
                )
                if ldd.returncode != 0 or "not found" in ldd.stdout:
                    raise RuntimeError(f"{name} için eksik dinamik bağımlılık:\n{ldd.stdout}\n{ldd.stderr}")

        probe = root / "Başlatıcı"
        probe.mkdir()
        shutil.copy2(app_dir / "editor.sh", probe)
        probe_bin = probe / "mathot-editor"
        probe_bin.write_text("#!/bin/sh\npwd\nprintf '%s\\n' \"$@\"\n", encoding="utf-8")
        probe_bin.chmod(0o755)
        relative = Path("İlk Proje")
        scene = relative / "project.mtproj"
        for params, expected_args in [
            (["--new-project", relative, "Oyun Adı"], ["--new-project", clean / relative, "Oyun Adı"]),
            ([scene], [clean / scene]),
            (["--project", scene], ["--project", clean / scene]),
            ([clean / scene], [clean / scene]),
            (["--compact"], ["--compact"]),
        ]:
            output = subprocess.check_output(
                [str(probe / "editor.sh"), *map(str, params)], cwd=clean, text=True, timeout=30
            )
            if output.splitlines() != [str(probe), *map(str, expected_args)]:
                raise RuntimeError(f"Başlatıcı yolu veya argümanları değişti: {output}")

        def check_run(command: list[str], *required: str, count: int = 60) -> list[str]:
            result = subprocess.run(
                command, cwd=clean, env=run_env,
                capture_output=True, text=True, timeout=30, check=False,
            )
            lines = result.stdout.splitlines()
            frames = [line for line in lines if line.startswith("project_frame=")]
            if (
                result.returncode
                or len(frames) != count
                or any(line not in lines for line in required)
            ):
                raise RuntimeError(f"{command} başarısız\n{result.stdout}\n{result.stderr}")
            return frames

        editor = app_dir / "editor.sh"
        nocode_cases: list[dict[str, object]] = []
        for speed, flags, score, expected in [
            (4, [], 10, "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"),
            (1, ["--slow"], 0, "max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1"),
        ]:
            proj = root / f"Temiz Kurulum Ornek {speed}"
            built = check_run(
                [str(editor), "--test-nocode-build", str(proj), str(red_png), str(green_png), str(tone_wav), *flags],
                f"nocode_build {expected}",
            )
            for index, line in enumerate(built, start=1):
                if not line.startswith(f"project_frame={index} "):
                    raise RuntimeError(f"Kurulumda adım sırası hatalı {index}")
            for total, edit, play in [
                (60, "--test-nocode-play", "--test-right"),
                (40, "--test-nocode-paced", "--test-right-paced"),
            ]:
                reopened = check_run(
                    [str(editor), edit, str(proj), *flags], f"nocode_play {expected}", count=total,
                )
                player = check_run(
                    [str(app_dir / "mathot-player"), "--project", str(proj), "--smoke-frames", str(total), play],
                    f"nocode_player {expected}",
                    f"PLAYER_PROJECT_OK nodes=2 rules=4 frames={total} score={score}",
                    count=total,
                )
                for index, (a, b) in enumerate(zip(reopened, player)):
                    tick = index + 1 if total == 60 else 6 * (index // 4) + (0, 3, 5, 6)[index % 4]
                    if (
                        a != b
                        or not a.startswith(f"project_frame={tick} ")
                        or (tick and a != built[tick - 1])
                    ):
                        raise RuntimeError(
                            f"{speed} birim/sn, kare {index + 1}, adım {tick} farklı\n{a}\n{b}"
                        )
                print(f"nocode_player speed={speed} frames={total} {expected}")
                nocode_cases.append({"speed": speed, "frames": total, "score": score})

        integrated = run_integrated_delivery(editor, root, clean, run_env, stage_shots)

        scale_env = dict(run_env)
        scale_env.pop("SDL_VIDEODRIVER", None)
        scale_env.pop("SDL_VIDEO_DRIVER", None)
        scale_run = subprocess.run(
            [sys.executable, str(scale_script), str(app_dir / "mathot-editor")],
            cwd=app_dir, env=scale_env, capture_output=True, text=True, timeout=60, check=False,
        )
        if scale_run.returncode != 0:
            raise RuntimeError(
                f"İki ekran ölçeği kontrolü başarısız:\n{scale_run.stdout}\n{scale_run.stderr}"
            )

        win_msg = ""
        windows_archive_name: str | None = None
        windows_sha256: str | None = None
        if win_packager is not None and win_cross_dir is not None and win_sdl_dll is not None:
            win_run = subprocess.run(
                [
                    sys.executable, str(win_packager),
                    "--cross-dir", str(win_cross_dir),
                    "--sdl-dll", str(win_sdl_dll),
                    "--out", str(dist),
                    "--root", str(repo_root),
                ],
                capture_output=True, text=True, timeout=60, check=False,
            )
            if win_run.returncode != 0:
                raise RuntimeError(
                    f"Windows editör paketleme başarısız (rc={win_run.returncode}):\n"
                    f"{win_run.stdout}\n{win_run.stderr}"
                )
            win_prefix = f"mathot-{version}-Apps-Windows-x86_64"
            wzip = dist / f"{win_prefix}.zip"
            wsha = dist / f"{win_prefix}.zip.sha256"
            windows_sha256 = _verify_sha256_sidecar(wzip, wsha)
            _validate_windows_apps_zip(wzip, win_prefix, version)
            windows_archive_name = wzip.name
            win_msg = f" win_app={wzip.name}"

        for name in SHOT_NAMES:
            read_png_rgba(stage_shots / name)

        shots_rollback = None
        committed_shots: list[str] = []
        if shots_plan is not None:
            committed_shots, shots_rollback = _commit_staged_shots(shots_plan[0], stage_shots)

        summary: dict[str, object] = {
            "version": version,
            "linux_app": archive.name,
            "linux_sha256": linux_sha256,
            "windows_app": windows_archive_name,
            "windows_sha256": windows_sha256,
            "nocode_cases": nocode_cases,
            "integrated": integrated,
            "two_scales": True,
            "shots": committed_shots,
        }
        try:
            if json_out_plan is not None:
                _write_json_atomic(json_out_plan[0], summary)
        except Exception:
            if shots_rollback is not None:
                shots_rollback()
            raise

    if shots_plan is not None:
        print(f"DELIVERY_SHOTS_OK count={len(committed_shots)} shots={','.join(committed_shots)}")
    print(
        f"delivery_ok linux_app={archive.name} nocode=matched integrated=ok "
        f"two_scales=ok{win_msg}"
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
