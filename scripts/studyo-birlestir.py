"""#74: Proje değişikliklerini karşılaştırma, ayrı birleştirme, çakışma seçimi ve iptal bayt koruma testi."""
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
import sys
import tempfile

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


def _resolve_merger_script(repo_root: Path, editor: Path) -> Path:
    candidates = (repo_root / "scripts/sahne-birlestir.py", editor.parent / "scripts/sahne-birlestir.py")
    for cand in candidates:
        if os.path.lexists(cand):
            return _validate_regular_file(cand, "sahne-birlestir.py", require_nonempty=True)
    raise ValueError(f"sahne-birlestir.py bulunamadı: {candidates[0]}")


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


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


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
    if fnv1a_64(body) != sum_bytes.decode("ascii").lower():
        raise RuntimeError(f"FNV-1a sağlama toplamı uyuşmuyor: {resolved}")
    try:
        body.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Geçersiz UTF-8 içeriği: {resolved}") from exc
    return raw


def _parse_scene_rows(raw: bytes) -> dict[int, list[str]]:
    _, _, rest = raw.partition(b"\n")
    _, _, body = rest.partition(b"\n")
    rows: dict[int, list[str]] = {}
    for line in body.decode("utf-8", errors="strict").splitlines():
        cols = line.split("|")
        if len(cols) != 10:
            raise RuntimeError(f"Sahne satırı 10 sütun içermiyor: {line!r}")
        nid = int(cols[0])
        if nid in rows:
            raise RuntimeError(f"Yinelenen sahne nesne kimliği: {nid}")
        rows[nid] = cols
    return rows


def fhex(val: float) -> str:
    if not math.isfinite(val):
        raise ValueError(f"Sonlu olmayan float değeri kabul edilmez: {val!r}")
    return struct.pack(">f", val).hex()


def make_scene(path: Path, rows: list[tuple]) -> None:
    lines = []
    for r in rows:
        nid, pid, x, y, rad, sx, sy, vis, name, asset = r
        lines.append(
            f"{nid}|{pid}|{fhex(x)}|{fhex(y)}|{fhex(rad)}|{fhex(sx)}|{fhex(sy)}|{vis}|{name}|{asset}"
        )
    body = ("\n".join(lines) + "\n").encode("utf-8")
    payload = f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    _write_bytes_atomic(path, payload)
    _validate_checksummed_file(path, "mathot-scene-v1")


def make_mtproj(proj: Path) -> None:
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(exist_ok=True)
    pbody = b"name=BirlestirTest\nengine=1.36.0\nmain_scene=scenes/main.mtscene\n"
    mtproj = proj / "project.mtproj"
    _write_bytes_atomic(
        mtproj,
        b"mathot-project-v1\nchecksum=" + fnv1a_64(pbody).encode("ascii") + b"\n" + pbody,
    )
    _validate_checksummed_file(mtproj, "mathot-project-v1")


def sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _parse_strict_json(raw: str, label: str) -> dict:
    def _reject_const(token: str) -> None:
        raise RuntimeError(f"JSON içinde geçersiz sabit ({label}): {token}")

    try:
        doc = json.loads(raw, parse_constant=_reject_const)
    except json.JSONDecodeError as exc:
        raise RuntimeError(f"Geçersiz JSON çıktısı ({label}): {exc}") from exc
    if not isinstance(doc, dict):
        raise RuntimeError(f"JSON nesnesi bekleniyordu ({label})")
    return doc


