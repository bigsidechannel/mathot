"""#82: Oyun güncellemesinde 3 eski ilerleme kaydı, bozuk kayıt ayırma, yedekle dönüş ve iki platform uyumluluğu testi."""
import argparse
import errno
import hashlib
import json
import math
import os
from pathlib import Path
import platform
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
SAVE_HEADER_RE = re.compile(r"^mathot-save-v([1-9][0-9]*)$")
CHECKSUM_RE = re.compile(r"^checksum=([0-9a-f]{16})$")
KEY_RE = re.compile(r"^[a-z_][a-z0-9_]*$")
UINT_RE = re.compile(r"^[0-9]+$")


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


def _validate_executable(raw: Path | str, label: str) -> Path:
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


def _validate_png_file(path: Path, expected_w: int, expected_h: int) -> None:
    data = path.read_bytes()
    if len(data) <= 33 or not data.startswith(PNG_SIGNATURE):
        raise ValueError(f"PNG imzası geçersiz: {path}")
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
            raise ValueError(f"PNG parçası kesik: {path}")
        payload = data[p_start:p_end]
        (crc_got,) = struct.unpack_from(">I", data, p_end)
        if crc_got != (zlib.crc32(ctype + payload) & 0xFFFFFFFF):
            raise ValueError(f"PNG CRC32 uyuşmuyor: {path}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"PNG IHDR geçersiz: {path}")
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if (w, h) != (expected_w, expected_h) or bit_depth != 8 or color_type != 6 or comp != 0 or filt != 0 or interlace != 0:
                raise ValueError(f"PNG biçimi geçersiz: {path}")
            ihdr_seen = True
        elif ctype == b"IDAT" and length > 0:
            idat_parts.append(payload)
        elif ctype == b"IEND":
            if length != 0:
                raise ValueError(f"PNG IEND geçersiz: {path}")
            offset = crc_end
            iend_seen = True
            break
        offset = crc_end
    if not ihdr_seen or not iend_seen or offset != len(data) or not idat_parts:
        raise ValueError(f"PNG yapısı eksik: {path}")
    if not zlib.decompress(b"".join(idat_parts)):
        raise ValueError(f"PNG piksel verisi boş: {path}")


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def f32_hex(val: float) -> str:
    if isinstance(val, bool) or not isinstance(val, (int, float)) or not math.isfinite(float(val)):
        raise ValueError(f"Geçersiz float değeri: {val!r}")
    return f"{struct.unpack('>I', struct.pack('>f', float(val)))[0]:08x}"


def write_png_rgba(path: Path, rgba: tuple[int, int, int, int], size: int = 16) -> None:
    if isinstance(size, bool) or not isinstance(size, int) or size <= 0:
        raise ValueError(f"Geçersiz PNG boyutu: {size!r}")
    if not isinstance(rgba, tuple) or len(rgba) != 4 or any(isinstance(c, bool) or not isinstance(c, int) or not (0 <= c <= 255) for c in rgba):
        raise ValueError(f"Geçersiz RGBA değeri: {rgba!r}")

    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    row = b"\x00" + bytes(rgba) * size
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    png = (
        PNG_SIGNATURE
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(row * size))
        + chunk(b"IEND", b"")
    )
    _write_bytes_atomic(path, png)
    _validate_png_file(path, size, size)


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


