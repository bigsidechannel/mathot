"""#104/#105: Proje içinde çoklu sahne oluşturma, korumalı geçiş ve kural sahne geçişi."""
import argparse
import errno
import hashlib
import json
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
import zipfile
import zlib

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
SHA256_HEX_RE = re.compile(r"^[0-9a-f]{64}$")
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
    return body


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


def _extract_and_validate_windows_zip(win_zip: Path, clean: Path, pkg_prefix: str) -> Path:
    _validate_regular_file(win_zip, win_zip.name, require_nonempty=True)
    clean_resolved = clean.resolve(strict=True)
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
            norm = _validate_archive_member_path(zi.filename, pkg_prefix, allow_root=True)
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
        pref = f"{pkg_prefix}/"
        for req in ("oyna.bat", "mathot-player.exe", "SDL3.dll", "VERSION.txt", "LICENSES/third_party.md"):
            if pref + req not in file_names:
                raise RuntimeError(f"Windows arşivinde eksik öğe: {req}")
        if not any(name.startswith(pref + "editor-data/") for name in file_names):
            raise RuntimeError("Windows arşivinde editor-data dosyası yok.")
        _validate_pe64_bytes(zf.read(pref + "mathot-player.exe"), "Windows mathot-player.exe")
        _validate_pe64_bytes(zf.read(pref + "SDL3.dll"), "Windows SDL3.dll")
        for zi in infos:
            norm = _validate_archive_member_path(zi.filename, pkg_prefix, allow_root=True)
            dest = (clean_resolved / norm).resolve(strict=False)
            if not dest.is_relative_to(clean_resolved):
                raise RuntimeError(f"Arşiv çıkarma hedefi sınır dışında: {norm}")
            if zi.is_dir():
                dest.mkdir(parents=True, exist_ok=True)
            else:
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(zf.read(zi.filename))
    return clean_resolved / pkg_prefix