def _run_editor_verify(editor: Path, proj: Path, expected_line: str, env: dict[str, str]) -> None:
    proc = subprocess.run(
        [str(editor), "--test-recovery-verify", str(proj)],
        cwd=editor.parent,
        env=env,
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"mathot-editor --test-recovery-verify başarısız (rc={proc.returncode}):\n"
            f"{proc.stdout}{proc.stderr}"
        )
    if expected_line not in proc.stdout.splitlines():
        raise RuntimeError(
            f"Beklenen doğrulama satırı eksik ({expected_line!r}):\n{proc.stdout}{proc.stderr}"
        )


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(description="Sahne karşılaştırma, birleştirme ve çakışma testi")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--json-out", default=None, help="Doğrulama özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo veya paket kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "mathot-editor")
    merger = _resolve_merger_script(repo_root, editor)
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out, "--json-out", repo_root, {editor, merger, repo_root / "VERSION"}
        )

    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        base_s = root / "base.mtscene"
        left_s = root / "left.mtscene"
        right_s = root / "right.mtscene"
        proj = root / "merged_proj"
        make_mtproj(proj)
        out_s = proj / "scenes/main.mtscene"

        base_rows = [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Oyuncu", "sprites/player.png"),
            (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Sandik", "sprites/box.png"),
            (3, 0, 2.0, 0.0, 0.0, 1.0, 1.0, 1, "Hedef", "sprites/goal.png"),
            (4, 0, 3.0, 0.0, 0.0, 1.0, 1.0, 1, "Engel", "sprites/box.png"),
        ]
        left_rows = [
            (1, 0, 1.5, 0.0, 0.0, 1.0, 1.0, 1, "Oyuncu", "sprites/player.png"),
            (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Sandik", "sprites/box.png"),
            (3, 0, 4.0, 0.0, 0.0, 1.0, 1.0, 1, "Hedef", "sprites/goal.png"),
        ]
        right_rows = [
            (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Oyuncu", "sprites/player.png"),
            (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Hazine", "sprites/box.png"),
            (3, 0, 5.0, 0.0, 0.0, 1.0, 1.0, 1, "Hedef", "sprites/goal.png"),
            (4, 0, 3.5, 0.0, 0.0, 1.0, 1.0, 1, "Engel", "sprites/box.png"),
        ]
        make_scene(base_s, base_rows)
        make_scene(left_s, left_rows)
        make_scene(right_s, right_rows)
        orig_hashes = (sha(base_s), sha(left_s), sha(right_s))

        # 1. İptal durumunda özgün dosyaların baytları değişmemeli ve çıktı yazılmamalı.
        r_cancel = subprocess.run(
            [
                sys.executable, str(merger),
                "--base", str(base_s), "--left", str(left_s), "--right", str(right_s),
                "--out", str(out_s), "--cancel", "--json",
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if r_cancel.returncode != 0:
            raise RuntimeError(
                f"sahne-birlestir.py --cancel başarısız (rc={r_cancel.returncode}):\n"
                f"{r_cancel.stdout}{r_cancel.stderr}"
            )
        rep_c = _parse_strict_json(r_cancel.stdout, "cancel")
        field_conflicts = rep_c.get("field_conflicts")
        del_conflicts = rep_c.get("delete_edit_conflicts")
        if (
            rep_c.get("changed_ids") != [1, 2, 3, 4]
            or not isinstance(field_conflicts, list)
            or len(field_conflicts) != 1
            or not isinstance(field_conflicts[0], dict)
            or field_conflicts[0].get("id") != 3
            or field_conflicts[0].get("field") != "x"
            or field_conflicts[0].get("left") != "4.0000"
            or field_conflicts[0].get("right") != "5.0000"
            or not isinstance(del_conflicts, list)
            or len(del_conflicts) != 1
            or not isinstance(del_conflicts[0], dict)
            or del_conflicts[0].get("id") != 4
            or rep_c.get("hierarchy_conflicts") != []
            or rep_c.get("written") is not False
            or os.path.lexists(out_s)
            or (sha(base_s), sha(left_s), sha(right_s)) != orig_hashes
        ):
            raise RuntimeError(f"İptal/karşılaştırma başarısız:\n{r_cancel.stdout}")

        # 2. Kullanıcı seçimiyle (id=3 -> right 5.0, id=4 -> keep) birleştir.
        r_keep = subprocess.run(
            [
                sys.executable, str(merger),
                "--base", str(base_s), "--left", str(left_s), "--right", str(right_s),
                "--out", str(out_s), "--choose", "3=right", "--choose", "4=keep", "--json",
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if r_keep.returncode != 0:
            raise RuntimeError(
                f"sahne-birlestir.py keep başarısız (rc={r_keep.returncode}):\n"
                f"{r_keep.stdout}{r_keep.stderr}"
            )
        rep_k = _parse_strict_json(r_keep.stdout, "keep")
        if (
            rep_k.get("written") is not True
            or rep_k.get("merged_count") != 4
            or (sha(base_s), sha(left_s), sha(right_s)) != orig_hashes
        ):
            raise RuntimeError(f"Keep birleştirme raporu geçersiz:\n{r_keep.stdout}")
        keep_raw = _validate_checksummed_file(out_s, "mathot-scene-v1")
        keep_rows = _parse_scene_rows(keep_raw)
        if (
            set(keep_rows.keys()) != {1, 2, 3, 4}
            or keep_rows[1][2] != "3fc00000"
            or keep_rows[2][8] != "Hazine"
            or keep_rows[3][2] != "40a00000"
            or keep_rows[4][2] != "40600000"
        ):
            raise RuntimeError(f"Keep birleştirme satırları beklenenle uyuşmuyor: {keep_rows}")
        _run_editor_verify(editor, proj, "verify_state engine=1.36.0 nodes=4 rules=0 x=1.50 y=0.00", env)

        # 3. Silme seçimi (id=3 -> left 4.0, id=4 -> delete) ile 3 nesneye düşüşü doğrula.
        r_del = subprocess.run(
            [
                sys.executable, str(merger),
                "--base", str(base_s), "--left", str(left_s), "--right", str(right_s),
                "--out", str(out_s), "--choose", "3=left", "--choose", "4=delete", "--json",
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if r_del.returncode != 0:
            raise RuntimeError(
                f"sahne-birlestir.py delete başarısız (rc={r_del.returncode}):\n"
                f"{r_del.stdout}{r_del.stderr}"
            )
        rep_d = _parse_strict_json(r_del.stdout, "delete")
        if (
            rep_d.get("written") is not True
            or rep_d.get("merged_count") != 3
            or (sha(base_s), sha(left_s), sha(right_s)) != orig_hashes
        ):
            raise RuntimeError(f"Delete birleştirme raporu geçersiz:\n{r_del.stdout}")
        del_raw = _validate_checksummed_file(out_s, "mathot-scene-v1")
        del_rows = _parse_scene_rows(del_raw)
        if (
            set(del_rows.keys()) != {1, 2, 3}
            or del_rows[3][2] != "40800000"
            or 4 in del_rows
        ):
            raise RuntimeError(f"Delete birleştirme satırları beklenenle uyuşmuyor: {del_rows}")
        _run_editor_verify(editor, proj, "verify_state engine=1.36.0 nodes=3 rules=0 x=1.50 y=0.00", env)

        # 4. Çözülmemiş çakışmada mevcut çıktı bayt bayt korunmalı.
        prev_out_bytes = out_s.read_bytes()
        r_unres = subprocess.run(
            [
                sys.executable, str(merger),
                "--base", str(base_s), "--left", str(left_s), "--right", str(right_s),
                "--out", str(out_s), "--json",
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if r_unres.returncode == 0:
            raise RuntimeError("Çözülmemiş çakışma reddedilmedi.")
        if os.path.islink(out_s) or not out_s.is_file() or out_s.read_bytes() != prev_out_bytes:
            raise RuntimeError("Çözülmemiş çakışma mevcut çıktı dosyasını değiştirdi.")
        if (sha(base_s), sha(left_s), sha(right_s)) != orig_hashes:
            raise RuntimeError("Çözülmemiş çakışma kaynak dosyaları değiştirdi.")

    if json_out_plan is not None:
        summary = {
            "version": version,
            "changed_ids": [1, 2, 3, 4],
            "field_conflict": {"id": 3, "left": "4.0000", "right": "5.0000"},
            "keep_nodes": 4,
            "delete_nodes": 3,
            "cancel_preserved": True,
            "unresolved_preserved": True,
        }
        _write_json_atomic(json_out_plan[0], summary)

    print("merge_ok changed=[1,2,3,4] field_conflict=(4.0 vs 5.0) keep=4 del=3 cancel_bytes=unchanged")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
