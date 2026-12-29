"""Atölyenin özgün örnek çizimlerini ve Türkçe yazı levhasını üret."""
import argparse
import errno
import math
import os
from pathlib import Path
import random
import shutil
import stat
import struct
import tempfile
import zlib

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
EXPECTED_SPECS: dict[str, tuple[int, int]] = {
    "valley": (1600, 1200),
    "ground": (780, 290),
    "ledge": (400, 230),
    "pine": (240, 340),
    "goal": (180, 220),
    "player": (200, 210),
    "box": (180, 180),
    "type": (384, 624),
    "icons": (576, 24),
}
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


def _replace_atomic(src: Path, dst: Path) -> None:
    os.replace(src, dst)


def _validate_png_file(path: Path, expected_w: int, expected_h: int) -> None:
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
    idat_parts: list[bytes] = []
    ihdr_seen = False
    iend_seen = False
    while offset + 12 <= len(data):
        (length,) = struct.unpack_from(">I", data, offset)
        ctype = data[offset + 4 : offset + 8]
        payload_start = offset + 8
        payload_end = payload_start + length
        crc_end = payload_end + 4
        if crc_end > len(data):
            raise ValueError(f"PNG parçası kesik: {path}")
        payload = data[payload_start:payload_end]
        (crc_got,) = struct.unpack_from(">I", data, payload_end)
        crc_exp = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        if crc_got != crc_exp:
            raise ValueError(f"PNG CRC32 uyuşmuyor: {path}")
        if not ihdr_seen:
            if ctype != b"IHDR" or length != 13:
                raise ValueError(f"PNG IHDR başlığı geçersiz: {path}")
            w, h, bit_depth, color_type, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if (w, h) != (expected_w, expected_h):
                raise ValueError(f"PNG boyutu beklenenden farklı ({w}x{h} != {expected_w}x{expected_h}): {path}")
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


def _validate_output_dir(output_dir: Path | str | None) -> tuple[Path, Path, bool]:
    if output_dir is None:
        out_raw = Path(__file__).resolve().parents[1] / "assets" / "editor"
        out_text = str(out_raw)
    else:
        out_raw, out_text = _require_safe_path_str(output_dir, "Çıktı dizini")
    if _is_blocked_system_path(out_raw, out_text):
        raise ValueError(f"Sistem veya aygıt yolu çıktı olarak kullanılamaz: {out_raw}")

    abs_raw = out_raw if out_raw.is_absolute() else (Path.cwd() / out_raw)
    parts = abs_raw.parts
    if not parts:
        raise ValueError(f"Geçersiz çıktı dizini: {out_raw}")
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
                raise ValueError(f"Sembolik bağlantı çıktı yolu olarak kullanılamaz: {cur}")
            if not stat.S_ISDIR(st.st_mode):
                raise ValueError(f"Çıktı yolu veya üst yolu bir klasör değil: {cur}")

    existed_before = os.path.lexists(abs_raw)
    if existed_before:
        resolved = abs_raw.resolve(strict=True)
        if _is_blocked_system_path(resolved, out_text):
            raise ValueError(f"Sistem veya aygıt yolu çıktı olarak kullanılamaz: {out_raw}")
        for name in EXPECTED_SPECS:
            dst = resolved / f"{name}.png"
            if os.path.lexists(dst):
                dst_st = os.lstat(dst)
                if stat.S_ISLNK(dst_st.st_mode) or not stat.S_ISREG(dst_st.st_mode):
                    raise ValueError(f"Hedef PNG sembolik bağlantı veya normal olmayan dosya: {dst}")
        return abs_raw, resolved, True

    parent = abs_raw
    missing_parts: list[str] = []
    while not os.path.lexists(parent):
        if parent == parent.parent:
            raise ValueError(f"Geçersiz çıktı dizini: {out_raw}")
        missing_parts.append(parent.name)
        parent = parent.parent
    parent_resolved = parent.resolve(strict=True)
    resolved_target = parent_resolved
    for part in reversed(missing_parts):
        resolved_target = resolved_target / part
    if _is_blocked_system_path(resolved_target, out_text):
        raise ValueError(f"Sistem veya aygıt yolu çıktı olarak kullanılamaz: {out_raw}")
    return abs_raw, resolved_target, False


def _ensure_output_dir(abs_raw: Path) -> list[Path]:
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


def _check_cairo_status(surface, label: str) -> None:
    if hasattr(surface, "status"):
        code = surface.status()
        if code != 0:
            raise ValueError(f"Cairo yüzeyi hatalı ({label}): status={code}")


