"""Küçük (8 nesne) ve büyük (256 nesne) sahnelerde editör performans ve sınır kontrolü."""
import argparse
import errno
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
UINT_RE = re.compile(r"^[0-9]+$")
DECIMAL_RE = re.compile(r"^[0-9]+\.[0-9]+$")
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
REQUIRED_PERF_KEYS = (
    "nodes", "open_ms", "select_ms", "save_ms",
    "frame_p50_ms", "frame_p95_ms", "rss_mb",
)
FLOAT_PERF_KEYS = (
    "open_ms", "select_ms", "save_ms",
    "frame_p50_ms", "frame_p95_ms", "rss_mb",
)
LIMITS_HW = {
    8: dict(open_ms=50.0, select_ms=2.0, save_ms=20.0, frame_p95_ms=20.0, rss_mb=256.0),
    256: dict(open_ms=100.0, select_ms=5.0, save_ms=50.0, frame_p95_ms=20.0, rss_mb=384.0),
}
LIMITS_SW = {
    8: dict(open_ms=150.0, select_ms=10.0, save_ms=80.0, frame_p95_ms=250.0, rss_mb=512.0),
    256: dict(open_ms=250.0, select_ms=15.0, save_ms=120.0, frame_p95_ms=300.0, rss_mb=512.0),
}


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


def _is_windows() -> bool:
    return os.name == "nt"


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


def _validate_tiles_v1_file(path: Path) -> None:
    resolved = _validate_regular_file(path, path.name, require_nonempty=True)
    raw = resolved.read_bytes()
    if b"\x00" in raw:
        raise RuntimeError(f"Bozuk tiles dosyası (NUL baytı): {resolved}")
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise RuntimeError(f"Tiles dosyası geçersiz UTF-8: {resolved}") from exc
    lines = text.splitlines()
    if not lines or lines[0] != "mathot-tiles-v1":
        raise RuntimeError(f"Tiles dosyası mathot-tiles-v1 başlığı içermiyor: {resolved}")


def _parse_perf_line(stdout: str, expected_count: int) -> dict[str, int | float]:
    matches = [ln for ln in stdout.splitlines() if ln.startswith("PERF_OK ")]
    if len(matches) != 1:
        raise RuntimeError(f"Tek bir PERF_OK satırı bekleniyordu (bulunan={len(matches)}): {stdout}")
    fields: dict[str, str] = {}
    for token in matches[0].split()[1:]:
        if "=" not in token:
            raise RuntimeError(f"Bozuk PERF_OK alanı: {token!r}")
        key, val = token.split("=", 1)
        if not key or key in fields:
            raise RuntimeError(f"Yinelenen veya boş PERF_OK anahtarı: {key!r}")
        fields[key] = val
    if set(fields.keys()) != set(REQUIRED_PERF_KEYS):
        raise RuntimeError(f"PERF_OK alan kümesi beklenenle uyuşmuyor: {sorted(fields.keys())}")
    nodes_raw = fields["nodes"]
    if not UINT_RE.fullmatch(nodes_raw):
        raise RuntimeError(f"PERF_OK nodes alanı geçersiz: {nodes_raw!r}")
    nodes = int(nodes_raw)
    if nodes != expected_count:
        raise RuntimeError(f"PERF_OK nodes={nodes} beklenen={expected_count} ile uyuşmuyor")

    vals: dict[str, int | float] = {"nodes": nodes}
    for key in FLOAT_PERF_KEYS:
        raw_val = fields[key]
        if not DECIMAL_RE.fullmatch(raw_val):
            raise RuntimeError(f"PERF_OK {key} alanı geçersiz ondalık biçimde: {raw_val!r}")
        num = float(raw_val)
        if not math.isfinite(num) or num < 0.0:
            raise RuntimeError(f"PERF_OK {key} sonlu ve negatif olmayan bir sayı değil: {raw_val!r}")
        vals[key] = num
    if vals["rss_mb"] <= 0.0:
        raise RuntimeError(f"PERF_OK rss_mb pozitif olmalı: {vals['rss_mb']}")
    if vals["frame_p50_ms"] > vals["frame_p95_ms"]:
        raise RuntimeError(
            f"PERF_OK frame_p50_ms ({vals['frame_p50_ms']}) > frame_p95_ms ({vals['frame_p95_ms']})"
        )
    return vals


