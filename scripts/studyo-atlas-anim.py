"""#147 atlas ve kararlı kare kimlikleri (Faz 2) kabul testi.

Kapsam:
- Gerçek editör UI ile atlas kare ekleme/bağlama/geçiş/yenileme
- Normal (1360x824) ve kompakt (960x660) pencerede çakışma kontrolü ve ekran
  görüntüsü
- Ayrı süreçte yeniden açma ve kaynak temizliği doğrulaması
- Biçim doğrulama, reorder/reimport kararlı kimlik, bozuk/eksik kaynak reddi,
  karma PNG+atlas v2, atomik kayıt koruması
- Taşınmış (boşluk + Unicode) bağımsız oyuncuda Döngü/Tek görünür ve iz eşliği
- Kabul dizininde en fazla 4 PNG ekran görüntüsü üretir
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"


def _png_chunk(ctype: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def write_split_rgba_png(path: Path, width: int, height: int) -> None:
    """Sol yarısı kırmızı, sağ yarısı yeşil 8-bit RGBA PNG yazar."""
    raw = bytearray()
    half = width // 2
    red = b"\xff\x00\x00\xff"
    green = b"\x00\xff\x00\xff"
    row = red * half + green * (width - half)
    for _ in range(height):
        raw.append(0)
        raw.extend(row)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    data = (
        PNG_MAGIC
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + _png_chunk(b"IEND", b"")
    )
    path.write_bytes(data)


def read_png_size(path: Path) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    if len(data) < 24 or not data.startswith(PNG_MAGIC) or data[12:16] != b"IHDR":
        raise RuntimeError(f"Geçersiz PNG ekran görüntüsü: {path}")
    width, height = struct.unpack(">II", data[16:24])
    if width <= 0 or height <= 0:
        raise RuntimeError(f"Boş PNG boyutu ({width}x{height}): {path}")
    return width, height, data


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


def read_png_center_rgba(path: Path) -> tuple[int, int, int, int]:
    """Bağımlılıksız stdlib ile 8-bit RGB/RGBA PNG merkez pikselini okur."""
    data = path.read_bytes()
    if len(data) < 33 or not data.startswith(PNG_MAGIC):
        raise RuntimeError(f"Geçersiz PNG: {path}")
    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    idat = bytearray()
    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos : pos + 4])[0]
        ctype = data[pos + 4 : pos + 8]
        chunk = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bit_depth, color_type, _comp, _filt, interlace = struct.unpack(
                ">IIBBBBB", chunk
            )
        elif ctype == b"IDAT":
            idat.extend(chunk)
        elif ctype == b"IEND":
            break
    if bit_depth != 8 or interlace != 0 or color_type not in (2, 6):
        raise RuntimeError(f"Desteklenmeyen PNG biçimi: {path}")
    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    target_y = height // 2
    prev = bytearray(stride)
    cur = bytearray(stride)
    off = 0
    for _y in range(target_y + 1):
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
            raise RuntimeError(f"Bilinmeyen PNG filtresi ({flt}): {path}")
        prev, cur = cur, prev
    cx = (width // 2) * bpp
    r, g, b = prev[cx], prev[cx + 1], prev[cx + 2]
    a = prev[cx + 3] if bpp == 4 else 255
    return r, g, b, a


def assert_center_color(path: Path, expect: str, label: str) -> tuple[int, int, int, int]:
    r, g, b, a = read_png_center_rgba(path)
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
    return r, g, b, a


def verify_trace_semantics(trace_text: str, mode_name: str, mode_id: int) -> tuple[str, str]:
    rows: dict[int, dict[str, str]] = {}
    for line in trace_text.splitlines():
        if not line.strip():
            continue
        fields = dict(part.split("=", 1) for part in line.split())
        rows[int(fields["frame"])] = fields
    if len(rows) != 24 or set(rows.keys()) != set(range(24)):
        raise RuntimeError(f"Trace 24 kare (0..23) içermiyor ({mode_name}): len={len(rows)}")
    f0, f12, f23 = rows[0], rows[12], rows[23]
    if f0["current"] != "0" or f0["finished"] != "0" or f0["atlas"] != "assets/hero.atlas.json#walk_0":
        raise RuntimeError(f"frame=0 beklentisi hatalı ({mode_name}): {f0}")
    if f12["current"] != "1" or f12["finished"] != "0" or f12["atlas"] != "assets/hero.atlas.json#walk_1":
        raise RuntimeError(f"frame=12 beklentisi hatalı ({mode_name}): {f12}")
    if mode_id == 1:
        if f23["current"] != "0" or f23["finished"] != "0" or f23["atlas"] != "assets/hero.atlas.json#walk_0":
            raise RuntimeError(f"Döngü frame=23 başa sarmadı: {f23}")
    else:
        if f23["current"] != "1" or f23["finished"] != "1" or f23["atlas"] != "assets/hero.atlas.json#walk_1":
            raise RuntimeError(f"Tek frame=23 son karede durmadı: {f23}")
    return f23["current"], f23["finished"]


def run_cmd(cmd: list[str], cwd: Path, label: str, env: dict[str, str]) -> str:
    proc = subprocess.run(
        cmd,
        cwd=str(cwd),
        capture_output=True,
        text=True,
        timeout=45,
        env=env,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"{label} başarısız (rc={proc.returncode}):\n"
            f"CMD: {' '.join(cmd)}\n{proc.stdout}{proc.stderr}"
        )
    return proc.stdout


def main() -> None:
    parser = argparse.ArgumentParser(description="#147 atlas animasyon kabul testi")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("player", help="mathot-player ikili yolu")
    parser.add_argument(
        "--shots-dir",
        default="/tmp/mathot-147-atlas-shots",
        help="En fazla 4 kabul ekran görüntüsünün yazılacağı dizin",
    )
    args = parser.parse_args()

    editor = Path(args.editor).resolve()
    player = Path(args.player).resolve()
    shots_dir = Path(args.shots_dir).resolve()
    if shots_dir.exists():
        for p in shots_dir.glob("*.png"):
            p.unlink()
    shots_dir.mkdir(parents=True, exist_ok=True)

    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")
    env["MATHOT_TEST_ATLAS"] = "1"

    with tempfile.TemporaryDirectory(prefix="mathot-147-") as tmp:
        root = Path(tmp)
        ext = root / "ext"
        ext.mkdir(parents=True, exist_ok=True)
        sheet_png = ext / "sheet.png"
        atlas_json = ext / "hero.atlas.json"
        write_split_rgba_png(sheet_png, 32, 16)
        atlas_json.write_text(
            json.dumps(
                {
                    "format": "mathot-atlas-v1",
                    "image": "sheet.png",
                    "cell_w": 16,
                    "cell_h": 16,
                    "margin": 0,
                    "spacing": 0,
                    "frames": [
                        {"id": "walk_0", "x": 0, "y": 0, "w": 16, "h": 16, "pivot": [0.5, 0.5]},
                        {"id": "walk_1", "x": 16, "y": 0, "w": 16, "h": 16, "pivot": [0.5, 0.5]},
                    ],
                }
            ),
            encoding="utf-8",
        )

        # 1. Gerçek editör UI: normal (1360x824), kompakt (960x660), once (1360x824)
        cases = (
            ("normal", "--test-sprite-anim-save", 1360, 824, 1, shots_dir / "atlas-editor-1360x824.png"),
            ("compact", "--test-sprite-anim-save-compact", 960, 660, 1, shots_dir / "atlas-editor-960x660.png"),
            ("once", "--test-sprite-anim-save", 1360, 824, 0, None),
        )
        normal_proj = root / "proj-normal"
        once_proj = root / "proj-once"
        for label, flag, expected_w, expected_h, mode_id, shot_path in cases:
            proj = root / f"proj-{label}"
            case_env = dict(env)
            if mode_id == 0:
                case_env["MATHOT_TEST_SPRITE_ANIM_MODE"] = "once"
            out = run_cmd(
                [
                    str(editor),
                    flag,
                    str(proj),
                    str(atlas_json),
                    "unused",
                    "",
                    str(shot_path) if shot_path else "",
                ],
                root,
                f"atlas_save({label})",
                case_env,
            )
            bounds_lines = [ln for ln in out.splitlines() if ln.startswith("atlas_ui_bounds ")]
            save_lines = [ln for ln in out.splitlines() if ln.startswith("atlas_save_ok ")]
            if not bounds_lines or not save_lines:
                raise RuntimeError(f"Beklenen atlas UI/kayıt satırı eksik ({label}):\n{out}")
            print(bounds_lines[-1])
            print(save_lines[-1])
            if shot_path:
                w, h, _ = read_png_size(shot_path)
                if w < expected_w or h < expected_h:
                    raise RuntimeError(f"PNG boyutu beklenenden küçük ({label}): {w}x{h}")
                print(f"atlas_shot_ok target={shot_path.name} png={w}x{h}")

            reopen_out = run_cmd(
                [str(editor), "--test-sprite-anim-reopen", str(proj / "project.mtproj")],
                root,
                f"atlas_reopen({label})",
                case_env,
            )
            expected_reopen = (
                f"atlas_reopen_ok clips=1 frames=2 mode={mode_id} ids=walk_0,walk_1 cleanup=1"
            )
            if expected_reopen not in reopen_out.splitlines():
                raise RuntimeError(f"Beklenen atlas reopen satırı eksik ({label}):\n{reopen_out}")
            print(expected_reopen)

        # 2. Biçim, reorder/reimport, bozuk kaynak reddi, karma v2, atomik kayıt, temizlik
        fmt_work = root / "format-work"
        fmt_work.mkdir(parents=True, exist_ok=True)
        fmt_out = run_cmd(
            [str(editor), "--test-sprite-anim-format", str(fmt_work)],
            root,
            "atlas_format",
            env,
        )
        fmt_lines = [ln for ln in fmt_out.splitlines() if ln.startswith("atlas_format_ok ")]
        if not fmt_lines:
            raise RuntimeError(f"Atlas biçim/atomik kanıtı eksik:\n{fmt_out}")
        print(fmt_lines[-1])

        # 3a. Eksik atlas dosyası tanısı
        miss_atlas_proj = root / "proj-missing-atlas"
        shutil.copytree(normal_proj, miss_atlas_proj)
        (miss_atlas_proj / "assets" / "hero.atlas.json").unlink()
        miss_out = run_cmd(
            [str(editor), "--test-sprite-anim-missing", str(miss_atlas_proj / "project.mtproj")],
            root,
            "atlas_missing_file",
            env,
        )
        if "atlas_missing_ok diag=1 status=1" not in miss_out.splitlines():
            raise RuntimeError(f"Eksik atlas tanısı eksik:\n{miss_out}")
        print("atlas_missing_file_ok diag=1 status=1")

        # 3b. Eksik kare kimliği (walk_1 silindi) tanısı
        miss_id_proj = root / "proj-missing-id"
        shutil.copytree(normal_proj, miss_id_proj)
        p_atlas = miss_id_proj / "assets" / "hero.atlas.json"
        doc = json.loads(p_atlas.read_text(encoding="utf-8"))
        doc["frames"] = [f for f in doc["frames"] if f["id"] != "walk_1"]
        p_atlas.write_text(json.dumps(doc), encoding="utf-8")
        miss_id_out = run_cmd(
            [str(editor), "--test-sprite-anim-missing", str(miss_id_proj / "project.mtproj")],
            root,
            "atlas_missing_id",
            env,
        )
        if "atlas_missing_ok diag=1 status=1" not in miss_id_out.splitlines():
            raise RuntimeError(f"Eksik kare kimliği tanısı eksik:\n{miss_id_out}")
        print("atlas_missing_id_ok diag=1 status=1")

        # 4. Bağımsız oyuncu Döngü / Tek görünür eşlik (taşınmış boşluk + Unicode dizin)
        traces: dict[str, str] = {}
        for mode_name, src_proj, mode_id in (
            ("loop", normal_proj, 1),
            ("once", once_proj, 0),
        ):
            moved_pkg = root / "Temiz Sistem" / f"Taşınmış Atlas Paketi-{mode_name}"
            moved_pkg.mkdir(parents=True, exist_ok=True)
            moved_player = moved_pkg / player.name
            shutil.copy2(player, moved_player)
            shutil.copytree(player.parent / "editor-data", moved_pkg / "editor-data")
            moved_proj = moved_pkg / "game"
            shutil.copytree(src_proj, moved_proj)

            ed_trace = root / f"parity-{mode_name}-editor.trace"
            pl_trace = root / f"parity-{mode_name}-player.trace"
            pl_shot0 = root / f"parity-{mode_name}-player-f0.png"
            pl_shot1 = root / f"parity-{mode_name}-player-f12.png"
            pl_shot_end = shots_dir / f"atlas-player-{mode_name}-end.png"

            ed_out = run_cmd(
                [str(editor), "--test-sprite-anim-parity", str(src_proj / "project.mtproj"), str(ed_trace), "", ""],
                root,
                f"atlas_parity_editor({mode_name})",
                env,
            )
            ed_lines = [ln for ln in ed_out.splitlines() if ln.startswith("atlas_parity_editor_ok ")]
            if not ed_lines or f"mode={mode_id} " not in ed_lines[-1]:
                raise RuntimeError(f"Editör atlas parity kanıtı eksik ({mode_name}):\n{ed_out}")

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
                    str(pl_shot_end),
                ],
                moved_pkg,
                f"atlas_parity_player({mode_name})",
                env,
            )
            ed_text = ed_trace.read_text(encoding="utf-8")
            pl_text = pl_trace.read_text(encoding="utf-8")
            if ed_text != pl_text:
                raise RuntimeError(
                    f"Editör ve taşınmış player atlas izleri eşleşmiyor ({mode_name})!\n"
                    f"EDITOR:\n{ed_text}\nPLAYER:\n{pl_text}"
                )
            end_current, end_finished = verify_trace_semantics(ed_text, mode_name, mode_id)
            c0 = assert_center_color(pl_shot0, "red", f"player-{mode_name}-f0")
            c1 = assert_center_color(pl_shot1, "green", f"player-{mode_name}-f12")
            ce = assert_center_color(
                pl_shot_end,
                "red" if mode_id == 1 else "green",
                f"player-{mode_name}-f23",
            )
            pw, ph, _ = read_png_size(pl_shot_end)
            traces[mode_name] = ed_text
            print(
                f"atlas_parity_ok mode={mode_name} mode_id={mode_id} frames=24 "
                f"trace_equal=1 end_current={end_current} end_finished={end_finished} "
                f"f0={c0} f12={c1} f23={ce} player_png={pw}x{ph}"
            )
        if traces["loop"] == traces["once"]:
            raise RuntimeError("Döngü ve Tek atlas trace çıktıları aynı!")

    shots = sorted(p.name for p in shots_dir.glob("*.png"))
    if len(shots) > 4:
        raise RuntimeError(f"En fazla 4 ekran görüntüsü bekleniyordu, üretilen={len(shots)}: {shots}")
    print(f"ATLAS_ANIM_ALL_OK shots_count={len(shots)} shots={','.join(shots)} shots_dir={shots_dir}")


if __name__ == "__main__":
    main()
