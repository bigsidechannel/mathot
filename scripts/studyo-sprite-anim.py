"""#146 nesneye bağlı sprite animasyon kabul testi.

Kapsam:
- Gerçek editör UI ile iki farklı PNG kare (+PNG, Bağla, PNG>), süre, Tek/Döngü
- Normal (1360x824) ve kompakt (960x660) pencerede önce/sonra ekran görüntüsü
- Ayrı süreçte yeniden açma ve .anim v2 içerik doğrulaması
- Paketlenmiş ve boşluk/Unicode içeren dizine taşınmış player ile ortak sabit
  adımda durum izi ve görüntü eşliği/kare değişimi
- Eksik PNG tanısı, boş klip, restart, sahne geçişi ve düzenleme izolasyonu
- Atomik kayıt koruması, eski v1 yükleme ve bozuk v2 reddi
"""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"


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
        raise RuntimeError(
            f"Desteklenmeyen PNG biçimi ({path}): depth={bit_depth} color={color_type} interlace={interlace}"
        )
    bpp = 3 if color_type == 2 else 4
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    expected_len = height * (1 + stride)
    if len(raw) < expected_len:
        raise RuntimeError(f"Eksik PNG piksel verisi: {path}")
    target_y = height // 2
    prev = bytearray(stride)
    cur = bytearray(stride)
    off = 0
    for y in range(target_y + 1):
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


def run_cmd(cmd: list[str], cwd: Path, label: str, env: dict[str, str] | None = None) -> str:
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
    parser = argparse.ArgumentParser(description="#146 sprite animasyon kabul testi")
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("player", help="mathot-player ikili yolu")
    parser.add_argument(
        "--fixtures",
        default="tests/fixtures/images",
        help="red.png ve green.png içeren dizin",
    )
    parser.add_argument(
        "--shots-dir",
        default="/tmp/mathot-146-sprite-anim-shots",
        help="Ekran görüntülerinin şef incelemesi için bırakılacağı kalıcı geçici dizin",
    )
    args = parser.parse_args()

    editor = Path(args.editor).resolve()
    player = Path(args.player).resolve()
    fixtures = Path(args.fixtures).resolve()
    red_png = fixtures / "red.png"
    green_png = fixtures / "green.png"
    if not red_png.is_file() or not green_png.is_file():
        raise RuntimeError(f"Test PNG dosyaları bulunamadı: {fixtures}")

    shots_dir = Path(args.shots_dir).resolve()
    shots_dir.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env.setdefault("SDL_AUDIO_DRIVER", "dummy")

    with tempfile.TemporaryDirectory(prefix="mathot-146-") as tmp:
        root = Path(tmp)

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
            before_png = shots_dir / f"sprite-anim-{label}-before.png"
            after_png = shots_dir / f"sprite-anim-{label}-after.png"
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

            bw, bh, bdata = read_png_size(before_png)
            aw, ah, adata = read_png_size(after_png)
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

        # 2. Sahne geçişi ve restart sıfırlama
        sw_out = run_cmd(
            [str(editor), "--test-sprite-anim-switch", str(root / "proj-switch"), str(red_png), str(green_png)],
            root,
            "sprite_anim_switch",
            env,
        )
        if "sprite_anim_switch_ok restart=1 switch_s2=1 restore_s1=1" not in sw_out.splitlines():
            raise RuntimeError(f"Sahne geçişi/restart kanıtı eksik:\n{sw_out}")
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
            shutil.copytree(player.parent / "editor-data", moved_pkg / "editor-data")
            moved_proj = moved_pkg / "game"
            shutil.copytree(src_proj, moved_proj)

            ed_trace = shots_dir / f"parity-{mode_name}-editor.trace"
            pl_trace = shots_dir / f"parity-{mode_name}-player.trace"
            ed_shot0 = shots_dir / f"parity-{mode_name}-editor-frame0.png"
            ed_shot1 = shots_dir / f"parity-{mode_name}-editor-frame12.png"
            pl_shot0 = shots_dir / f"parity-{mode_name}-player-frame0.png"
            pl_shot1 = shots_dir / f"parity-{mode_name}-player-frame12.png"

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
            ed_text = ed_trace.read_text(encoding="utf-8")
            pl_text = pl_trace.read_text(encoding="utf-8")
            if ed_text != pl_text:
                raise RuntimeError(
                    f"Editör ve taşınmış player animasyon izleri eşleşmiyor ({mode_name})!\n"
                    f"EDITOR:\n{ed_text}\nPLAYER:\n{pl_text}"
                )
            end_current, end_finished = verify_trace_semantics(ed_text, mode_name, mode_id)
            ew0, eh0, ed0 = read_png_size(ed_shot0)
            ew1, eh1, ed1 = read_png_size(ed_shot1)
            pw0, ph0, pd0 = read_png_size(pl_shot0)
            pw1, ph1, pd1 = read_png_size(pl_shot1)
            if ed0 == ed1:
                raise RuntimeError(f"Editör parity frame0 ve frame12 görüntüleri aynı ({mode_name})!")
            if pd0 == pd1:
                raise RuntimeError(
                    f"Taşınmış player parity frame0 ve frame12 görüntüleri aynı ({mode_name})!"
                )
            if (ew0, eh0) != (ew1, eh1) or (pw0, ph0) != (pw1, ph1):
                raise RuntimeError(f"Parity ekran görüntüsü boyutları tutarsız ({mode_name})!")
            ed_c0 = assert_center_color(ed_shot0, "red", f"editor-{mode_name}-f0")
            ed_c1 = assert_center_color(ed_shot1, "green", f"editor-{mode_name}-f12")
            pl_c0 = assert_center_color(pl_shot0, "red", f"player-{mode_name}-f0")
            pl_c1 = assert_center_color(pl_shot1, "green", f"player-{mode_name}-f12")
            parity_traces[mode_name] = ed_text
            print(
                f"sprite_anim_parity_ok mode={mode_name} mode_id={mode_id} frames=24 "
                f"trace_equal=1 end_current={end_current} end_finished={end_finished} "
                f"center_rgb=1 ed_f0={ed_c0} ed_f12={ed_c1} pl_f0={pl_c0} pl_f12={pl_c1} "
                f"editor_png={ew0}x{eh0} player_png={pw0}x{ph0}"
            )
        if parity_traces["loop"] == parity_traces["once"]:
            raise RuntimeError("Döngü ve Tek trace çıktıları beklenmedik şekilde aynı!")

    print(f"SPRITE_ANIM_ALL_OK shots_dir={shots_dir}")


if __name__ == "__main__":
    main()
