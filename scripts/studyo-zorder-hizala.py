"""#161: Marquee/Shift+Click, grup Move gizmo, 6 ALIGN_NODES, Z-Order ve mathot-player piksel eşliği."""
import argparse
import errno
import math
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
PAK_MAGIC = b"MPAK\x01\x00\x00\x00"
SHOT_SPECS = (
    ("align-zorder-1360x824.png", 1360, 824),
    ("align-zorder-960x660.png", 960, 660),
)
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
    if normalized == "/" or normalized in ("/dev", "/proc", "/sys") or normalized.startswith(("/dev/", "/proc/", "/sys/")):
        return True
    if path == Path("/"):
        return True
    return any(path == sys_root or path.is_relative_to(sys_root) for sys_root in BLOCKED_SYS_ROOTS)


def _fsync_file(path: Path) -> None:
    open_flags = os.O_RDONLY | getattr(os, "O_BINARY", 0)
    fd = os.open(path, open_flags)
    try:
        os.fsync(fd)
    except OSError as exc:
        if exc.errno not in (errno.EINVAL, errno.EBADF, errno.EPERM, errno.EROFS):
            raise
    finally:
        os.close(fd)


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


def _validate_executable(raw: str, label: str) -> Path:
    exe_raw, exe_text = _require_safe_path_str(raw, label)
    if _is_blocked_system_path(exe_raw, exe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {exe_raw}")
    try:
        st = os.lstat(exe_raw)
    except OSError as exc:
        raise ValueError(f"{label} bulunamadı: {exe_raw}") from exc
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"{label} sembolik bağlantı olamaz: {exe_raw}")
    if not stat.S_ISREG(st.st_mode) or st.st_size <= 0:
        raise ValueError(f"{label} geçerli bir normal dosya değil: {exe_raw}")
    if os.name != "nt" and not os.access(exe_raw, os.X_OK):
        raise ValueError(f"{label} çalıştırılabilir değil: {exe_raw}")
    resolved = exe_raw.resolve(strict=True)
    if _is_blocked_system_path(resolved, exe_text):
        raise ValueError(f"Sistem veya aygıt yolu {label} olarak kullanılamaz: {exe_raw}")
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
            width, height, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if width <= 0 or height <= 0:
                raise ValueError(f"PNG boyutları pozitif olmalı: {path}")
            if expected_w is not None and expected_h is not None and (width, height) != (expected_w, expected_h):
                raise ValueError(f"PNG boyutu beklenenden farklı ({width}x{height} != {expected_w}x{expected_h}): {path}")
            if bit_depth != 8 or color_type not in (2, 6) or comp != 0 or filt != 0 or interlace not in (0, 1):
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


def _validate_jpeg_file(path: Path) -> None:
    try:
        st = os.lstat(path)
    except OSError as exc:
        raise ValueError(f"JPEG dosyası bulunamadı: {path}") from exc
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISREG(st.st_mode) or st.st_size <= 32:
        raise ValueError(f"JPEG dosyası geçerli değil: {path}")
    data = path.read_bytes()
    if len(data) <= 32 or not data.startswith(b"\xff\xd8\xff") or b"\xff\xd9" not in data[-64:]:
        raise ValueError(f"JPEG biçimi geçersiz: {path}")


def _validate_repo_root(raw: str | None) -> Path:
    if raw is None:
        root_raw = Path(__file__).resolve().parent.parent
        root_text = str(root_raw)
    else:
        root_raw, root_text = _require_safe_path_str(raw, "Depo kökü")
    if _is_blocked_system_path(root_raw, root_text):
        raise ValueError(f"Sistem veya aygıt yolu depo kökü olamaz: {root_raw}")
    try:
        st = os.lstat(root_raw)
    except OSError as exc:
        raise ValueError(f"Depo kökü bulunamadı: {root_raw}") from exc
    if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
        raise ValueError(f"Depo kökü sembolik bağlantı veya geçersiz: {root_raw}")
    resolved = root_raw.resolve(strict=True)
    if _is_blocked_system_path(resolved, root_text):
        raise ValueError(f"Sistem veya aygıt yolu depo kökü olamaz: {root_raw}")
    return resolved


