"""Bir klasörü sıralı ve sıkıştırmasız mathot .pak v1 dosyasına dönüştür."""
import argparse
import errno
import os
from pathlib import Path
import shutil
import stat
import struct
import tempfile

MAGIC = b"MTHPAK\0\x01"
LIMIT = 2**31 - 1
MAX_ENTRIES = 0xFFFFFFFF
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
    if normalized == "/" or normalized in ("/dev", "/proc", "/sys") or normalized.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    if path == Path("/"):
        return True
    return any(path == sys_root or path.is_relative_to(sys_root) for sys_root in BLOCKED_SYS_ROOTS)


def _validate_logical_name(name: bytes, path: Path) -> None:
    if not name or any(c < 32 or c in b"\\:\x7f" for c in name):
        raise ValueError(f"Geçersiz dosya: {path}")
    for segment in name.split(b"/"):
        if not segment or segment in (b".", b".."):
            raise ValueError(f"Geçersiz dosya: {path}")


def _fsync_directory(directory: Path) -> None:
    try:
        dir_fd = os.open(directory, os.O_RDONLY)
    except OSError:
        return
    try:
        os.fsync(dir_fd)
    except OSError as exc:
        if exc.errno not in (errno.EINVAL, errno.EBADF, errno.EPERM, errno.EROFS):
            raise
    finally:
        os.close(dir_fd)