def _validate_perf_project(proj: Path, expected_count: int) -> None:
    proj_raw = _validate_checksummed_file(proj / "project.mtproj", "mathot-project-v1")
    if "main_scene=scenes/main.mtscene" not in proj_raw.decode("utf-8", errors="strict").splitlines():
        raise RuntimeError(f"project.mtproj main_scene alanı eksik: {proj / 'project.mtproj'}")

    scene_raw = _validate_checksummed_file(proj / "scenes/main.mtscene", "mathot-scene-v1")
    _, _, rest = scene_raw.partition(b"\n")
    _, _, body = rest.partition(b"\n")
    body_lines = body.decode("utf-8", errors="strict").splitlines()
    if len(body_lines) != expected_count:
        raise RuntimeError(
            f"main.mtscene satır sayısı ({len(body_lines)}) beklenen ({expected_count}) ile uyuşmuyor"
        )
    for line in body_lines:
        if len(line.split("|")) != 10:
            raise RuntimeError(f"main.mtscene satırı 10 sütun içermiyor: {line!r}")

    _validate_tiles_v1_file(proj / "scenes/main.mtscene.tiles")
    _validate_checksummed_file(proj / "scenes/main.mtscene.rules", "mathot-rules-v1")


def parse_args(argv: list[str] | None = None) -> argparse.Namespace:
    parser = _ErrorParser(description="Editör performans ve sınır kontrolü")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--software", action="store_true", help="llvmpipe yazılım sürücüsü eşiklerini kullan")
    parser.add_argument("--json-out", default=None, help="Ölçüm özeti JSON çıktısı")
    parser.add_argument("--repo-root", default=None, help="Depo veya paket kök dizini")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = parse_args(argv)
    repo_root, version = _validate_repo_root(args.repo_root)
    editor = _validate_studio_binary(args.editor, "mathot-editor")
    json_out_plan = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out, "--json-out", repo_root, {editor, repo_root / "VERSION"}
        )

    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")
    limits_map = LIMITS_SW if args.software else LIMITS_HW
    runs: dict[str, dict[str, object]] = {}

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        for count in (8, 256):
            proj = root / f"sahne_{count}"
            run = subprocess.run(
                [str(editor), "--test-perf", str(proj), str(count)],
                cwd=editor.parent,
                env=env,
                capture_output=True,
                text=True,
                timeout=60,
                check=False,
            )
            if run.returncode != 0:
                raise RuntimeError(
                    f"mathot-editor --test-perf başarısız (rc={run.returncode}):\n"
                    f"STDOUT: {run.stdout}\nSTDERR: {run.stderr}"
                )
            vals = _parse_perf_line(run.stdout, count)
            lim = limits_map[count]
            for k, max_v in lim.items():
                if vals[k] > max_v:
                    raise RuntimeError(
                        f"Sınır aşıldı (nodes={count}, {k}={vals[k]} > {max_v}): {run.stdout.strip()}"
                    )
            _validate_perf_project(proj, count)
            runs[str(count)] = {"metrics": vals, "limits": dict(lim)}
            print(
                f"perf_pass nodes={vals['nodes']} open={vals['open_ms']:.2f}ms "
                f"select={vals['select_ms']:.4f}ms save={vals['save_ms']:.2f}ms "
                f"p50={vals['frame_p50_ms']:.2f}ms p95={vals['frame_p95_ms']:.2f}ms "
                f"rss={vals['rss_mb']:.1f}MB"
            )

    if json_out_plan is not None:
        summary = {
            "version": version,
            "software": bool(args.software),
            "runs": runs,
        }
        _write_json_atomic(json_out_plan[0], summary)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