def _validate_fixture_chain(repo_resolved: Path) -> tuple[Path, Path, Path]:
    cur = repo_resolved
    for seg in ("tests", "fixtures", "images"):
        cur = cur / seg
        try:
            st = os.lstat(cur)
        except OSError as exc:
            raise ValueError(f"Fixture dizini bulunamadı: {cur}") from exc
        if stat.S_ISLNK(st.st_mode) or not stat.S_ISDIR(st.st_mode):
            raise ValueError(f"Fixture dizini sembolik bağlantı veya klasör değil: {cur}")
    red = cur / "red.png"
    green = cur / "green.png"
    blue_jpg = cur / "blue.jpg"
    _validate_png_file(red)
    _validate_png_file(green)
    _validate_jpeg_file(blue_jpg)
    return red.resolve(strict=True), green.resolve(strict=True), blue_jpg.resolve(strict=True)


def _validate_shots_dir(raw: str, repo_resolved: Path, editor: Path, player: Path) -> tuple[Path, Path, bool]:
    shots_raw, shots_text = _require_safe_path_str(raw, "--shots-dir")
    if _is_blocked_system_path(shots_raw, shots_text):
        raise ValueError(f"Sistem veya aygıt yolu --shots-dir olamaz: {shots_raw}")

    abs_raw = shots_raw if shots_raw.is_absolute() else (Path.cwd() / shots_raw)
    parts = abs_raw.parts
    if not parts:
        raise ValueError(f"Geçersiz --shots-dir: {shots_raw}")
    cur = Path(parts[0])
    for part in parts[1:]:
        if part in ("", "."):
            continue
        if part == "..":
            cur = cur.parent
            continue
        cur = cur / part
        if os.path.lexists(cur):
            st = os.lstat(cur)
            if stat.S_ISLNK(st.st_mode):
                raise ValueError(f"Sembolik bağlantı --shots-dir yolunda kullanılamaz: {cur}")
            if not stat.S_ISDIR(st.st_mode):
                raise ValueError(f"--shots-dir yolu veya üst yolu bir klasör değil: {cur}")

    existed_before = os.path.lexists(abs_raw)
    if existed_before:
        resolved = abs_raw.resolve(strict=True)
    else:
        parent = abs_raw
        missing_parts: list[str] = []
        while not os.path.lexists(parent):
            if parent == parent.parent:
                raise ValueError(f"Geçersiz --shots-dir: {shots_raw}")
            missing_parts.append(parent.name)
            parent = parent.parent
        resolved = parent.resolve(strict=True)
        for part in reversed(missing_parts):
            resolved = resolved / part

    if _is_blocked_system_path(resolved, shots_text):
        raise ValueError(f"Sistem veya aygıt yolu --shots-dir olamaz: {shots_raw}")
    if resolved == repo_resolved or any(
        resolved == (repo_resolved / sub) or resolved.is_relative_to(repo_resolved / sub)
        for sub in PROTECTED_REPO_SUBDIRS
    ):
        raise ValueError(f"--shots-dir korumalı depo dizininde olamaz: {resolved}")
    if resolved in (editor, player):
        raise ValueError("--shots-dir ikili dosya yoluyla çakışamaz.")
    if existed_before:
        for name, _, _ in SHOT_SPECS:
            dst = resolved / name
            if os.path.lexists(dst):
                dst_st = os.lstat(dst)
                if stat.S_ISLNK(dst_st.st_mode) or not stat.S_ISREG(dst_st.st_mode):
                    raise ValueError(f"Hedef ekran görüntüsü sembolik bağlantı veya normal olmayan dosya: {dst}")
    return abs_raw, resolved, existed_before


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


def _publish_shots_atomic(
    staged: list[tuple[str, Path, int, int]],
    shots_abs: Path,
    shots_existed: bool,
) -> None:
    created_dirs: list[Path] = []
    if not shots_existed:
        created_dirs = _ensure_dir_tracked(shots_abs)
    try:
        target_dir = shots_abs.resolve(strict=True)
        with tempfile.TemporaryDirectory(prefix=".zorder-stage-", dir=target_dir) as stage_str:
            stage_root = Path(stage_str)
            backup_dir = stage_root / "backup"
            backup_dir.mkdir()
            prepared: list[tuple[str, Path]] = []
            for name, src_path, exp_w, exp_h in staged:
                _validate_png_file(src_path, exp_w, exp_h)
                tmp_dst = stage_root / name
                shutil.copyfile(src_path, tmp_dst)
                _validate_png_file(tmp_dst, exp_w, exp_h)
                _fsync_file(tmp_dst)
                prepared.append((name, tmp_dst))

            had_prev: dict[str, Path] = {}
            for name, _ in prepared:
                dst = target_dir / name
                if os.path.lexists(dst):
                    dst_st = os.lstat(dst)
                    if stat.S_ISLNK(dst_st.st_mode) or not stat.S_ISREG(dst_st.st_mode):
                        raise ValueError(f"Hedef ekran görüntüsü normal dosya değil: {dst}")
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
        for directory in reversed(created_dirs):
            try:
                directory.rmdir()
            except OSError:
                pass
        raise


