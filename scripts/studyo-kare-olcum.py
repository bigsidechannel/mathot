"""#155 çok nesneli ve çok animasyonlu 2D sahnede editör/oyuncu kare ölçümü."""
import argparse
import errno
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
import tempfile
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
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
UINT_RE = re.compile(r"^[0-9]+$")
INT_RE = re.compile(r"^-?[0-9]+$")
HASH16_RE = re.compile(r"^[0-9a-f]{16}$")
RUN_SPECS = (
    ("editor_edit_1360x824", "editor_edit", "editor-edit-1360x824.png", 1360, 824),
    ("editor_edit_960x660", "editor_edit", "editor-edit-960x660.png", 960, 660),
    ("editor_play_1360x824", "editor_play", "editor-play-1360x824.png", 1360, 824),
    ("player_play_960x600", "player_play", "player-play-960x600.png", 960, 600),
)
SHOT_OUTPUT_SPECS = (
    ("scene-perf-1360x824.png", 1360, 824),
    ("scene-perf-960x660.png", 960, 660),
)
REF_MANAGED_FILES = tuple(name for _, _, name, _, _ in RUN_SPECS) + ("metrics.json",)
UINT_FIELDS = (
    "draw_calls_p50", "draw_calls_p95",
    "alloc_p50", "alloc_p95",
    "realloc_p50", "realloc_p95",
    "malloc_sum", "calloc_sum", "realloc_sum", "free_sum",
    "step_alloc_sum", "draw_alloc_sum", "present_alloc_sum",
    "clipped",
)
UINT_PAIRS = (
    ("draw_calls_p50", "draw_calls_p95"),
    ("alloc_p50", "alloc_p95"),
    ("realloc_p50", "realloc_p95"),
)
FLOAT_PAIRS = (
    ("step_p50_us", "step_p95_us"),
    ("draw_p50_us", "draw_p95_us"),
    ("cpu_p50_us", "cpu_p95_us"),
    ("present_p50_us", "present_p95_us"),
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


def _fsync_file(path: Path) -> None:
    with path.open("rb") as fh:
        os.fsync(fh.fileno())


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


def _reject_json_constant(token: str) -> None:
    raise ValueError(f"JSON içinde geçersiz sabit: {token}")


def _validate_repo_root(raw: str | None) -> Path:
    if raw is None:
        root_raw = Path(__file__).resolve().parent.parent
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


def _validate_executable(raw: str, label: str) -> Path:
    exe_raw, exe_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(exe_raw, exe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {exe_raw}")
    abs_raw = exe_raw if exe_raw.is_absolute() else (Path.cwd() / exe_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, False, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {exe_raw}")
    st = os.lstat(abs_raw)
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
        raise ValueError(f"{label} geçerli bir normal dosya değil: {exe_raw}")
    if os.name != "nt" and not os.access(abs_raw, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {exe_raw}")
    if _is_blocked_system_path(resolved, exe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {exe_raw}")
    return resolved


def _require_system_tool(name: str) -> str:
    found = shutil.which(name)
    if not found:
        raise ValueError(f"Gerekli araç bulunamadı: {name}")
    tool_raw, tool_text = _require_safe_path_str(found, name)
    if _is_blocked_system_path(tool_raw, tool_text):
        raise ValueError(f"Sistem veya aygıt yolu araç olamaz: {found}")
    try:
        st = os.lstat(tool_raw)
    except OSError as exc:
        raise ValueError(f"Araç okunamadı: {found}") from exc
    if stat.S_ISLNK(st.st_mode):
        resolved = tool_raw.resolve(strict=True)
        if _is_blocked_system_path(resolved, str(resolved)):
            raise ValueError(f"Sistem veya aygıt yolu araç olamaz: {found}")
        st = os.stat(resolved)
    else:
        resolved = tool_raw.resolve(strict=True)
    if not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
        raise ValueError(f"Araç geçerli bir normal dosya değil: {found}")
    if os.name != "nt" and not os.access(resolved, os.X_OK):
        raise ValueError(f"Araç çalıştırılabilir değil: {found}")
    return str(resolved)


def _validate_probe_file(raw: Path | str, label: str, forbidden: set[Path]) -> Path:
    probe_raw, probe_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(probe_raw, probe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {probe_raw}")
    abs_raw = probe_raw if probe_raw.is_absolute() else (Path.cwd() / probe_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, False, label)
    if not existed:
        raise ValueError(f"{label} bulunamadı: {probe_raw}")
    st = os.lstat(abs_raw)
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 64:
        raise ValueError(f"{label} geçerli bir paylaşılan kütüphane dosyası değil: {probe_raw}")
    if _is_blocked_system_path(resolved, probe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {probe_raw}")
    if resolved in forbidden:
        raise ValueError(f"{label} yürütülebilir ikiliyle çakışamaz: {resolved}")
    if sys.platform.startswith("linux"):
        with abs_raw.open("rb") as fh:
            hdr = fh.read(20)
        if len(hdr) < 20 or hdr[:4] != b"\x7fELF":
            raise ValueError(f"{label} geçerli bir ELF paylaşılan kütüphanesi değil: {probe_raw}")
        ei_class = hdr[4]
        ei_data = hdr[5]
        if ei_class not in (1, 2) or ei_data not in (1, 2):
            raise ValueError(f"{label} geçersiz ELF başlık sınıfı/sırası içeriyor: {probe_raw}")
        fmt = "<H" if ei_data == 1 else ">H"
        (e_type,) = struct.unpack_from(fmt, hdr, 16)
        if e_type != 3:
            raise ValueError(f"{label} paylaşılan nesne (ET_DYN) değil: {probe_raw}")
    return resolved


def _validate_png_file(
    path: Path,
    expected_w: int | None = None,
    expected_h: int | None = None,
) -> tuple[int, int]:
    try:
        st = os.lstat(path)
    except OSError as exc:
        raise ValueError(f"PNG dosyası bulunamadı: {path}") from exc
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 33:
        raise ValueError(f"PNG dosyası geçerli değil: {path}")
    data = path.read_bytes()
    if len(data) <= 33 or not data.startswith(PNG_SIGNATURE):
        raise ValueError(f"PNG imzası geçersiz: {path}")
    offset = 8
    width = height = 0
    ihdr_seen = False
    iend_seen = False
    idat_parts: list[bytes] = []
    while offset + 12 <= len(data):
        (length,) = struct.unpack_from(">I", data, offset)
        ctype = data[offset + 4 : offset + 8]
        p_start = offset + 8
        p_end = p_start + length
        crc_end = p_end + 4
        if crc_end > len(data):
            raise ValueError(f"PNG parçası kesik: {path}")
        payload = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        crc_exp = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        if crc_got != crc_exp:
            raise ValueError(f"PNG CRC32 uyuşmuyor: {path}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"PNG IHDR başlığı geçersiz: {path}")
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(
                ">IIBBBBB", payload
            )
            if width <= 0 or height <= 0:
                raise ValueError(f"PNG boyutları pozitif olmalı: {path}")
            if (
                expected_w is not None
                and expected_h is not None
                and (width, height) != (expected_w, expected_h)
            ):
                raise ValueError(
                    f"PNG boyutu beklenenden farklı ({width}x{height} != {expected_w}x{expected_h}): {path}"
                )
            if (
                bit_depth != 8
                or color_type not in (2, 6)
                or comp != 0
                or filt != 0
                or interlace not in (0, 1)
            ):
                raise ValueError(f"PNG biçimi desteklenmiyor: {path}")
            ihdr_seen = True
        elif ctype == b"IDAT":
            if length > 0:
                idat_parts.append(payload)
        elif ctype == b"IEND":
            if length != 0:
                raise ValueError(f"PNG IEND uzunluğu geçersiz: {path}")
            offset = crc_end
            iend_seen = True
            break
        offset = crc_end
    if not ihdr_seen or not iend_seen or offset != len(data) or not idat_parts:
        raise ValueError(f"PNG yapısı eksik veya fazladan veri içeriyor: {path}")
    try:
        raw_pixels = zlib.decompress(b"".join(idat_parts))
    except zlib.error as exc:
        raise ValueError(f"PNG IDAT verisi açılamadı: {path}") from exc
    if not raw_pixels:
        raise ValueError(f"PNG piksel verisi boş: {path}")
    return width, height


def _validate_output_dir(
    raw: str,
    flag_name: str,
    repo_resolved: Path,
    managed_files: tuple[str, ...],
    forbidden_files: set[Path],
) -> tuple[Path, Path, bool]:
    dir_raw, dir_text = _require_safe_path_str(raw, flag_name)
    if _is_blocked_system_path(dir_raw, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {flag_name} olamaz: {dir_raw}")
    abs_raw = dir_raw if dir_raw.is_absolute() else (Path.cwd() / dir_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, flag_name)
    if _is_blocked_system_path(resolved, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu {flag_name} olamaz: {dir_raw}")
    if _is_protected_repo_path(resolved, repo_resolved):
        raise ValueError(f"{flag_name} korumalı depo dizininde olamaz: {resolved}")
    if resolved in forbidden_files:
        raise ValueError(f"{flag_name} girdi dosyasıyla çakışamaz: {resolved}")
    if existed:
        for name in managed_files:
            dst = resolved / name
            if os.path.lexists(dst):
                dst_st = os.lstat(dst)
                if stat.S_ISLNK(dst_st.st_mode) or not stat.S_ISREG(dst_st.st_mode):
                    raise ValueError(
                        f"Hedef dosya sembolik bağlantı veya normal olmayan dosya: {dst}"
                    )
    return abs_raw, resolved, existed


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
        raise ValueError(f"{flag_name} diğer girdi/çıktı dosyalarıyla çakışamaz: {resolved}")
    return abs_raw, resolved


def _parse_uint_str(val: str, label: str) -> int:
    if not isinstance(val, str) or not UINT_RE.fullmatch(val):
        raise ValueError(f"{label} geçerli bir işaretsiz tam sayı değil: {val!r}")
    return int(val)


def _parse_int_str(val: str, label: str) -> int:
    if not isinstance(val, str) or not INT_RE.fullmatch(val):
        raise ValueError(f"{label} geçerli bir tam sayı değil: {val!r}")
    return int(val)


def _parse_score_value(val: object, label: str) -> int:
    if isinstance(val, bool):
        raise ValueError(f"{label} boolean olamaz: {val!r}")
    if isinstance(val, int):
        return val
    if isinstance(val, str) and INT_RE.fullmatch(val):
        return int(val)
    raise ValueError(f"{label} geçerli bir tam sayı değil: {val!r}")


def _parse_nonneg_float(val: str, label: str) -> float:
    if not isinstance(val, str) or not val:
        raise ValueError(f"{label} boş veya geçersiz.")
    try:
        num = float(val)
    except ValueError as exc:
        raise ValueError(f"{label} sayısal değil: {val!r}") from exc
    if not math.isfinite(num) or num < 0.0:
        raise ValueError(f"{label} sonlu ve negatif olmayan bir sayı olmalı: {val!r}")
    return num


def _validate_compare_ref_dir(raw: str, forbidden_files: set[Path]) -> tuple[Path, dict[str, dict[str, object]]]:
    dir_raw, dir_text = _require_safe_path_str(raw, "--compare-ref-dir")
    if _is_blocked_system_path(dir_raw, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu --compare-ref-dir olamaz: {dir_raw}")
    abs_raw = dir_raw if dir_raw.is_absolute() else (Path.cwd() / dir_raw)
    existed, resolved = _walk_check_no_symlinks(abs_raw, True, "--compare-ref-dir")
    if not existed:
        raise ValueError(f"--compare-ref-dir bulunamadı: {dir_raw}")
    if _is_blocked_system_path(resolved, dir_text):
        raise ValueError(f"Sistem veya aygıt yolu --compare-ref-dir olamaz: {dir_raw}")
    if resolved in forbidden_files:
        raise ValueError(f"--compare-ref-dir girdi dosyasıyla çakışamaz: {resolved}")

    metrics_path = resolved / "metrics.json"
    try:
        m_st = os.lstat(metrics_path)
    except OSError as exc:
        raise ValueError(f"Referans metrics.json bulunamadı: {metrics_path}") from exc
    if stat.S_ISLNK(m_st.st_mode) or not stat.S_ISREG(m_st.st_mode) or m_st.st_size <= 0:
        raise ValueError(f"Referans metrics.json geçerli bir normal dosya değil: {metrics_path}")
    try:
        raw_text = metrics_path.read_text(encoding="utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        raise ValueError(f"Referans metrics.json UTF-8 değil: {metrics_path}") from exc
    try:
        ref_metrics = json.loads(raw_text, parse_constant=_reject_json_constant)
    except (json.JSONDecodeError, ValueError) as exc:
        raise ValueError(f"Referans metrics.json geçersiz: {exc}") from exc
    if not isinstance(ref_metrics, dict):
        raise ValueError("Referans metrics.json nesne (dict) olmalı.")
    for key, _, shot_name, exp_w, exp_h in RUN_SPECS:
        entry = ref_metrics.get(key)
        if not isinstance(entry, dict):
            raise ValueError(f"Referans metrics.json içinde '{key}' eksik veya geçersiz.")
        state_hash = entry.get("state_hash")
        if not isinstance(state_hash, str) or not HASH16_RE.fullmatch(state_hash):
            raise ValueError(f"Referans state_hash geçersiz ({key}): {state_hash!r}")
        _parse_score_value(entry.get("score"), f"referans {key}.score")
        _validate_png_file(resolved / shot_name, exp_w, exp_h)
    return resolved, ref_metrics


def parse_kv_line(text: str, prefix: str) -> dict[str, str]:
    found: dict[str, str] | None = None
    for line in text.splitlines():
        parts = line.split()
        if parts and parts[0] == prefix:
            if found is not None:
                raise RuntimeError(f"Yinelenen {prefix} satırı bulundu.")
            out: dict[str, str] = {}
            for tok in parts[1:]:
                if "=" not in tok:
                    raise RuntimeError(f"Hatalı {prefix} belirteci: {tok!r}")
                k, v = tok.split("=", 1)
                if not k or not v:
                    raise RuntimeError(f"Boş {prefix} anahtar/değeri: {tok!r}")
                if k in out:
                    raise RuntimeError(f"Yinelenen {prefix} anahtarı: {k}")
                out[k] = v
            found = out
    if found is None:
        raise RuntimeError(f"{prefix} satırı bulunamadı:\n{text}")
    return found


def _validate_fixture(fixture: dict[str, str]) -> None:
    nodes = _parse_uint_str(fixture.get("nodes", ""), "fixture.nodes")
    clips = _parse_uint_str(fixture.get("clips", ""), "fixture.clips")
    if nodes != 128 or clips != 16:
        raise RuntimeError(f"Beklenmeyen fixture boyutu: {fixture}")
    for opt_key in ("rules", "atlases"):
        if opt_key in fixture:
            val = _parse_uint_str(fixture[opt_key], f"fixture.{opt_key}")
            if val <= 0:
                raise RuntimeError(f"fixture.{opt_key} pozitif olmalı: {val}")


def _validate_perf_metrics(
    key: str,
    exp_role: str,
    exp_w: int,
    exp_h: int,
    perf: dict[str, str],
    life: dict[str, str],
    probe_enabled: bool,
) -> dict[str, str]:
    if perf.get("role") != exp_role:
        raise RuntimeError(f"{key} rol uyuşmuyor: {perf.get('role')!r} != {exp_role!r}")
    exp_size = f"{exp_w}x{exp_h}"
    if perf.get("size") != exp_size:
        raise RuntimeError(f"{key} boyut uyuşmuyor: {perf.get('size')!r} != {exp_size!r}")
    if _parse_uint_str(perf.get("nodes", ""), f"{key}.nodes") != 128:
        raise RuntimeError(f"{key} nodes=128 olmalı: {perf.get('nodes')!r}")
    if _parse_uint_str(perf.get("clips", ""), f"{key}.clips") != 16:
        raise RuntimeError(f"{key} clips=16 olmalı: {perf.get('clips')!r}")
    if "warmup" in perf:
        _parse_uint_str(perf["warmup"], f"{key}.warmup")
    frames = _parse_uint_str(perf.get("frames", ""), f"{key}.frames")
    if frames <= 0:
        raise RuntimeError(f"{key} frames pozitif olmalı: {frames}")
    probe_val = _parse_uint_str(perf.get("probe", ""), f"{key}.probe")
    if probe_val not in (0, 1):
        raise RuntimeError(f"{key} probe 0 veya 1 olmalı: {probe_val}")
    if probe_enabled and probe_val != 1:
        raise RuntimeError(f"{key} bellek tahsis probu etkinleşmedi: {perf}")

    uint_vals: dict[str, int] = {}
    for field in UINT_FIELDS:
        uint_vals[field] = _parse_uint_str(perf.get(field, ""), f"{key}.{field}")
    for lo_key, hi_key in UINT_PAIRS:
        if uint_vals[lo_key] > uint_vals[hi_key]:
            raise RuntimeError(
                f"{key} {lo_key} ({uint_vals[lo_key]}) > {hi_key} ({uint_vals[hi_key]})"
            )
    if "draw_calls_max" in perf:
        dmax = _parse_uint_str(perf["draw_calls_max"], f"{key}.draw_calls_max")
        if uint_vals["draw_calls_p95"] > dmax:
            raise RuntimeError(
                f"{key} draw_calls_p95 ({uint_vals['draw_calls_p95']}) > draw_calls_max ({dmax})"
            )
    if _parse_uint_str(perf.get("tex_destroyed_delta", ""), f"{key}.tex_destroyed_delta") != 0:
        raise RuntimeError(f"{key} kare döngüsünde beklenmeyen doku yıkımı: {perf}")

    for lo_key, hi_key in FLOAT_PAIRS:
        lo = _parse_nonneg_float(perf.get(lo_key, ""), f"{key}.{lo_key}")
        hi = _parse_nonneg_float(perf.get(hi_key, ""), f"{key}.{hi_key}")
        if lo > hi:
            raise RuntimeError(f"{key} {lo_key} ({lo}) > {hi_key} ({hi})")
    if "total_p50_us" in perf or "total_p95_us" in perf:
        lo = _parse_nonneg_float(perf.get("total_p50_us", ""), f"{key}.total_p50_us")
        hi = _parse_nonneg_float(perf.get("total_p95_us", ""), f"{key}.total_p95_us")
        if lo > hi:
            raise RuntimeError(f"{key} total_p50_us ({lo}) > total_p95_us ({hi})")

    _parse_nonneg_float(perf.get("rss_before_mb", ""), f"{key}.rss_before_mb")
    _parse_nonneg_float(perf.get("rss_after_mb", ""), f"{key}.rss_after_mb")
    _parse_int_str(perf.get("score", ""), f"{key}.score")
    state_hash = perf.get("state_hash", "")
    if not HASH16_RE.fullmatch(state_hash):
        raise RuntimeError(f"{key} state_hash geçersiz: {state_hash!r}")

    life_ok = _parse_uint_str(life.get("ok", ""), f"{key}.lifetime.ok")
    life_exp = _parse_uint_str(life.get("expected", ""), f"{key}.lifetime.expected")
    life_des = _parse_uint_str(life.get("destroyed", ""), f"{key}.lifetime.destroyed")
    if life_ok != 1 or life_exp <= 0 or life_des < life_exp:
        raise RuntimeError(f"{key} kaynak ömrü başarısız: {life}")

    out = dict(perf)
    out["lifetime_expected"] = str(life_exp)
    out["lifetime_destroyed"] = str(life_des)
    return out


def run_cmd(cmd: list[str], cwd: Path, env: dict[str, str], label: str) -> str:
    res = subprocess.run(
        cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=120, check=False
    )
    if res.returncode != 0:
        raise RuntimeError(
            f"{label} başarısız (rc={res.returncode}):\n"
            f"CMD: {' '.join(cmd)}\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res.stdout


def compare_png_pae(img_a: Path, img_b: Path, magick_bin: str) -> float:
    _validate_png_file(img_a)
    _validate_png_file(img_b)
    cmp = subprocess.run(
        [magick_bin, "compare", "-metric", "PAE", str(img_a), str(img_b), "null:"],
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    if cmp.returncode not in (0, 1):
        raise RuntimeError(
            f"magick compare hatası (rc={cmp.returncode}): {cmp.stderr or cmp.stdout}"
        )
    out = (cmp.stderr or cmp.stdout).strip()
    if not out:
        raise RuntimeError(f"magick compare çıktı vermedi: {img_a} vs {img_b}")
    token = out.split()[0]
    try:
        pae = float(token)
    except ValueError as exc:
        raise RuntimeError(f"magick compare sayısal olmayan PAE döndürdü: {out!r}") from exc
    if not math.isfinite(pae) or pae < 0.0:
        raise RuntimeError(f"magick compare geçersiz PAE döndürdü: {out!r}")
    return pae


def _publish_bundle_atomic(
    target_abs: Path,
    existed_before: bool,
    files: list[tuple[str, bytes | Path, tuple[int, int] | None]],
    prefix: str,
) -> None:
    created_dirs = [] if existed_before else _ensure_dir_tracked(target_abs)
    try:
        target_dir = target_abs.resolve(strict=True)
        with tempfile.TemporaryDirectory(prefix=prefix, dir=target_dir) as stage_str:
            stage_root = Path(stage_str)
            backup_dir = stage_root / "backup"
            backup_dir.mkdir()
            prepared: list[tuple[str, Path]] = []
            for name, payload, png_dims in files:
                tmp_dst = stage_root / name
                if isinstance(payload, Path):
                    if png_dims is not None:
                        _validate_png_file(payload, png_dims[0], png_dims[1])
                    shutil.copyfile(payload, tmp_dst)
                    if png_dims is not None:
                        _validate_png_file(tmp_dst, png_dims[0], png_dims[1])
                else:
                    tmp_dst.write_bytes(payload)
                _fsync_file(tmp_dst)
                prepared.append((name, tmp_dst))

            had_prev: dict[str, Path] = {}
            for name, _ in prepared:
                dst = target_dir / name
                if os.path.lexists(dst):
                    dst_st = os.lstat(dst)
                    if stat.S_ISLNK(dst_st.st_mode) or not stat.S_ISREG(dst_st.st_mode):
                        raise ValueError(f"Hedef dosya normal dosya değil: {dst}")
                    bak = backup_dir / name
                    shutil.copy2(dst, bak)
                    had_prev[name] = bak

            committed: list[str] = []
            try:
                for name, tmp_dst in prepared:
                    os.replace(tmp_dst, target_dir / name)
                    committed.append(name)
            except Exception:
                for name in reversed(committed):
                    dst = target_dir / name
                    if name in had_prev:
                        os.replace(had_prev[name], dst)
                    else:
                        try:
                            dst.unlink()
                        except OSError:
                            pass
                raise
        _fsync_directory(target_dir)
    except Exception:
        _cleanup_created_dirs(created_dirs)
        raise


def _write_json_atomic(target_abs: Path, data: object) -> None:
    payload = (json.dumps(data, indent=2, allow_nan=False) + "\n").encode("utf-8")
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


def main(argv: list[str] | None = None) -> int:
    p = _ErrorParser(description=__doc__)
    p.add_argument("editor", help="mathot-editor ikilisi")
    p.add_argument("player", help="mathot-player ikilisi")
    p.add_argument("--probe", default=None, help="libmathot_alloc_probe.so yolu")
    p.add_argument("--shots-dir", default=None, help="En fazla 2 kalıcı PNG dizini")
    p.add_argument("--save-ref-dir", default=None, help="Önce referans metrik ve PNG dizini")
    p.add_argument("--compare-ref-dir", default=None, help="Önce referansıyla piksel/durum karşılaştır")
    p.add_argument("--json-out", default=None, help="Ölçüm sonuçlarını JSON olarak yaz")
    p.add_argument("--repo-root", default=None, help="İsteğe bağlı depo kökü")
    args = p.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    editor = _validate_executable(args.editor, "mathot-editor")
    player = _validate_executable(args.player, "mathot-player")
    if editor == player:
        raise ValueError("mathot-editor ve mathot-player aynı dosya olamaz.")

    forbidden_files: set[Path] = {editor, player}
    probe: Path | None = None
    if args.probe is not None:
        probe = _validate_probe_file(args.probe, "--probe", forbidden_files)
    else:
        candidate = editor.parent / "libmathot_alloc_probe.so"
        if os.path.lexists(candidate):
            probe = _validate_probe_file(
                candidate, "libmathot_alloc_probe.so", forbidden_files
            )
    if probe is not None:
        forbidden_files.add(probe)

    shots_plan: tuple[Path, Path, bool] | None = None
    if args.shots_dir is not None:
        shots_plan = _validate_output_dir(
            args.shots_dir,
            "--shots-dir",
            repo_root,
            tuple(name for name, _, _ in SHOT_OUTPUT_SPECS),
            forbidden_files,
        )

    save_ref_plan: tuple[Path, Path, bool] | None = None
    if args.save_ref_dir is not None:
        save_ref_plan = _validate_output_dir(
            args.save_ref_dir,
            "--save-ref-dir",
            repo_root,
            REF_MANAGED_FILES,
            forbidden_files,
        )

    compare_ref_dir: Path | None = None
    ref_metrics: dict[str, dict[str, object]] | None = None
    magick_bin: str | None = None
    if args.compare_ref_dir is not None:
        magick_bin = _require_system_tool("magick")
        compare_ref_dir, ref_metrics = _validate_compare_ref_dir(
            args.compare_ref_dir, forbidden_files
        )

    if shots_plan is not None and save_ref_plan is not None and shots_plan[1] == save_ref_plan[1]:
        raise ValueError("--shots-dir ve --save-ref-dir aynı dizin olamaz.")
    if shots_plan is not None and compare_ref_dir is not None and shots_plan[1] == compare_ref_dir:
        raise ValueError("--shots-dir ve --compare-ref-dir aynı dizin olamaz.")
    if save_ref_plan is not None and compare_ref_dir is not None and save_ref_plan[1] == compare_ref_dir:
        raise ValueError("--save-ref-dir ve --compare-ref-dir aynı dizin olamaz.")

    json_forbidden = set(forbidden_files)
    if shots_plan is not None:
        json_forbidden.add(shots_plan[1])
        for name, _, _ in SHOT_OUTPUT_SPECS:
            json_forbidden.add(shots_plan[1] / name)
    if save_ref_plan is not None:
        json_forbidden.add(save_ref_plan[1])
        for name in REF_MANAGED_FILES:
            json_forbidden.add(save_ref_plan[1] / name)
    if compare_ref_dir is not None:
        json_forbidden.add(compare_ref_dir)
        for name in REF_MANAGED_FILES:
            json_forbidden.add(compare_ref_dir / name)

    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(
            args.json_out, "--json-out", repo_root, json_forbidden
        )

    base_env = dict(os.environ)
    base_env.setdefault("SDL_AUDIO_DRIVER", "dummy")
    probe_env = dict(base_env)
    if probe is not None:
        prev_preload = probe_env.get("LD_PRELOAD", "")
        probe_env["LD_PRELOAD"] = f"{probe}:{prev_preload}" if prev_preload else str(probe)

    with tempfile.TemporaryDirectory(prefix="mathot-155-run-") as tmp_str:
        tmp = Path(tmp_str)
        proj = tmp / "fixture_proj"
        shot_paths = {name: tmp / name for _, _, name, _, _ in RUN_SPECS}

        build_out = run_cmd(
            [str(editor), "--test-frame-perf", str(proj), "build"],
            editor.parent,
            base_env,
            "fixture_build",
        )
        fixture = parse_kv_line(build_out, "FRAME_PERF_FIXTURE_OK")
        _validate_fixture(fixture)

        run_cmds = {
            "editor_edit_1360x824": [
                str(editor), "--test-frame-perf", str(proj), "edit",
                str(shot_paths["editor-edit-1360x824.png"]),
            ],
            "editor_edit_960x660": [
                str(editor), "--test-frame-perf-compact", str(proj), "edit",
                str(shot_paths["editor-edit-960x660.png"]),
            ],
            "editor_play_1360x824": [
                str(editor), "--test-frame-perf", str(proj), "play",
                str(shot_paths["editor-play-1360x824.png"]),
            ],
            "player_play_960x600": [
                str(player), "--project", str(proj), "--frame-perf",
                str(shot_paths["player-play-960x600.png"]),
            ],
        }

        results: dict[str, dict[str, str]] = {}
        for key, exp_role, shot_name, exp_w, exp_h in RUN_SPECS:
            shot = shot_paths[shot_name]
            out = run_cmd(run_cmds[key], editor.parent, probe_env, key)
            perf = parse_kv_line(out, "FRAME_PERF_OK")
            life = parse_kv_line(out, "FRAME_PERF_LIFETIME")
            validated = _validate_perf_metrics(
                key, exp_role, exp_w, exp_h, perf, life, probe is not None
            )
            _validate_png_file(shot, exp_w, exp_h)
            results[key] = validated

        ep = results["editor_play_1360x824"]
        pl = results["player_play_960x600"]
        if ep["state_hash"] != pl["state_hash"] or _parse_int_str(ep["score"], "ep.score") != _parse_int_str(pl["score"], "pl.score"):
            raise RuntimeError(
                f"Editör oynatma ve bağımsız oyuncu durumu uyuşmuyor: "
                f"editor=(hash={ep['state_hash']} score={ep['score']}) != "
                f"player=(hash={pl['state_hash']} score={pl['score']})"
            )

        pae_report: dict[str, float] = {}
        if compare_ref_dir is not None and ref_metrics is not None and magick_bin is not None:
            for key, _, shot_name, _, _ in RUN_SPECS:
                cur_shot = shot_paths[shot_name]
                ref_entry = ref_metrics[key]
                ref_hash = str(ref_entry["state_hash"])
                ref_score = _parse_score_value(ref_entry["score"], f"referans {key}.score")
                cur_score = _parse_int_str(results[key]["score"], f"{key}.score")
                if results[key]["state_hash"] != ref_hash:
                    raise RuntimeError(
                        f"Önce/sonra durum özeti değişti ({key}): "
                        f"{ref_hash} -> {results[key]['state_hash']}"
                    )
                if cur_score != ref_score:
                    raise RuntimeError(
                        f"Önce/sonra puan değişti ({key}): {ref_score} -> {cur_score}"
                    )
                pae = compare_png_pae(compare_ref_dir / shot_name, cur_shot, magick_bin)
                pae_report[key] = pae
                if pae > 257.0:
                    raise RuntimeError(f"Önce/sonra piksel farkı aşıldı ({key}): PAE={pae}")

        if shots_plan is not None:
            _publish_bundle_atomic(
                shots_plan[0],
                shots_plan[2],
                [
                    ("scene-perf-1360x824.png", shot_paths["editor-edit-1360x824.png"], (1360, 824)),
                    ("scene-perf-960x660.png", shot_paths["editor-edit-960x660.png"], (960, 660)),
                ],
                ".perf-shots-stage-",
            )

        if save_ref_plan is not None:
            ref_payload: list[tuple[str, bytes | Path, tuple[int, int] | None]] = [
                (shot_name, shot_paths[shot_name], (exp_w, exp_h))
                for _, _, shot_name, exp_w, exp_h in RUN_SPECS
            ]
            ref_payload.append(
                ("metrics.json", (json.dumps(results, indent=2, allow_nan=False) + "\n").encode("utf-8"), None)
            )
            _publish_bundle_atomic(
                save_ref_plan[0], save_ref_plan[2], ref_payload, ".perf-ref-stage-"
            )

        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], {"results": results, "pae": pae_report})

        for key, d in results.items():
            print(
                f"{key}: draws={d['draw_calls_p50']}/{d['draw_calls_p95']} "
                f"cpu_p50/p95={d['cpu_p50_us']}/{d['cpu_p95_us']}us "
                f"(step={d['step_p50_us']}/{d['step_p95_us']} draw={d['draw_p50_us']}/{d['draw_p95_us']}) "
                f"present_p50/p95={d['present_p50_us']}/{d['present_p95_us']}us "
                f"alloc_p50/p95={d['alloc_p50']}/{d['alloc_p95']} "
                f"realloc_p50/p95={d['realloc_p50']}/{d['realloc_p95']} "
                f"(m={d['malloc_sum']} c={d['calloc_sum']} r={d['realloc_sum']} f={d['free_sum']} "
                f"step_a={d['step_alloc_sum']} draw_a={d['draw_alloc_sum']} pres_a={d['present_alloc_sum']}) "
                f"rss={d['rss_before_mb']}->{d['rss_after_mb']}MB "
                f"life={d['lifetime_destroyed']}/{d['lifetime_expected']} "
                f"clipped={d['clipped']} hash={d['state_hash']}"
            )
        if pae_report:
            pae_str = " ".join(f"{k}={v:.0f}" for k, v in pae_report.items())
            print(f"FRAME_PERF_PARITY_OK {pae_str}")
        print(
            f"FRAME_PERF_ALL_OK editor_player_hash={ep['state_hash']} "
            f"score={ep['score']} probe={ep['probe']}"
        )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, TimeoutError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