def pack(root: Path | str, output: Path | str) -> None:
    root_raw, root_text = _require_safe_path_str(root, "Kaynak klasör")
    out_raw, out_text = _require_safe_path_str(output, "Çıktı yolu")

    if _is_blocked_system_path(root_raw, root_text):
        raise ValueError(f"Sistem veya aygıt yolu kaynak olarak kullanılamaz: {root_raw}")
    try:
        root_st = os.lstat(root_raw)
    except OSError as exc:
        raise ValueError(f"Kaynak klasör bulunamadı: {root_raw}") from exc
    if stat.S_ISLNK(root_st.st_mode):
        raise ValueError(f"Sembolik bağlantı desteklenmiyor: {root_raw}")
    if not stat.S_ISDIR(root_st.st_mode):
        raise ValueError("Kaynak bir klasör olmalı ve çıktı dışında kalmalı.")
    root_resolved = root_raw.resolve(strict=True)
    if _is_blocked_system_path(root_resolved, root_text):
        raise ValueError(f"Sistem veya aygıt yolu kaynak olarak kullanılamaz: {root_raw}")

    if out_text.endswith(("/", "\\")) or out_raw.name in ("", ".", ".."):
        raise ValueError(f"Geçersiz çıktı yolu: {out_raw}")
    if _is_blocked_system_path(out_raw, out_text):
        raise ValueError(f"Sistem veya aygıt yolu çıktı olarak kullanılamaz: {out_raw}")
    if os.path.lexists(out_raw):
        raise ValueError(f"Çıktı zaten var: {out_raw}")

    out_parent = out_raw.parent
    out_parent_text = str(out_parent)
    if _is_blocked_system_path(out_parent, out_parent_text):
        raise ValueError(f"Sistem veya aygıt yolu çıktı klasörü olarak kullanılamaz: {out_parent}")
    try:
        parent_st = os.lstat(out_parent)
    except OSError as exc:
        raise ValueError(f"Çıktı klasörü bulunamadı: {out_parent}") from exc
    if stat.S_ISLNK(parent_st.st_mode):
        raise ValueError(f"Sembolik bağlantı desteklenmiyor: {out_parent}")
    if not stat.S_ISDIR(parent_st.st_mode):
        raise ValueError(f"Çıktı üst yolu bir klasör değil: {out_parent}")
    out_parent_resolved = out_parent.resolve(strict=True)
    if _is_blocked_system_path(out_parent_resolved, out_parent_text):
        raise ValueError(f"Sistem veya aygıt yolu çıktı klasörü olarak kullanılamaz: {out_parent}")

    out_resolved = out_parent_resolved / out_raw.name
    if (
        out_resolved == root_resolved
        or out_resolved.is_relative_to(root_resolved)
        or root_resolved.is_relative_to(out_resolved)
    ):
        raise ValueError("Kaynak bir klasör olmalı ve çıktı dışında kalmalı.")
    if os.path.lexists(out_resolved):
        raise ValueError(f"Çıktı zaten var: {out_raw}")

    entries: list[tuple[bytes, Path, int, tuple[int, int]]] = []
    for dirpath, dirnames, filenames in os.walk(root_resolved, topdown=True, followlinks=False):
        dirnames.sort()
        filenames.sort()
        base = Path(dirpath)
        for dname in dirnames:
            dp = base / dname
            dst = os.lstat(dp)
            if stat.S_ISLNK(dst.st_mode):
                raise ValueError(f"Sembolik bağlantı desteklenmiyor: {dp}")
            if not stat.S_ISDIR(dst.st_mode):
                raise ValueError(f"Geçersiz klasör: {dp}")
        for fname in filenames:
            fp = base / fname
            fst = os.lstat(fp)
            if stat.S_ISLNK(fst.st_mode):
                raise ValueError(f"Sembolik bağlantı desteklenmiyor: {fp}")
            if not stat.S_ISREG(fst.st_mode):
                raise ValueError(f"Geçersiz dosya: {fp}")
            if fst.st_size < 0 or fst.st_size > LIMIT:
                raise ValueError("Paket 2 GiB sınırını aşıyor.")
            rel_str = fp.relative_to(root_resolved).as_posix()
            try:
                name = rel_str.encode("utf-8", errors="strict")
            except UnicodeEncodeError as exc:
                raise ValueError(f"Geçersiz UTF-8 dosya yolu: {fp}") from exc
            _validate_logical_name(name, fp)
            entries.append((name, fp, fst.st_size, (fst.st_dev, fst.st_ino)))

    entries.sort(key=lambda item: item[0])
    if len(entries) > MAX_ENTRIES:
        raise ValueError("Paket kayıt sayısı sınırı aşıyor.")
    expected_total = 12
    prev_name: bytes | None = None
    for name, fp, size, _ in entries:
        if prev_name is not None and prev_name >= name:
            raise ValueError(f"Yinelenen veya sırasız dosya yolu: {fp}")
        prev_name = name
        expected_total += 8 + len(name) + 1 + size
        if expected_total > LIMIT:
            raise ValueError("Paket 2 GiB sınırını aşıyor.")

    open_flags = os.O_RDONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0)
    with tempfile.TemporaryDirectory(prefix=".pak-stage-", dir=out_parent_resolved) as scratch:
        target = Path(scratch) / "output.pak"
        with target.open("wb") as stream:
            stream.write(MAGIC)
            stream.write(struct.pack("<I", len(entries)))
            for name, fp, size, file_id in entries:
                if stream.tell() + 9 + len(name) + size > LIMIT:
                    raise ValueError("Paket 2 GiB sınırını aşıyor.")
                stream.write(struct.pack("<II", len(name), size))
                stream.write(name + b"\0")
                start = stream.tell()
                fd = os.open(fp, open_flags)
                try:
                    cur_st = os.fstat(fd)
                    if not stat.S_ISREG(cur_st.st_mode) or (cur_st.st_dev, cur_st.st_ino) != file_id:
                        raise ValueError(f"Paketleme sırasında dosya değişti: {fp}")
                except Exception:
                    os.close(fd)
                    raise
                with os.fdopen(fd, "rb") as source:
                    shutil.copyfileobj(source, stream, 65536)
                if stream.tell() - start != size:
                    raise ValueError(f"Paketleme sırasında boyut değişti: {fp}")
            if stream.tell() != expected_total:
                raise ValueError("Paketleme sırasında toplam boyut değişti.")
            stream.flush()
            os.fsync(stream.fileno())
        if target.stat().st_size != expected_total:
            raise ValueError("Üretilen paket boyutu doğrulanamadı.")
        try:
            os.link(target, out_resolved)
        except FileExistsError as exc:
            raise ValueError(f"Çıktı zaten var: {out_raw}") from exc
        except OSError as exc:
            if exc.errno not in (errno.EXDEV, errno.EPERM, errno.ENOSYS, errno.EACCES):
                raise
            if os.path.lexists(out_resolved):
                raise ValueError(f"Çıktı zaten var: {out_raw}") from exc
            target.rename(out_resolved)
    _fsync_directory(out_parent_resolved)


if __name__ == "__main__":
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("root", type=str)
    parser.add_argument("output", type=str)
    args = parser.parse_args()
    try:
        pack(args.root, args.output)
    except (ValueError, OSError) as error:
        parser.error(str(error))