def parse_kv(stdout: str, prefix: str) -> dict[str, str]:
    for line in stdout.splitlines():
        parts = line.strip().split()
        if parts and parts[0] == prefix:
            out: dict[str, str] = {}
            for tok in parts[1:]:
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    out[k] = v
            return out
    return {}


def center_pixel_rgba(png_path: Path, magick_bin: str = "magick") -> tuple[int, int, int, int]:
    """ImageMagick kullanarak PNG merkez pikselinin 8-bit RGBA değerini okur."""
    png_w, png_h = _validate_png_file(png_path)
    info = subprocess.run(
        [magick_bin, "identify", "-format", "%w %h", str(png_path)],
        capture_output=True,
        text=True,
        check=False,
        timeout=30,
    )
    if info.returncode != 0:
        raise RuntimeError(f"magick identify başarısız: {info.stdout}{info.stderr}")
    tokens = info.stdout.strip().split()
    if len(tokens) != 2 or not all(tok.isascii() and tok.isdigit() for tok in tokens):
        raise RuntimeError(f"Beklenmeyen identify çıktısı: {info.stdout!r}")
    w_i, h_i = int(tokens[0]), int(tokens[1])
    if w_i <= 0 or h_i <= 0 or (w_i, h_i) != (png_w, png_h):
        raise RuntimeError(f"PNG boyutu identify ile uyuşmuyor: {w_i}x{h_i} != {png_w}x{png_h}")
    cx, cy = w_i // 2, h_i // 2
    res = subprocess.run(
        [
            magick_bin,
            str(png_path),
            "-format",
            f"%[pixel:u.p{{{cx},{cy}}}]",
            "info:",
        ],
        capture_output=True,
        text=True,
        check=False,
        timeout=30,
    )
    if res.returncode != 0:
        raise RuntimeError(f"magick piksel okuma başarısız: {res.stdout}{res.stderr}")
    px = res.stdout.strip()
    # Ornek: srgba(255,0,0,1) veya srgb(255,0,0) veya rgb(...)
    if "(" in px and px.endswith(")"):
        inner = px[px.index("(") + 1 : -1]
        raw_parts = [x.strip() for x in inner.split(",")]
        if len(raw_parts) not in (3, 4):
            raise RuntimeError(f"Beklenmeyen piksel bileşen sayısı: {px!r}")
        try:
            vals = [float(x.rstrip("%")) for x in raw_parts]
        except ValueError as exc:
            raise RuntimeError(f"Sayısal olmayan piksel değeri: {px!r}") from exc
        if not all(math.isfinite(v) for v in vals):
            raise RuntimeError(f"Sonlu olmayan piksel değeri: {px!r}")
        if "%" in px:
            vals = [v * 2.55 for v in vals[:3]] + ([vals[3]] if len(vals) > 3 else [1.0])
        r, g, b = int(round(vals[0])), int(round(vals[1])), int(round(vals[2]))
        a = int(round(vals[3] * 255)) if len(vals) > 3 and vals[3] <= 1.0 else (
            int(round(vals[3])) if len(vals) > 3 else 255
        )
        if not all(0 <= ch <= 255 for ch in (r, g, b, a)):
            raise RuntimeError(f"Piksel kanalı aralık dışı: ({r},{g},{b},{a})")
        return (r, g, b, a)
    raise RuntimeError(f"Beklenmeyen piksel bicimi: {px!r}")