def generate_editor_art(output_dir: Path | str | None = None, *, cairo_module=None) -> list[Path]:
    abs_raw, resolved_hint, existed_before = _validate_output_dir(output_dir)

    if cairo_module is None:
        try:
            import cairo as cairo_mod
        except ImportError as exc:
            raise ValueError("pycairo (cairo) modülü bulunamadı.") from exc
        if cairo_mod is None:
            raise ValueError("pycairo (cairo) modülü bulunamadı.")
    else:
        cairo_mod = cairo_module

    cairo = cairo_mod
    created_dirs: list[Path] = []
    if not existed_before:
        created_dirs = _ensure_output_dir(abs_raw)
    try:
        out_resolved = abs_raw.resolve(strict=True) if not existed_before else resolved_hint
        rng = random.Random(728)
        rand = rng.uniform
        surface = None
        c = None
        saved_names: list[str] = []

        with tempfile.TemporaryDirectory(prefix=".editor-art-stage-", dir=out_resolved) as stage_str:
            stage_dir = Path(stage_str)

            def canvas(w, h):
                nonlocal surface, c
                surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
                _check_cairo_status(surface, f"canvas {w}x{h}")
                c = cairo.Context(surface)

            def save(name):
                if name not in EXPECTED_SPECS or name in saved_names:
                    raise ValueError(f"Beklenmeyen veya yinelenen çizim adı: {name}")
                _check_cairo_status(surface, f"pre-save {name}")
                target = stage_dir / f"{name}.png"
                surface.write_to_png(str(target))
                _check_cairo_status(surface, f"post-save {name}")
                exp_w, exp_h = EXPECTED_SPECS[name]
                _validate_png_file(target, exp_w, exp_h)
                _fsync_file(target)
                saved_names.append(name)

            def rgb(hexcode):
                return tuple(((hexcode >> n) & 255) / 255 for n in (16, 8, 0))

            def ink(col, alpha=1):
                c.set_source_rgba(*rgb(col), alpha)

            def grad(top, bottom, *cols):
                g = cairo.LinearGradient(0, top, 0, bottom)
                for i, col in enumerate(cols):
                    g.add_color_stop_rgb(i / (len(cols) - 1), *rgb(col))
                c.set_source(g)

            def path(points):
                c.move_to(*points[0])
                for p in points[1:]:
                    c.line_to(*p)

            def poly(points, col=None, alpha=1):
                if col is not None:
                    ink(col, alpha)
                path(points)
                c.fill()

            def circle(x, y, r, col=None, alpha=1):
                if col is not None:
                    ink(col, alpha)
                c.arc(x, y, r, 0, math.tau)
                c.fill()

            def glow(x, y, radius, col, power):
                g = cairo.RadialGradient(x, y, 0, x, y, radius)
                for t in range(11):
                    g.add_color_stop_rgba(t / 10, *rgb(col), power * (1 - t / 10) ** 2)
                c.set_source(g)
                circle(x, y, radius)

            def rect(x, y, w, h, r, col=None):
                if col is not None:
                    ink(col)
                for i, (a, b) in enumerate([(x + w - r, y + r), (x + w - r, y + h - r), (x + r, y + h - r), (x + r, y + r)]):
                    c.arc(a, b, r, (i - 1) * math.pi / 2, i * math.pi / 2)
                c.close_path()
                c.fill()

            def pine(x, y, h, col):
                pts = [(x, y - h)]
                for d in [1, -1]:
                    side = []
                    for i in range(1, 8):
                        a = h * i / 8
                        side.extend([(x + d * a * rand(.14, .25), y - h + a), (x + d * a * .075, y - h + a * .88)])
                    side.append((x + d * h * .025, y + h * .06))
                    pts += side if d == 1 else side[::-1]
                poly(pts, col)

            canvas(1600, 1200)
            grad(0, 900, 0x141C49, 0x423C89, 0x9863B0, 0xFD9C90, 0xFFC49B)
            c.paint()
            glow(995, 479, 590, 0xFFD39C, .68)
            for i in range(290):
                x, y = rand(0, 1600), rand(0, 550)
                r = rand(.55, 2)
                circle(x, y, r, 0xFFE6F9, rand(.26, 1))
                if i % 13 == 0:
                    poly([(x - 6, y), (x - 1, y - 1), (x, y - 8), (x + 1, y - 1), (x + 6, y), (x + 1, y + 1), (x, y + 8), (x - 1, y + 1)], 0xFFF9FE, .88)
            for x, y in [(306, 275), (371, 256), (1280, 156)]:
                poly([(x, y), (x + 137, y - 65), (x + 5, y + 1)], 0xFFF3DF, .6)
                glow(x, y, 12, 0xFFDDDC, .7)
            glow(1004, 474, 310, 0xFFCA87, .88)
            grad(340, 608, 0xFFF6CF, 0xFFB07D)
            circle(1004, 474, 134)
            for i in range(46):
                x, y = rand(0, 1600), rand(300, 650)
                w = rand(45, 360)
                pts = [(x - w / 2, y)]
                for j in range(1, 10):
                    pts.append((x + w * (j / 10 - .5), y - math.sin(j * math.pi / 10) * rand(.005, .079) * w))
                pts.extend([(x + w * .64, y), (x + w * .14, y + 5)])
                poly(pts, 0xFFB0AC if i % 3 else 0xFFE3AF, rand(.24, .52))
            for band, (col, base) in enumerate([(0x9F6197, 520), (0x795595, 637), (0x594486, 725), (0x3E3974, 803), (0x282958, 906), (0x161D43, 1020)]):
                ridge = []
                for i in range(0, 1605, 4):
                    y = base + 130 * math.sin(i / 490 - .25) + 58 * math.sin(i / 137 + band * 3) + 27 * math.sin(i / 46 + band) + rand(-6, 6)
                    ridge.append((i, y))
                poly(ridge + [(1600, 1200), (0, 1200)], col)
                if band >= 2:
                    for x, y in ridge[::2]:
                        pine(x, y + 8, rand(9, 14 + band ** 3), col)
                g = cairo.LinearGradient(0, base, 0, base + 220)
                g.add_color_stop_rgba(0, 1, .64, .8, 0)
                g.add_color_stop_rgba(1, .94, .54, .85, .31 if band < 4 else .065)
                c.set_source(g)
                c.paint()
            for i in range(65):
                x, y = rand(0, 1600), rand(660, 1200)
                glow(x, y, 14, 0xFFAF62, .53)
                circle(x, y, rand(1, 3), 0xFFE1A3)
            save('valley')

            for name, w, h in [('ground', 780, 290), ('ledge', 400, 230)]:
                canvas(w, h)
                for x in range(15, w - 10, 17):
                    length = (1 - abs(2 * x / w - 1) ** 1.7) * rand(.47, .96) * h
                    y = 44 + length * .84
                    poly([(x - 21, 42), (x + 31, 45), (x + 15, y * .88), (x - 3, y), (x - 14, y * .67)], 0x13213D)
                    poly([(x - 21, 46), (x + 22, 55), (x - 1, y), (x - 16, y * .68)], rng.choice([0x263056, 0x303560, 0x413D6D, 0x202A50]))
                    poly([(x - 16, 52), (x + 18, 54), (x - 6, y * .73)], 0x67709B, .31)
                    if x % 3 == 0:
                        for dy in range(0, int(rand(40, 143)), 10):
                            circle(x + math.sin(dy / 18) * 4, 61 + dy, rand(2, 6), 0x167069)
                for x in range(8, w - 6, 5):
                    y = rand(34, 54)
                    circle(x, y, rand(8, 16), 0x104351)
                    circle(x, y - 7, rand(7, 16), 0x128275)
                    circle(x, 30, rand(7, 12), 0x36BE96)
                    poly([(x - 7, 30), (x + rand(-7, 10), rand(4, 26)), (x + 6, 30)], 0x71EDA7)
                    circle(x, 25, rand(2, 6), 0x9EF6A3)
                    if rng.random() < .11:
                        circle(x, 17, rand(2, 5), 0xFFF4AA)
                save(name)

            canvas(240, 340)
            for x, h in [(67, 237), (173, 198), (119, 325)]:
                pine(x, 334, h, 0x142343)
                pine(x - 2, 315, h * .93, 0x165365)
                pine(x - 3, 296, h * .85, 0x208577)
                pine(x - 5, 214, h * .58, 0x43B99B)
            save('pine')
            canvas(180, 220)
            glow(90, 105, 89, 0xFFCF45, .94)
            for x, y, r in [(90, 93, 47), (39, 151, 18), (145, 146, 15)]:
                poly([(x - r, y), (x, y - r * 1.55), (x + r, y), (x, y + r * 1.5)], 0xFFEF9C)
                poly([(x - r, y), (x, y - r * .48), (x + r, y), (x, y + r * 1.5)], 0xFF9317)
                poly([(x, y - r * .48), (x + r, y), (x, y + r * 1.5)], 0xE55A29)
                poly([(x - r, y), (x, y - r * 1.55), (x, y - r * .48)], 0xFFFFFF)
                poly([(x - r * .39, y), (x, y - r * .48), (x + r * .39, y), (x, y + r * .66)], 0xFFE450)
            save('goal')
            canvas(200, 210)
            for x in [58, 142]:
                rect(x - 19, 160, 38, 36, 13, 0x112444)
                rect(x - 18, 161, 36, 21, 9, 0x9EBABF)
            for x in [31, 169]:
                rect(x - 19, 119, 38, 54, 18, 0x182343)
                rect(x - 14, 121, 28, 39, 14, 0xFFF3C9)
            rect(50, 100, 100, 78, 22, 0x192643)
            rect(58, 102, 84, 62, 19, 0xD4DDE2)
            rect(69, 116, 64, 37, 11, 0x29627C)
            rect(81, 133, 37, 9, 4, 0x51FFE9)
            rect(95, 14, 10, 29, 4, 0x142742)
            circle(100, 14, 12, 0x24FFD8)
            rect(14, 32, 172, 100, 36, 0x12213C)
            grad(37, 126, 0xFFFEE4, 0xA7BFD9)
            rect(20, 37, 160, 88, 33)
            rect(37, 53, 134, 64, 26, 0x18213B)
            rect(42, 57, 124, 40, 18, 0x213556)
            for x in [78, 131]:
                glow(x, 83, 32, 0x2BFFDE, .45)
                rect(x - 7, 68, 14, 29, 7, 0x60FFED)
            rect(33, 118, 134, 15, 7, 0xFF7846)
            poly([(60, 121), (19, 131), (4, 156), (37, 145)], 0xFF6834)
            save('player')
            canvas(180, 180)
            for i in range(3):
                rect(6 + i * 5, 6 + i * 5, 168 - i * 10, 168 - i * 10, 15, [0x301D35, 0x87402C, 0xE19951][i])
            for i in range(4):
                rect(24 + i * 34, 22, 28, 135, 2, 0xAE572B)
            for i in range(2):
                poly([(20, 21), (39, 21), (161, 143), (161, 160), (142, 160), (20, 38)], 0xF3BC69)
                c.translate(180, 0)
                c.rotate(math.pi / 2)
            save('box')

            # 16 × 8 hücre. İlk satırdaki alfa değeri glif ilerlemesini taşır.
            chars = ''.join(chr(i) for i in range(32, 127)) + 'çğıöşüÇĞİÖŞÜ°×·…'
            canvas(16 * 24, 8 * 26 * 3)
            for group, (size, weight) in enumerate([(14, 0), (14, 1), (19, 1)]):
                c.select_font_face('Liberation Sans', 0, weight)
                c.set_font_size(size)
                for i, ch in enumerate(chars):
                    x, y = i % 16 * 24, (i // 16 + group * 8) * 26
                    ink(0xFFFFFF)
                    c.move_to(x + 1, y + 18)
                    c.show_text(ch)
                    ink(0xFFFFFF, c.text_extents(ch).x_advance / 255)
                    c.rectangle(x, y, 1, 1)
                    c.fill()
            save('type')

            # Araç simgeleri, her biri 24 × 24 piksel.
            canvas(24 * 24, 24)
            icons = [
                ['4 12 12 12 20 12', '12 4 12 20'],
                ['9 5 3 11 9 17', '4 11 15 11 18 12 20 15 20 19'],
                ['15 5 21 11 15 17', '20 11 9 11 6 12 4 15 4 19'],
                ['4 4 20 4 20 20 4 20 4 4', '4 12 20 12', '12 4 12 20'],
                ['!6 4 20 12 6 20'],
                ['4 4 16 4 20 8 20 20 4 20 4 4', '8 4 8 10 15 10 15 4', '8 20 8 14 16 14 16 20'],
                ['3 18 3 5 10 5 12 8 20 8 20 11', '3 19 7 11 22 11 19 19 3 19'],
                ['12 3 22 8 12 13 2 8 12 3', '2 12 12 17 22 12', '2 16 12 21 22 16'],
                ['2 12 6 7 12 5 18 7 22 12 18 17 12 19 6 17 2 12', '@12 12 3'],
                ['!4 3 20 12 13 13 10 21'],
                ['4 4 10 4 10 10 4 10 4 4', '14 4 20 4 20 10 14 10 14 4', '4 14 10 14 10 20 4 20 4 14', '14 14 20 14 20 20 14 20 14 14'],
                ['12 2 20 6 20 14 17 18 12 22 7 18 4 14 4 6 12 2'],
                ['12 3 12 21', '3 12 21 12', '9 6 12 3 15 6', '9 18 12 21 15 18', '6 9 3 12 6 15', '18 9 21 12 18 15'],
                ['4 4 20 4 20 20 4 20 4 4', '4 17 10 11 15 16 17 14 20 17', '@15 9 1'],
                ['9 17 9 6 19 4 19 15', '@6 17 3', '@16 15 3'],
                ['5 6 19 6', '5 12 19 12', '5 18 19 18', '9 4 9 8', '15 10 15 14', '11 16 11 20'],
                ['8 5 16 5', '4 7 20 7', '6 7 7 20 17 20 18 7', '10 11 10 16', '14 11 14 16'],
                ['4 9 4 4 9 4', '15 4 20 4 20 9', '20 15 20 20 15 20', '9 20 4 20 4 15'],
                ['!5 5 19 5 19 19 5 19'],
                ['9 6 4 12 9 18', '15 6 20 12 15 18'],
                ['9 5 9 19', '15 5 15 19'],
                ['5 3 14 3 19 8 19 21 5 21 5 3', '14 3 14 8 19 8', '9 12 15 12', '9 16 15 16'],
                ['12 3 20 8 20 16 12 21 4 16 4 8 12 3', '4 8 12 13 20 8', '12 13 12 21'],
                ['3 4 21 20', '4 13 8 17 12 18', '9 7 13 6 18 8 21 12 19 15']
            ]
            ink(0xffffff)
            c.set_line_width(1.8)
            c.set_line_join(cairo.LINE_JOIN_ROUND)
            c.set_line_cap(cairo.LINE_CAP_ROUND)
            for icon in icons:
                for line in icon:
                    coords = list(map(int, line.lstrip('!@').split()))
                    if line.startswith('@'):
                        c.arc(*coords, 0, math.tau)
                    else:
                        path(list(zip(coords[::2], coords[1::2])))
                    c.fill() if line.startswith('!') else c.stroke()
                c.translate(24, 0)
            save('icons')

            if set(saved_names) != set(EXPECTED_SPECS):
                raise ValueError("Tüm beklenen editör PNG çizimleri üretilemedi.")

            backup_dir = stage_dir / "backup"
            backup_dir.mkdir()
            had_prev: dict[str, Path] = {}
            for name in EXPECTED_SPECS:
                dst = out_resolved / f"{name}.png"
                if os.path.lexists(dst):
                    dst_st = os.lstat(dst)
                    if stat.S_ISLNK(dst_st.st_mode) or not stat.S_ISREG(dst_st.st_mode):
                        raise ValueError(f"Hedef PNG sembolik bağlantı veya normal olmayan dosya: {dst}")
                    bak = backup_dir / f"{name}.png"
                    shutil.copy2(dst, bak)
                    had_prev[name] = bak

            committed: list[str] = []
            try:
                for name in EXPECTED_SPECS:
                    _replace_atomic(stage_dir / f"{name}.png", out_resolved / f"{name}.png")
                    committed.append(name)
            except Exception:
                for name in reversed(committed):
                    dst = out_resolved / f"{name}.png"
                    if name in had_prev:
                        os.replace(had_prev[name], dst)
                    else:
                        try:
                            dst.unlink()
                        except OSError:
                            pass
                raise

        _fsync_directory(out_resolved)
        return [out_resolved / f"{name}.png" for name in EXPECTED_SPECS]
    except Exception:
        for directory in reversed(created_dirs):
            try:
                directory.rmdir()
            except OSError:
                pass
        raise


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("output_dir", nargs="?", default=None, help="Çıktı klasörü (varsayılan: assets/editor)")
    parser.add_argument("--output-dir", dest="output_dir_opt", type=str, default=None, help="Çıktı klasörü")
    args = parser.parse_args(argv)
    if args.output_dir is not None and args.output_dir_opt is not None:
        parser.error("Konumsal output_dir ve --output-dir birlikte kullanılamaz.")
    target = args.output_dir_opt if args.output_dir_opt is not None else args.output_dir
    try:
        generate_editor_art(target)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