def run_legacy_player_check(player: Path) -> dict[str, int]:
    player_resolved = _validate_executable(player, "--player")
    with tempfile.TemporaryDirectory(prefix="mathot_legacy_proj_") as td:
        pdir = Path(td)
        write_png_rgba(pdir / "assets" / "hero.png", (66, 178, 244, 255))
        write_png_rgba(pdir / "assets" / "coin.png", (255, 220, 80, 255))

        proj_body = b"name=LegacyCompat\nengine=1.40.0\nmain_scene=scenes/main.mtscene\n"
        _write_bytes_atomic(
            pdir / "project.mtproj",
            f"mathot-project-v1\nchecksum={fnv1a_64(proj_body)}\n".encode("utf-8") + proj_body,
        )
        sc_dir = pdir / "scenes"
        sc_dir.mkdir(parents=True, exist_ok=True)
        sc = sc_dir / "main.mtscene"
        sc_body = (
            f"1|0|{f32_hex(-2.0)}|{f32_hex(0.0)}|{f32_hex(0.0)}|{f32_hex(1.0)}|{f32_hex(1.0)}|1|Hero|assets/hero.png\n"
            f"2|0|{f32_hex(0.0)}|{f32_hex(0.0)}|{f32_hex(0.0)}|{f32_hex(1.0)}|{f32_hex(1.0)}|1|Coin|assets/coin.png\n"
        ).encode("utf-8")
        _write_bytes_atomic(
            sc,
            f"mathot-scene-v1\nchecksum={fnv1a_64(sc_body)}\n".encode("utf-8") + sc_body,
        )

        # Pre-D2.2 14-column .physics
        _write_bytes_atomic(
            Path(str(sc) + ".physics"),
            (
                "mathot-physics-v1\n"
                "collider|1|1|1|0|0.0|0.0|1.0|1.0|0.5|0.0|0.2|0.0|1|1\n"
            ).encode("utf-8"),
        )
        # Pre-D3.1 .timeline (no event| lines)
        _write_bytes_atomic(
            Path(str(sc) + ".timeline"),
            "mathot-timeline-v1\nitems=1\nnode|2|1000|1\nkey|0|0|0.00000|0\n".encode("utf-8"),
        )
        # Pre-D3.2 .audio (no duck= line)
        _write_bytes_atomic(
            Path(str(sc) + ".audio"),
            "mathot-audio-v1\nbus=0 0.800 0 0\n".encode("utf-8"),
        )
        # Pre-D3.3 .ui (no locale/text_scale/loc lines)
        _write_bytes_atomic(
            Path(str(sc) + ".ui"),
            (
                "mathot-ui-v1\ncount=1\n"
                "widget=1|0|1|0|18.00|58.00|140.00|24.00|0.00|100.00|141A26|E6EDF7|1|0|Lbl||Legacy\n"
            ).encode("utf-8"),
        )
        # .rules (v1 checksum): MOVE right, ADD_SCORE, COLLECT
        rules_body = (
            "rule|0|0|1|1|6.0000|0|\n"
            "rule|1|3|1|2|0.0000|0|\n"
            "rule|1|4|1|2|0.0000|0|\n"
        ).encode("utf-8")
        _write_bytes_atomic(
            Path(str(sc) + ".rules"),
            f"mathot-rules-v1\nchecksum={fnv1a_64(rules_body)}\n".encode("utf-8") + rules_body,
        )
        # Intentionally omit .ai (pre-D4.2 project)
        run_env = {**os.environ, "SDL_AUDIO_DRIVER": os.environ.get("SDL_AUDIO_DRIVER", "dummy")}
        res = subprocess.run(
            [str(player_resolved), "--project", str(pdir), "--smoke-frames", "35", "--test-right"],
            env=run_env,
            capture_output=True,
            text=True,
            timeout=30,
            check=False,
        )
        if res.returncode != 0:
            raise RuntimeError(f"Eski proje oynatıcıda açılmadı (rc={res.returncode}):\n{res.stdout}\n{res.stderr}")
        kv = parse_kv_line(res.stdout, "PLAYER_PROJECT_OK")
        metrics: dict[str, int] = {}
        for k in ("nodes", "rules", "frames", "score"):
            raw_v = kv.get(k, "")
            if not UINT_RE.fullmatch(raw_v):
                raise RuntimeError(f"PLAYER_PROJECT_OK {k} geçersiz: {raw_v!r}")
            metrics[k] = int(raw_v)
        if metrics["nodes"] < 1 or metrics["rules"] != 3 or metrics["frames"] != 35 or metrics["score"] != 10:
            raise RuntimeError(f"PLAYER_PROJECT_OK beklenen değerlerle uyuşmuyor: {metrics}")
        return metrics


def write_save(path: Path, ver: int, level: int, score: int, inv: str) -> None:
    for name, val, min_v in (("ver", ver, 1), ("level", level, 0), ("score", score, 0)):
        if isinstance(val, bool) or not isinstance(val, int) or val < min_v:
            raise ValueError(f"Geçersiz {name} değeri: {val!r}")
    if not isinstance(inv, str) or any(ch in inv for ch in ("\x00", "\r", "\n")):
        raise ValueError(f"Geçersiz inventory değeri: {inv!r}")
    body = f"level={level}\nscore={score}\ninventory={inv}\n".encode("utf-8")
    out = f"mathot-save-v{ver}\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    _write_bytes_atomic(path, out)