def run_suite_mode(
    editor: Path,
    flag: str,
    tag: str,
    proj: Path,
    red: Path,
    green: Path,
    blue: Path,
    shot: Path | None,
    env: dict[str, str],
) -> None:
    cmd = [str(editor), flag, str(proj), str(red), str(green), str(blue)]
    if shot is not None:
        cmd.append(str(shot))
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=90, check=False)
    if res.returncode != 0:
        raise RuntimeError(f"exit={res.returncode}\n{res.stdout}{res.stderr}")
    fields = parse_kv(res.stdout, "ZORDER_ALIGN_OK")
    compact = "1" if "compact" in flag else "0"
    want = {
        "compact": compact,
        "size": tag,
        "marquee": "1",
        "shift_marquee": "1",
        "shift_click": "1",
        "group_gizmo": "1",
        "snap": "1",
        "parent_child": "1",
        "undo_redo": "1",
        "cancel_play": "1",
        "align_6": "1",
        "zorder_ui": "1",
        "min_splitters": "1",
        "clipped": "0",
        "overlap": "0",
        "shot": "1" if shot is not None else "0",
    }
    bad = [f"{k}:{fields.get(k)!r}!={v!r}" for k, v in want.items() if fields.get(k) != v]
    order_val = fields.get("order", "")
    order_parts = order_val.split(",") if order_val else []
    order_ok = bool(order_parts) and all(p and p.isascii() and p.isdigit() for p in order_parts)
    if bad or not order_ok:
        raise RuntimeError(f"ZORDER_ALIGN_OK hatasi: {bad}\n{res.stdout}{res.stderr}")
    print(res.stdout.strip())
    if shot is not None:
        w_s, h_s = tag.split("x", 1)
        _validate_png_file(shot, int(w_s), int(h_s))

    def check_reopen(primary: int, group: str) -> None:
        reopen = subprocess.run(
            [str(editor), "--test-zorder-align-reopen", str(proj / "project.mtproj"), order_val],
            env=env,
            capture_output=True,
            text=True,
            timeout=60,
            check=False,
        )
        got = parse_kv(reopen.stdout, "ZORDER_ALIGN_REOPEN_OK")
        if reopen.returncode or got.get("primary") != str(primary) or got.get("group") != group:
            raise RuntimeError(f"Beklenen seçim {primary}/{group}\n{reopen.stdout}{reopen.stderr}")
        print(reopen.stdout.strip())

    if compact == "1":
        check_reopen(3, "-")
        return
    check_reopen(1, "1,2,3")
    selection = proj / "scenes/main.mtscene.selection"
    # Yalnız geçici proje değişir. Oyuncuya editör seçimi taşınmamalı.
    pak = proj.parent / "selection.pak"
    pack_res = subprocess.run(
        [str(editor), "--pack-pak", str(proj), str(pak)],
        env=env,
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
    )
    if pack_res.returncode != 0:
        raise RuntimeError(f"--pack-pak başarısız: {pack_res.stdout}{pack_res.stderr}")
    if not os.path.lexists(pak):
        raise RuntimeError("Paket üretilemedi.")
    pak_st = os.lstat(pak)
    if stat.S_ISLNK(pak_st.st_mode) or not stat.S_ISREG(pak_st.st_mode):
        raise RuntimeError("Paket normal dosya değil.")
    data = pak.read_bytes()
    if len(data) < 16 or not data.startswith(PAK_MAGIC) or b"main.mtscene" not in data or b".mtscene.selection" in data:
        raise RuntimeError("Paketin sahne veya seçim içeriği hatalı.")
    header = b"mathot-selection-v1\n"
    selection.write_bytes(header + b"3\n3\n1\n2\n3\n")
    check_reopen(3, "1,2,3")
    selection.write_bytes(header + b"0\n0\n")
    check_reopen(0, "-")
    # Kilitli 5, gizli 6 ve silinmiş 99 atlanır. Liste sırası korunur.
    selection.write_bytes(header + b"99\n5\n5\n3\n99\n6\n1\n")
    check_reopen(3, "3,1")
    for bad_sel in (b"1\n2\n1\n", b"1\n2\n1\n1\n", b"18446744073709551616\n0\n", b"1\n0\nx"):
        selection.write_bytes(header + bad_sel)
        check_reopen(2, "-")
    selection.write_bytes(b"mathot-selection-v2\n3\n0\n")
    check_reopen(2, "-")
    selection.unlink()
    check_reopen(2, "-")