def _snapshot(folder: Path) -> dict[Path, tuple[str, bytes]]:
    state: dict[Path, tuple[str, bytes]] = {}
    for dirpath, dirnames, filenames in os.walk(folder, topdown=True, followlinks=False):
        parent = Path(dirpath)
        for dname in sorted(dirnames):
            dp = parent / dname
            st = os.lstat(dp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
                raise RuntimeError(f"Anlık görüntüde yasak klasör veya bağlantı: {dp}")
            state[dp.relative_to(folder)] = ("DIR", b"")
        for fname in sorted(filenames):
            fp = parent / fname
            st = os.lstat(fp)
            if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
                raise RuntimeError(f"Anlık görüntüde yasak dosya veya bağlantı: {fp}")
            state[fp.relative_to(folder)] = ("FILE", fp.read_bytes())
    return state


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("editor")
    parser.add_argument("--json-out", default=None)
    parser.add_argument("--repo-root", default=None)
    args = parser.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    version_file = _validate_regular_file(repo_root / "VERSION", "VERSION", require_nonempty=True)
    version = version_file.read_text(encoding="utf-8", errors="strict").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    packager = _validate_regular_file(repo_root / "scripts/oyun-paketle.py", "oyun-paketle.py")
    _validate_regular_file(repo_root / "third_party/README.md", "third_party/README.md")

    if os.name == "nt":
        editor = _validate_pe64_binary(args.editor, "editor")
        player = _validate_pe64_binary(editor.with_name("mathot-player" + editor.suffix), "mathot-player")
        win_sdl = _validate_pe64_binary(editor.parent / "SDL3.dll", "SDL3.dll")
    else:
        editor = _validate_executable(args.editor, "editor")
        player = _validate_executable(editor.with_name("mathot-player" + editor.suffix), "mathot-player")
        win_sdl = None
    if editor == player:
        raise ValueError("editor ve mathot-player aynı dosya olamaz.")

    editor_data = _validate_dir_tree_no_symlinks(editor.parent / "editor-data", "editor-data", require_nonempty=True)

    forbidden_files: set[Path] = {editor, player, packager, version_file}
    if win_sdl is not None:
        forbidden_files.add(win_sdl)
    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, forbidden_files)

    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "IkiSahne"
        r1 = subprocess.run(
            [str(editor), "--test-multi-scene", str(proj)],
            env=env, capture_output=True, text=True, timeout=30, check=False,
        )
        if r1.returncode or "multi_scene_ok scenes=2 s1_nodes=1 s2_nodes=2 switch=scene2" not in r1.stdout:
            raise RuntimeError(r1.stdout + r1.stderr)
        _validate_checksummed_file(proj / "project.mtproj", "mathot-project-v1")
        _validate_checksummed_file(proj / "scenes/main.mtscene", "mathot-scene-v1")
        _validate_checksummed_file(proj / "scenes/main.mtscene.rules", "mathot-rules-v1")
        _validate_checksummed_file(proj / "scenes/scene2.mtscene", "mathot-scene-v1")

        r2 = subprocess.run(
            [str(editor), "--test-multi-scene-reopen", str(proj / "project.mtproj")],
            env=env, capture_output=True, text=True, timeout=30, check=False,
        )
        if r2.returncode or "multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2" not in r2.stdout:
            raise RuntimeError(r2.stdout + r2.stderr)
        r3 = subprocess.run(
            [str(player), "--project", str(proj), "--smoke-frames", "20"],
            env=env, capture_output=True, text=True, timeout=30, check=False,
        )
        if r3.returncode:
            raise RuntimeError(r3.stdout + r3.stderr)
        if "PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0" not in r3.stdout:
            raise RuntimeError(r3.stdout + r3.stderr)
        if "PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2" not in r3.stdout:
            raise RuntimeError(r3.stdout + r3.stderr)
        print(r1.stdout.strip() + " | " + r2.stdout.strip() + " | player_switch_ok")

        def attempt_delete(copy: Path, expected: bool, status: str = "") -> None:
            before = _snapshot(copy)
            result = subprocess.run(
                [str(editor), "--test-multi-scene-reopen", str(copy / "project.mtproj")],
                env={**env, "MATHOT_TEST_SCENE_DELETE": str(copy)},
                capture_output=True, text=True, timeout=30, check=False,
            )
            after = _snapshot(copy)
            if (
                result.returncode
                or f"scene_delete_ok deleted={int(expected)}" not in result.stdout
                or status not in result.stdout
            ):
                raise RuntimeError(
                    f"{copy.name}: {result.stdout} {result.stderr} lost={before.keys() - after.keys()}"
                )
            if not expected and before != after:
                raise RuntimeError(f"{copy.name}: başarısız silmede proje değişti")
            if expected:
                kept = {
                    p: data
                    for p, data in before.items()
                    if not p.name.startswith("main.mtscene") or p.name.endswith(".bak")
                }
                kept[Path("project.mtproj")] = after[Path("project.mtproj")]
                if (
                    after != kept
                    or b"main_scene=scenes/scene2.mtscene" not in after[Path("project.mtproj")][1]
                ):
                    raise RuntimeError("Silme sonrası dosyalar veya başlangıç sahnesi yanlış")
                _validate_checksummed_file(copy / "project.mtproj", "mathot-project-v1")
                check = subprocess.run(
                    [str(player), "--project", str(copy), "--smoke-frames", "5"],
                    env=env, capture_output=True, text=True, timeout=30, check=False,
                )
                if check.returncode or "PLAYER_PROJECT_OK nodes=2" not in check.stdout:
                    raise RuntimeError(check.stdout + check.stderr)

        (proj / "scenes/scene2.mtscene.autosave").write_bytes((proj / "scenes/scene2.mtscene").read_bytes())
        dist, clean = root / "dist", root / "temiz"
        clean.mkdir()
        target = "windows" if os.name == "nt" else "linux"
        pkg_cmd = [
            sys.executable, str(packager), "--target", target,
            "--project", str(proj), "--player", str(player), "--editor-data", str(editor_data),
            "--out", str(dist), "--name", "iki",
        ]
        if win_sdl is not None:
            pkg_cmd += ["--sdl-dll", str(win_sdl)]
        pkg_res = subprocess.run(pkg_cmd, capture_output=True, text=True, timeout=60, check=False)
        if pkg_res.returncode != 0:
            raise RuntimeError(f"Çoklu sahne paketleme başarısız: {pkg_res.stdout} {pkg_res.stderr}")

        pkg_prefix = f"iki-{version}-{target}-x86_64"
        if target == "linux":
            archive = dist / f"{pkg_prefix}.tar.gz"
            archive_sha = _verify_sha256_sidecar(archive, dist / f"{pkg_prefix}.tar.gz.sha256")
            pkg = _extract_and_validate_linux_tar(archive, clean, pkg_prefix)
            launcher = pkg / "oyna.sh"
        else:
            archive = dist / f"{pkg_prefix}.zip"
            archive_sha = _verify_sha256_sidecar(archive, dist / f"{pkg_prefix}.zip.sha256")
            pkg = _extract_and_validate_windows_zip(archive, clean, pkg_prefix)
            launcher = pkg / "oyna.bat"

        ver_lines = (pkg / "VERSION.txt").read_text(encoding="utf-8", errors="strict").splitlines()
        for expected_line in ("game=iki", f"mathot={version}", f"target={target}"):
            if expected_line not in ver_lines:
                raise RuntimeError(f"VERSION.txt beklenen satırı içermiyor: {expected_line}")
        _validate_regular_file(pkg / "LICENSES/third_party.md", "LICENSES/third_party.md", require_nonempty=True)
        _validate_dir_tree_no_symlinks(pkg / "editor-data", "pkg editor-data", require_nonempty=True)

        scenes = {p.name for p in (pkg / "project/scenes").iterdir()}
        if {"main.mtscene", "scene2.mtscene"} - scenes or any(n.endswith((".selection", ".autosave")) for n in scenes):
            raise RuntimeError(f"Paket sahneleri yanlış: {sorted(scenes)}")
        if not (proj / "scenes/scene2.mtscene.autosave").is_file():
            raise RuntimeError("Kaynak autosave dosyası korunmadı.")
        play = subprocess.run(
            [str(launcher), "--smoke-frames", "60"],
            cwd=clean, env=env, capture_output=True, text=True, timeout=30, check=False,
        )
        if play.returncode or "PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene" not in play.stdout:
            raise RuntimeError(play.stdout + play.stderr)
        print("packaged_two_scene_ok")

        def write_targets(path: Path, *targets: bytes) -> None:
            template = (proj / "scenes/main.mtscene.rules").read_bytes().split(b"\n", 2)[2]
            body = b"".join(template.replace(b"scenes/scene2.mtscene", tgt) for tgt in targets)
            checksum = _fnv1a64(body)
            path.write_bytes(f"mathot-rules-v1\nchecksum={checksum:016x}\n".encode() + body)

        delete_cases: list[str] = []
        for case, tgt in (
            ("link", b"scenes/main.mtscene"),
            ("filename", b"main.mtscene"),
            ("short", b"main"),
            ("relative", b"./scenes/./main.mtscene"),
        ):
            copy = shutil.copytree(proj, root / case)
            rules = copy / "scenes/scene2.mtscene.rules"
            write_targets(rules, tgt)
            attempt_delete(copy, False, "Delete blocked: change rule #1 in scene2.mtscene")
            if case == "link":
                play = subprocess.run(
                    [str(player), "--project", str(copy), "--smoke-frames", "30"],
                    env=env, capture_output=True, text=True, timeout=30, check=False,
                )
                match = re.search(r"PLAYER_SCENE_SWITCH target=\S+ count=(\d+)", play.stdout)
                if play.returncode or not match or int(match.group(1)) < 2:
                    raise RuntimeError(play.stdout + play.stderr)
                write_targets(rules, b"restart")
                attempt_delete(copy, True)
            print(f"scene_delete_{case}_ok")
            delete_cases.append(case)

        copy = shutil.copytree(proj, root / "third")
        shutil.copyfile(copy / "scenes/scene2.mtscene", copy / "scenes/scene3.mtscene")
        rules = copy / "scenes/scene3.mtscene.rules"
        write_targets(rules, b"scenes/scene2.mtscene", b"main")
        attempt_delete(copy, False, "Delete blocked: change rule #2 in scene3.mtscene")
        rules.write_bytes(b"corrupt")
        attempt_delete(copy, False, "Delete blocked: check rules in scene3.mtscene")
        write_targets(rules, *([b"restart"] * 32), b"main")
        attempt_delete(copy, False, "Delete blocked: check rules in scene3.mtscene")
        rules.unlink()
        rules.mkdir()
        attempt_delete(copy, False, "Delete blocked: check rules in scene3.mtscene")
        rules.rmdir()
        write_targets(rules, b"scenes/scene2.mtscene")
        attempt_delete(copy, True)
        print("scene_delete_third_ok")
        delete_cases.append("third")

        for case in ("scene", "layers", "sidecar", "manifest", "tmp", "success"):
            copy = shutil.copytree(proj, root / case)
            scenes_dir = copy / "scenes"
            if case == "scene":
                (scenes_dir / "scene2.mtscene").write_bytes(b"corrupt")
            elif case == "layers":
                (scenes_dir / "scene2.mtscene.layers").write_bytes(b"corrupt")
            elif case == "sidecar":
                (scenes_dir / "main.mtscene.nav").mkdir()
            elif case == "manifest":
                (copy / "project.mtproj.tmp").mkdir()
            elif case == "tmp":
                (copy / "project.mtproj.tmp").write_bytes(b"keep")
            (scenes_dir / "main.mtscene.bak").write_bytes(b"keep")
            attempt_delete(copy, case == "success")
            print(f"scene_delete_{case}_ok")
            delete_cases.append(case)

        for number in range(3, 66):
            (proj / "scenes" / f"scene{number}.mtscene").write_bytes(
                (proj / "scenes" / "main.mtscene").read_bytes()
            )
        growth = subprocess.run(
            [str(editor), "--test-multi-scene-reopen", str(proj / "project.mtproj")],
            env={**env, "MATHOT_TEST_MANY_SCENES": "1"},
            capture_output=True, text=True, timeout=30, check=False,
        )
        if growth.returncode or "multi_scene_growth_ok scenes=66" not in growth.stdout:
            raise RuntimeError(growth.stdout + growth.stderr)
        print(growth.stdout.strip())

        summary = {
            "version": version,
            "target": target,
            "archive": archive.name,
            "archive_sha256": archive_sha,
            "packaged_two_scene": True,
            "delete_cases": delete_cases,
            "growth_scenes": 66,
        }
        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], summary)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
