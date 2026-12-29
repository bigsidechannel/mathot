"""#146 nesneye bağlı sprite animasyon kabul testi.

Kapsam:
- Gerçek editör UI ile iki farklı PNG kare (+PNG, Bağla, PNG>), süre, Tek/Döngü
- Normal (1360x824) ve kompakt (960x660) pencerede önce/sonra ekran görüntüsü
- Ayrı süreçte yeniden açma ve .anim v2 içerik doğrulaması
- Paketlenmiş ve boşluk/Unicode içeren dizine taşınmış player ile ortak sabit
  adımda durum izi ve görüntü eşliği/kare değişimi
- Eksik PNG tanısı, boş klip, restart, sahne geçişi ve düzenleme izolasyonu
- Atomik kayıt koruması, eski v1 yükleme ve bozuk v2 reddi
- Girdi/yürütülebilir/ELF64/PE64/PNG/FNV-1a doğrulaması, aygıt/FIFO/sembolik
  bağlantı reddi ve önceki çıktıyı koruyan fsync destekli atomik
  --shots-dir/--json-out üretimi
"""
import argparse
import errno
import json
import os
from pathlib import Path
import re
import shutil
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
SHOT_CLEAN_EXTS = (".png", ".trace")
SPRITE_SHOT_NAMES = (
    "sprite-anim-normal-before.png",
    "sprite-anim-normal-after.png",
    "sprite-anim-compact-before.png",
    "sprite-anim-compact-after.png",
    "sprite-anim-once-before.png",
    "sprite-anim-once-after.png",
    "parity-loop-editor.trace",
    "parity-loop-player.trace",
    "parity-loop-editor-frame0.png",
    "parity-loop-editor-frame12.png",
    "parity-loop-player-frame0.png",
    "parity-loop-player-frame12.png",
    "parity-once-editor.trace",
    "parity-once-player.trace",
    "parity-once-editor-frame0.png",
    "parity-once-editor-frame12.png",
    "parity-once-player-frame0.png",
    "parity-once-player-frame12.png",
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


def _validate_studio_binary(raw: Path | str, label: str) -> Path:
    resolved = _validate_regular_file(raw, label, require_nonempty=True)
    if os.name == "nt":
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
    if not os.access(resolved, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {raw}")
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


def _validate_anim_v2_file(path: Path, required_lines: tuple[str, ...]) -> str:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk animasyon dosyası (NUL baytı): {resolved}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Animasyon dosyası geçersiz UTF-8: {resolved}") from exc
    lines = text.splitlines()
    if not lines or lines[0] != "mathot-anim-v2":
        raise RuntimeError(f"Animasyon dosyası mathot-anim-v2 başlığı içermiyor: {resolved}")
    for req in required_lines:
        if req not in lines:
            raise RuntimeError(f"Animasyon dosyası beklenen satırı içermiyor ({req}): {resolved}")
    return text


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


def _read_png_validated(path: Path, label: str) -> tuple[int, int, tuple[int, int, int, int], bytes]:
    resolved = _validate_regular_file(path, label, require_nonempty=True)
    data = resolved.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG imzası ({label}): {resolved}")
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
    target_y = height // 2
    prev = bytearray(stride)
    cur = bytearray(stride)
    center = (0, 0, 0, 0)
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
            raise RuntimeError(f"Bilinmeyen PNG filtresi ({flt}, {label}): {resolved}")
        if y == target_y:
            cx = (width // 2) * bpp
            r, g, b = cur[cx], cur[cx + 1], cur[cx + 2]
            a = cur[cx + 3] if bpp == 4 else 255
            center = (r, g, b, a)
        prev, cur = cur, prev
    return width, height, center, data


def _assert_center_color_rgba(
    rgba: tuple[int, int, int, int], expect: str, label: str, path: Path
) -> tuple[int, int, int, int]:
    r, g, b, a = rgba
    ok = (
        (a > 0 and r > g and r > b and r > 120)
        if expect == "red"
        else (a > 0 and g > r and g > b and g > 120)
    )
    if not ok:
        raise RuntimeError(
            f"Merkez piksel rengi beklenenle uyuşmuyor ({label}): "
            f"expect={expect} rgba=({r},{g},{b},{a}) file={path}"
        )
    return rgba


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
                        f"--shots-dir içindeki mevcut çıktı yolu normal dosya değil: {entry}"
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
        raise ValueError(f"{flag_name} --shots-dir içindeki çıktıyla çakışamaz: {resolved}")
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
                    f"--shots-dir içindeki mevcut çıktı yolu normal dosya değil: {entry}"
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


def verify_trace_semantics(trace_text: str, mode_name: str, mode_id: int) -> tuple[str, str]:
    rows: dict[int, dict[str, str]] = {}
    for line in trace_text.splitlines():
        if not line.strip():
            continue
        parts = line.split()
        fields: dict[str, str] = {}
        for part in parts:
            if "=" not in part:
                raise RuntimeError(f"Bozuk trace satırı ({mode_name}): {line!r}")
            k, v = part.split("=", 1)
            fields[k] = v
        for req_key in ("frame", "node", "current", "elapsed_ns", "finished", "asset"):
            if req_key not in fields:
                raise RuntimeError(f"Trace satırında eksik alan ({req_key}, {mode_name}): {line!r}")
        try:
            frame_idx = int(fields["frame"])
            int(fields["node"])
            elapsed_ns = int(fields["elapsed_ns"])
        except ValueError as exc:
            raise RuntimeError(f"Trace sayısal alanı geçersiz ({mode_name}): {line!r}") from exc
        if elapsed_ns < 0 or frame_idx in rows:
            raise RuntimeError(f"Trace kare dizini veya süre geçersiz ({mode_name}): {line!r}")
        rows[frame_idx] = fields
    if len(rows) != 24 or set(rows.keys()) != set(range(24)):
        raise RuntimeError(f"Trace 24 kare (0..23) içermiyor ({mode_name}): len={len(rows)}")
    f0, f12, f23 = rows[0], rows[12], rows[23]
    if f0["current"] != "0" or f0["finished"] != "0" or f0["asset"] != "assets/red.png":
        raise RuntimeError(f"frame=0 beklentisi hatalı ({mode_name}): {f0}")
    if f12["current"] != "1" or f12["finished"] != "0" or f12["asset"] != "assets/green.png":
        raise RuntimeError(f"frame=12 beklentisi hatalı ({mode_name}): {f12}")
    if mode_id == 1:
        if f23["current"] != "0" or f23["finished"] != "0" or f23["asset"] != "assets/red.png":
            raise RuntimeError(f"Döngü frame=23 başa sarmadı: {f23}")
    else:
        if f23["current"] != "1" or f23["finished"] != "1" or f23["asset"] != "assets/green.png":
            raise RuntimeError(f"Tek frame=23 son karede durmadı: {f23}")
    return f23["current"], f23["finished"]


def _resolve_fixtures_dir(raw: str | None, repo_resolved: Path) -> Path:
    if raw is not None:
        return _validate_existing_dir(raw, "--fixtures")
    for candidate in (
        Path.cwd() / "tests/fixtures/images",
        repo_resolved / "tests/fixtures/images",
        repo_resolved / "fixtures/images",
    ):
        if os.path.lexists(candidate):
            return _validate_existing_dir(candidate, "--fixtures")
    raise ValueError("Test PNG dosyalarını içeren fixtures/images dizini bulunamadı.")


def run_cmd(cmd: list[str], cwd: Path, label: str, env: dict[str, str] | None = None) -> str:
    proc = subprocess.run(
        cmd,
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=45,
        env=env,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"{label} başarısız (rc={proc.returncode}):\n"
            f"CMD: {' '.join(cmd)}\n{proc.stdout}{proc.stderr}"
        )
    return proc.stdout


def main() -> int:
    parser = _ErrorParser(description="#146 sprite animasyon kabul testi")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("player", help="mathot-player ikili yolu")
    parser.add_argument(
        "--fixtures",
        default=None,
        help="red.png ve green.png içeren dizin",
    )
    parser.add_argument(
        "--shots-dir",
        default="/tmp/mathot-146-sprite-anim-shots",
        help="Ekran görüntülerinin ve izlerin atomik yazılacağı dizin",
    )
    parser.add_argument("--json-out", default=None, help="Opsiyonel atomik JSON özet çıktısı")
    parser.add_argument("--repo-root", default=None, help="Opsiyonel depo kökü")
    args = parser.parse_args()

    repo_resolved, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "editor")
    player = _validate_studio_binary(args.player, "player")
    if editor == player:
        raise ValueError("editor ve player aynı dosya olamaz.")
    editor_data = _validate_dir_tree_no_symlinks(
        player.parent / "editor-data", "editor-data", require_nonempty=True
    )
    fixtures = _resolve_fixtures_dir(args.fixtures, repo_resolved)
    red_png = _validate_regular_file(fixtures / "red.png", "red.png", require_nonempty=True)
    green_png = _validate_regular_file(fixtures / "green.png", "green.png", require_nonempty=True)
    _, _, red_center, _ = _read_png_validated(red_png, "red.png")
    _, _, green_center, _ = _read_png_validated(green_png, "green.png")
    _assert_center_color_rgba(red_center, "red", "fixture-red", red_png)
    _assert_center_color_rgba(green_center, "green", "fixture-green", green_png)

    forbidden_dirs = {fixtures, editor_data, editor.parent, player.parent}
    shots_abs, shots_resolved = _validate_shots_dir(
        args.shots_dir, repo_resolved, forbidden_dirs, SHOT_CLEAN_EXTS
    )
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out,
            "--json-out",
            repo_resolved,
            {editor, player, red_png, green_png},
            shots_resolved,
            SHOT_CLEAN_EXTS,
        )

    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")
    env.setdefault("SDL_AUDIODRIVER", "dummy")

    ui_results: list[dict[str, object]] = []
    parity_results: list[dict[str, object]] = []

    with tempfile.TemporaryDirectory(prefix="mathot-146-") as tmp:
        root = Path(tmp)
        stage_shots = root / "_stage_shots"
        stage_shots.mkdir(parents=True, exist_ok=True)

        # 1. Normal/kompakt (Döngü) ve normal (Tek) pencerede UI akışı +
        # önce/sonra ekran görüntüsü + ayrı süreç reopen
        cases = (
            ("normal", "--test-sprite-anim-save", 1360, 824, 1),
            ("compact", "--test-sprite-anim-save-compact", 960, 660, 1),
            ("once", "--test-sprite-anim-save", 1360, 824, 0),
        )
        normal_proj = root / "proj-normal"
        once_proj = root / "proj-once"
        for label, flag, expected_w, expected_h, mode_id in cases:
            proj = root / f"proj-{label}"
            case_env = dict(env)
            if mode_id == 0:
                case_env["MATHOT_TEST_SPRITE_ANIM_MODE"] = "once"
            before_png = stage_shots / f"sprite-anim-{label}-before.png"
            after_png = stage_shots / f"sprite-anim-{label}-after.png"
            out = run_cmd(
                [str(editor), flag, str(proj), str(red_png), str(green_png), str(before_png), str(after_png)],
                root,
                f"sprite_anim_save({label})",
                case_env,
            )
            lines = out.splitlines()
            bounds_lines = [ln for ln in lines if ln.startswith("sprite_anim_ui_bounds ")]
            save_lines = [ln for ln in lines if ln.startswith("sprite_anim_save_ok ")]
            if not bounds_lines or not save_lines:
                raise RuntimeError(f"Beklenen UI/kayıt kanıt satırı eksik ({label}):\n{out}")
            if f"mode={mode_id} " not in save_lines[-1]:
                raise RuntimeError(f"Beklenen mode={mode_id} kayıt kanıtı eksik ({label}): {save_lines[-1]}")
            print(bounds_lines[-1])
            print(save_lines[-1])

            _validate_checksummed_file(proj / "project.mtproj", "mathot-project-v1")
            _validate_checksummed_file(proj / "scenes/main.mtscene", "mathot-scene-v1")
            rules_path = proj / "scenes/main.mtscene.rules"
            if os.path.lexists(rules_path):
                _validate_checksummed_file(rules_path, "mathot-rules-v1")
            _validate_anim_v2_file(
                proj / "scenes/main.mtscene.anim",
                (
                    "clips=1",
                    f"clip|1|{mode_id}|2",
                    "cframe|0|150000000|png|assets/red.png",
                    "cframe|1|200000000|png|assets/green.png",
                ),
            )

            bw, bh, _, bdata = _read_png_validated(before_png, before_png.name)
            aw, ah, _, adata = _read_png_validated(after_png, after_png.name)
            if (bw, bh) != (aw, ah):
                raise RuntimeError(f"PNG boyutları uyuşmuyor ({label}): {bw}x{bh} != {aw}x{ah}")
            if bw < expected_w or bh < expected_h:
                raise RuntimeError(f"PNG boyutu pencereden küçük ({label}): {bw}x{bh}")
            if bdata == adata:
                raise RuntimeError(f"Önce/sonra ekran görüntüsü aynı ({label})")

            reopen_out = run_cmd(
                [str(editor), "--test-sprite-anim-reopen", str(proj / "project.mtproj")],
                root,
                f"sprite_anim_reopen({label})",
                case_env,
            )
            expected_reopen = (
                f"sprite_anim_reopen_ok clips=1 frames=2 mode={mode_id} ms=150,200 "
                "src=assets/red.png,assets/green.png"
            )
            if expected_reopen not in reopen_out.splitlines():
                raise RuntimeError(f"Beklenen reopen kanıtı eksik ({label}):\n{reopen_out}")
            print(f"sprite_anim_shot_ok mode={label} mode_id={mode_id} png={bw}x{bh}")
            ui_results.append({"case": label, "mode_id": mode_id, "width": bw, "height": bh})

        # 2. Sahne geçişi ve restart sıfırlama
        switch_proj = root / "proj-switch"
        sw_out = run_cmd(
            [str(editor), "--test-sprite-anim-switch", str(switch_proj), str(red_png), str(green_png)],
            root,
            "sprite_anim_switch",
            env,
        )
        if "sprite_anim_switch_ok restart=1 switch_s2=1 restore_s1=1" not in sw_out.splitlines():
            raise RuntimeError(f"Sahne geçişi/restart kanıtı eksik:\n{sw_out}")
        _validate_checksummed_file(switch_proj / "project.mtproj", "mathot-project-v1")
        _validate_checksummed_file(switch_proj / "scenes/main.mtscene", "mathot-scene-v1")
        _validate_checksummed_file(switch_proj / "scenes/scene2.mtscene", "mathot-scene-v1")
        _validate_anim_v2_file(
            switch_proj / "scenes/main.mtscene.anim",
            (
                "clips=1",
                "clip|1|1|2",
                "cframe|0|100000000|png|assets/red.png",
                "cframe|1|100000000|png|assets/green.png",
            ),
        )
        _validate_anim_v2_file(
            switch_proj / "scenes/scene2.mtscene.anim",
            (
                "clips=1",
                "clip|10|0|2",
                "cframe|0|100000000|png|assets/green.png",
                "cframe|1|100000000|png|assets/red.png",
            ),
        )
        print("sprite_anim_switch_ok restart=1 switch_s2=1 restore_s1=1")

        # 3. Eski v1 yükleme, bozuk v2 reddi ve atomik kayıt
        format_work = root / "format-work"
        format_work.mkdir(parents=True, exist_ok=True)
        fmt_out = run_cmd(
            [str(editor), "--test-sprite-anim-format", str(format_work)],
            root,
            "sprite_anim_format",
            env,
        )
        fmt_lines = [ln for ln in fmt_out.splitlines() if ln.startswith("sprite_anim_format_ok ")]
        if not fmt_lines:
            raise RuntimeError(f"Biçim/atomik kayıt kanıtı eksik:\n{fmt_out}")
        print(fmt_lines[-1])

        # 4. Eksik PNG karesi tanısı (normal projenin kopyasında green.png silinir)
        miss_proj = root / "proj-missing"
        shutil.copytree(normal_proj, miss_proj)
        (miss_proj / "assets" / "green.png").unlink()
        miss_out = run_cmd(
            [str(editor), "--test-sprite-anim-missing", str(miss_proj / "project.mtproj")],
            root,
            "sprite_anim_missing",
            env,
        )
        if "sprite_anim_missing_ok diag=1 status=1" not in miss_out.splitlines():
            raise RuntimeError(f"Eksik PNG kanıtı eksik:\n{miss_out}")
        print("sprite_anim_missing_ok diag=1 status=1")

        # 5. Boş klip testi (UI'dan tüm kareleri sil, kaydet, oynat, yeniden aç)
        empty_proj = root / "proj-empty"
        shutil.copytree(normal_proj, empty_proj)
        empty_out = run_cmd(
            [str(editor), "--test-sprite-anim-empty", str(empty_proj / "project.mtproj")],
            root,
            "sprite_anim_empty",
            env,
        )
        empty_lines = [ln for ln in empty_out.splitlines() if ln.startswith("sprite_anim_empty_ok ")]
        if not empty_lines:
            raise RuntimeError(f"Boş klip kanıtı eksik:\n{empty_out}")
        _validate_checksummed_file(empty_proj / "scenes/main.mtscene", "mathot-scene-v1")
        _validate_anim_v2_file(empty_proj / "scenes/main.mtscene.anim", ("clips=1", "clip|1|1|0"))
        print(empty_lines[-1])

        # 6. Döngü (mode=1) ve Tek (mode=0) için ayrı taşınmış paket parity testi
        parity_traces: dict[str, str] = {}
        for mode_name, src_proj, mode_id in (
            ("loop", normal_proj, 1),
            ("once", once_proj, 0),
        ):
            moved_pkg = root / "Temiz Sistem" / f"Taşınmış Oyun Paketi-{mode_name}"
            moved_pkg.mkdir(parents=True, exist_ok=True)
            moved_player = moved_pkg / player.name
            shutil.copy2(player, moved_player)
            shutil.copytree(editor_data, moved_pkg / "editor-data")
            moved_proj = moved_pkg / "game"
            shutil.copytree(src_proj, moved_proj)

            ed_trace = stage_shots / f"parity-{mode_name}-editor.trace"
            pl_trace = stage_shots / f"parity-{mode_name}-player.trace"
            ed_shot0 = stage_shots / f"parity-{mode_name}-editor-frame0.png"
            ed_shot1 = stage_shots / f"parity-{mode_name}-editor-frame12.png"
            pl_shot0 = stage_shots / f"parity-{mode_name}-player-frame0.png"
            pl_shot1 = stage_shots / f"parity-{mode_name}-player-frame12.png"

            ed_out = run_cmd(
                [
                    str(editor),
                    "--test-sprite-anim-parity",
                    str(src_proj / "project.mtproj"),
                    str(ed_trace),
                    str(ed_shot0),
                    str(ed_shot1),
                ],
                root,
                f"sprite_anim_parity_editor({mode_name})",
                env,
            )
            ed_ok_lines = [
                ln for ln in ed_out.splitlines() if ln.startswith("sprite_anim_parity_editor_ok ")
            ]
            if not ed_ok_lines or f"mode={mode_id} " not in ed_ok_lines[-1]:
                raise RuntimeError(f"Editör parity kanıt satırı eksik ({mode_name}):\n{ed_out}")

            run_cmd(
                [
                    str(moved_player),
                    "--project",
                    str(moved_proj),
                    "--smoke-frames",
                    "24",
                    "--anim-trace",
                    str(pl_trace),
                    str(pl_shot0),
                    str(pl_shot1),
                ],
                moved_pkg,
                f"sprite_anim_parity_player({mode_name})",
                env,
            )
            _validate_regular_file(ed_trace, ed_trace.name, require_nonempty=True)
            _validate_regular_file(pl_trace, pl_trace.name, require_nonempty=True)
            ed_text = ed_trace.read_text(encoding="utf-8", errors="strict")
            pl_text = pl_trace.read_text(encoding="utf-8", errors="strict")
            if ed_text != pl_text:
                raise RuntimeError(
                    f"Editör ve taşınmış player animasyon izleri eşleşmiyor ({mode_name})!\n"
                    f"EDITOR:\n{ed_text}\nPLAYER:\n{pl_text}"
                )
            end_current, end_finished = verify_trace_semantics(ed_text, mode_name, mode_id)
            ew0, eh0, ed_c0_raw, ed0 = _read_png_validated(ed_shot0, ed_shot0.name)
            ew1, eh1, ed_c1_raw, ed1 = _read_png_validated(ed_shot1, ed_shot1.name)
            pw0, ph0, pl_c0_raw, pd0 = _read_png_validated(pl_shot0, pl_shot0.name)
            pw1, ph1, pl_c1_raw, pd1 = _read_png_validated(pl_shot1, pl_shot1.name)
            if ed0 == ed1:
                raise RuntimeError(f"Editör parity frame0 ve frame12 görüntüleri aynı ({mode_name})!")
            if pd0 == pd1:
                raise RuntimeError(
                    f"Taşınmış player parity frame0 ve frame12 görüntüleri aynı ({mode_name})!"
                )
            if (ew0, eh0) != (ew1, eh1) or (pw0, ph0) != (pw1, ph1):
                raise RuntimeError(f"Parity ekran görüntüsü boyutları tutarsız ({mode_name})!")
            ed_c0 = _assert_center_color_rgba(ed_c0_raw, "red", f"editor-{mode_name}-f0", ed_shot0)
            ed_c1 = _assert_center_color_rgba(ed_c1_raw, "green", f"editor-{mode_name}-f12", ed_shot1)
            pl_c0 = _assert_center_color_rgba(pl_c0_raw, "red", f"player-{mode_name}-f0", pl_shot0)
            pl_c1 = _assert_center_color_rgba(pl_c1_raw, "green", f"player-{mode_name}-f12", pl_shot1)
            parity_traces[mode_name] = ed_text
            parity_results.append({
                "mode": mode_name,
                "mode_id": mode_id,
                "frames": 24,
                "end_current": int(end_current),
                "end_finished": int(end_finished),
                "editor_png": [ew0, eh0],
                "player_png": [pw0, ph0],
            })
            print(
                f"sprite_anim_parity_ok mode={mode_name} mode_id={mode_id} frames=24 "
                f"trace_equal=1 end_current={end_current} end_finished={end_finished} "
                f"center_rgb=1 ed_f0={ed_c0} ed_f12={ed_c1} pl_f0={pl_c0} pl_f12={pl_c1} "
                f"editor_png={ew0}x{eh0} player_png={pw0}x{ph0}"
            )
        if parity_traces["loop"] == parity_traces["once"]:
            raise RuntimeError("Döngü ve Tek trace çıktıları beklenmedik şekilde aynı!")

        committed_files, shots_rollback = _commit_staged_outputs(
            shots_abs, stage_shots, SPRITE_SHOT_NAMES, SHOT_CLEAN_EXTS
        )
        summary = {
            "version": version,
            "shots_dir": str(shots_resolved),
            "files": committed_files,
            "ui_cases": ui_results,
            "switch_ok": True,
            "format_ok": True,
            "missing_ok": True,
            "empty_ok": True,
            "parity": parity_results,
        }
        try:
            if json_out_plan is not None:
                _write_json_atomic(json_out_plan[0], summary)
        except Exception:
            shots_rollback()
            raise

    print(f"SPRITE_ANIM_ALL_OK shots_dir={shots_resolved}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