def run_player_parity(
    editor: Path,
    player: Path,
    root: Path,
    red: Path,
    green: Path,
    env: dict[str, str],
    magick_bin: str = "magick",
) -> None:
    for order, top in ((0, "green"), (1, "red")):
        proj = root / f"parity_{order}"
        save = subprocess.run(
            [
                str(editor),
                "--test-zorder-align-parity",
                str(proj),
                str(red),
                str(green),
                str(order),
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=60,
            check=False,
        )
        if save.returncode != 0 or f"ZORDER_PARITY_SAVED order={order} top={top}" not in save.stdout:
            raise RuntimeError(save.stdout + save.stderr)
        print(save.stdout.strip())

        trace = root / f"parity_{order}.trace"
        shot = root / f"parity_{order}.png"
        play = subprocess.run(
            [
                str(player),
                "--project",
                str(proj),
                "--smoke-frames",
                "2",
                "--anim-trace",
                str(trace),
                str(shot),
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=60,
            check=False,
        )
        if play.returncode != 0:
            raise RuntimeError(play.stdout + play.stderr)
        _validate_png_file(shot)
        r, g, b, a = center_pixel_rgba(shot, magick_bin)
        print(f"PLAYER_ZORDER_PIXEL order={order} expected_top={top} rgba=({r},{g},{b},{a})")
        if top == "green" and not (g >= 100 and r < 40 and b < 40 and a > 200):
            raise RuntimeError(f"Beklenen ust sprite green, gercek rgba=({r},{g},{b},{a})")
        if top == "red" and not (r > 180 and g < 40 and b < 40 and a > 200):
            raise RuntimeError(f"Beklenen ust sprite red, gercek rgba=({r},{g},{b},{a})")


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(
        description="#161 Marquee, coklu hizalama, gorsel Z-Order ve oyuncu piksel esligi."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("player", help="mathot-player ikili yolu")
    parser.add_argument("--shots-dir", default=None, help="En fazla 2 PNG (1360x824 ve 960x660) dizini")
    parser.add_argument("--repo-root", default=None, help="Fixture içeren depo kökü")
    args = parser.parse_args(argv)

    try:
        editor = _validate_executable(args.editor, "mathot-editor")
        player = _validate_executable(args.player, "mathot-player")
        if editor == player:
            raise ValueError("editor ve player aynı ikili olamaz.")
        repo = _validate_repo_root(args.repo_root)
        red, green, blue_jpg = _validate_fixture_chain(repo)
        magick_bin = shutil.which("magick")
        if magick_bin is None:
            raise ValueError("ImageMagick (magick) bulunamadı.")

        shots_abs: Path | None = None
        shots_existed = False
        if args.shots_dir is not None:
            shots_abs, _, shots_existed = _validate_shots_dir(args.shots_dir, repo, editor, player)

        env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
        staged_shots: list[tuple[str, Path, int, int]] = []
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            # Editörün sprite rafı PNG okur. Kaynak JPEG değişmeden kalır.
            blue = root / "blue.png"
            conv = subprocess.run(
                [magick_bin, str(blue_jpg), "PNG24:" + str(blue)],
                capture_output=True,
                text=True,
                check=False,
                timeout=30,
            )
            if conv.returncode != 0:
                raise RuntimeError(f"blue.jpg dönüşümü başarısız: {conv.stdout}{conv.stderr}")
            _validate_png_file(blue)

            stage_dir = root / "stage_shots"
            if shots_abs is not None:
                stage_dir.mkdir()
                s1 = stage_dir / SHOT_SPECS[0][0]
                s2 = stage_dir / SHOT_SPECS[1][0]
            else:
                s1 = None
                s2 = None

            run_suite_mode(
                editor,
                "--test-zorder-align",
                "1360x824",
                root / "proj_normal",
                red,
                green,
                blue,
                s1,
                env,
            )
            if s1 is not None:
                staged_shots.append((SHOT_SPECS[0][0], s1, SHOT_SPECS[0][1], SHOT_SPECS[0][2]))
            run_suite_mode(
                editor,
                "--test-zorder-align-compact",
                "960x660",
                root / "proj_compact",
                red,
                green,
                blue,
                s2,
                env,
            )
            if s2 is not None:
                staged_shots.append((SHOT_SPECS[1][0], s2, SHOT_SPECS[1][1], SHOT_SPECS[1][2]))
            run_player_parity(editor, player, root, red, green, env, magick_bin)

            if shots_abs is not None:
                if len(staged_shots) != 2:
                    raise RuntimeError(f"Tam 2 PNG bekleniyordu, uretilen={len(staged_shots)}")
                _publish_shots_atomic(staged_shots, shots_abs, shots_existed)

        print(f"ZORDER_ALIGN_ALL_OK shots_count={len(staged_shots)} player_parity=1")
        return 0
    except (ValueError, RuntimeError, OSError, subprocess.SubprocessError) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1


if __name__ == "__main__":
    sys.exit(main())