def read_save(path: Path, max_ver: int) -> dict | None:
    if isinstance(max_ver, bool) or not isinstance(max_ver, int) or max_ver < 1:
        raise ValueError(f"Geçersiz max_ver değeri: {max_ver!r}")
    st = os.lstat(path)
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode):
        raise ValueError(f"Kayıt dosyası sembolik bağlantı veya normal olmayan dosya: {path}")
    raw = path.read_bytes()
    if not raw or b"\r" in raw or b"\x00" in raw or not raw.endswith(b"\n"):
        return None
    parts = raw.split(b"\n", 2)
    if len(parts) != 3:
        return None
    hdr0_b, hdr1_b, body = parts
    if not body:
        return None
    try:
        hdr0 = hdr0_b.decode("utf-8", errors="strict")
        hdr1 = hdr1_b.decode("utf-8", errors="strict")
        body_text = body.decode("utf-8", errors="strict")
    except UnicodeDecodeError:
        return None
    m_ver = SAVE_HEADER_RE.fullmatch(hdr0)
    m_chk = CHECKSUM_RE.fullmatch(hdr1)
    if not m_ver or not m_chk:
        return None
    ver = int(m_ver.group(1))
    if ver < 1 or ver > max_ver:
        return None
    if fnv1a_64(body) != m_chk.group(1):
        return None
    kv: dict[str, str] = {}
    for ln in body_text[:-1].split("\n"):
        if "=" not in ln:
            return None
        k, v = ln.split("=", 1)
        if not KEY_RE.fullmatch(k) or k in kv:
            return None
        kv[k] = v
    if not {"level", "score", "inventory"} <= set(kv):
        return None
    if not UINT_RE.fullmatch(kv["level"]) or not UINT_RE.fullmatch(kv["score"]):
        return None
    return {
        "ver": ver,
        "level": int(kv["level"]),
        "score": int(kv["score"]),
        "inventory": kv["inventory"],
    }


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument(
        "--player",
        default=None,
        help="İsteğe bağlı mathot-player yolu (gerçek eski proje yükleme doğrulaması).",
    )
    parser.add_argument("--json-out", default=None, help="Doğrulama özetini JSON olarak yaz")
    parser.add_argument("--repo-root", default=None, help="İsteğe bağlı depo kökü")
    args = parser.parse_args(argv)

    repo_root = _validate_repo_root(args.repo_root)
    player: Path | None = None
    forbidden: set[Path] = set()
    if args.player is not None:
        player = _validate_executable(args.player, "--player")
        forbidden.add(player)

    json_out_plan: tuple[Path, Path] | None = None
    if args.json_out is not None:
        json_out_plan = _validate_json_out(args.json_out, "--json-out", repo_root, forbidden)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        saves = root / "saves"
        bak = root / "saves.bak"
        saves.mkdir()

        # 1. Önceki paket (v1) ile 3 farklı ilerleme kaydı üret
        expected = [
            ("slot1.mtsave", 1, 100, "anahtar"),
            ("slot2.mtsave", 2, 450, "anahtar,kalkan"),
            ("slot3.mtsave", 3, 900, "anahtar,kalkan,harita"),
        ]
        orig_hashes: dict[str, str] = {}
        for name, lvl, sc, inv in expected:
            p = saves / name
            write_save(p, 1, lvl, sc, inv)
            orig_hashes[name] = hashlib.sha256(p.read_bytes()).hexdigest()

        # Geçiş öncesi yedek al
        shutil.copytree(saves, bak)

        # 2. Yeni paket (max_ver=2) tüm 3 kayıtta bölüm ve envanteri birebir okur
        for name, lvl, sc, inv in expected:
            got = read_save(saves / name, max_ver=2)
            if not got or got["level"] != lvl or got["score"] != sc or got["inventory"] != inv:
                raise RuntimeError(f"Yeni paket kaydı eşleşmedi: {name} -> {got}")

        # 3. Bozuk kaydı sağlam kayıtlardan ayır
        _write_bytes_atomic(
            saves / "slot4_bozuk.mtsave",
            b"mathot-save-v1\nchecksum=0000000000000000\nlevel=9\n",
        )
        valid, corrupted = [], []
        for p in sorted(saves.glob("*.mtsave")):
            if read_save(p, max_ver=2) is not None:
                valid.append(p.name)
            else:
                corrupted.append(p.name)
        if len(valid) != 3 or corrupted != ["slot4_bozuk.mtsave"]:
            raise RuntimeError(f"Bozuk kayıt ayrımı hatalı: valid={valid} corrupted={corrupted}")

        # 4. Yarım kalan geçişten yedekle dön
        _write_bytes_atomic(saves / "slot2.mtsave.tmp", b"mathot-save-v2\nYARIM")
        _write_bytes_atomic(saves / "slot2.mtsave", b"KESILDI")
        if read_save(saves / "slot2.mtsave", max_ver=2) is not None:
            raise RuntimeError("Kesilmiş kayıt geçerli sayıldı")
        shutil.rmtree(saves)
        shutil.copytree(bak, saves)
        for name, h in orig_hashes.items():
            if hashlib.sha256((saves / name).read_bytes()).hexdigest() != h:
                raise RuntimeError(f"Yedek dönüşü SHA eşleşmedi: {name}")

        # 5. Eski sürüm okuyucu (max_ver=1) özgün kayıtları açar
        for name, lvl, sc, inv in expected:
            got = read_save(saves / name, max_ver=1)
            if not got or got["level"] != lvl or got["inventory"] != inv:
                raise RuntimeError(f"Eski sürüm özgün kaydı açamadı: {name}")

        player_metrics: dict[str, int] | None = None
        extra = ""
        if player is not None:
            player_metrics = run_legacy_player_check(player)
            extra = " legacy_player=1"

        summary = {
            "os": platform.system(),
            "slots": 3,
            "valid": 3,
            "corrupted": 1,
            "rollback": "sha_match",
            "legacy_reopen": 3,
            "orig_hashes": orig_hashes,
            "legacy_player": player is not None,
            "player_metrics": player_metrics,
        }
        if json_out_plan is not None:
            _write_json_atomic(json_out_plan[0], summary)

        print(
            f"update_saves_ok os={summary['os']} slots=3 valid=3 corrupted=1 "
            f"rollback=sha_match legacy_reopen=3{extra}"
        )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, TimeoutError, subprocess.TimeoutExpired) as exc:
        print(f"Hata: {exc}", file=sys.stderr)
        raise SystemExit(1)
