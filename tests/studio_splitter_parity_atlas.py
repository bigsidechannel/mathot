"""D7.20: studyo-ayirici.py, studyo-eslik.py ve studyo-atlas.py regresyon testi."""
import sys

sys.dont_write_bytecode = True

import importlib.util
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import tempfile
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parents[1]
AYIRICI_PY = ROOT / "scripts/studyo-ayirici.py"
ESLIK_PY = ROOT / "scripts/studyo-eslik.py"
ATLAS_PY = ROOT / "scripts/studyo-atlas.py"
ATLAS_AKTAR_PY = ROOT / "scripts/atlas-aktar.py"
FIX_PNG = ROOT / "tests/fixtures/images/red.png"
FIX_WAV = ROOT / "tests/fixtures/audio/tone.wav"
PROTECTED_DIRS = (
    "src",
    "include",
    "docs",
    "scripts",
    "tests",
    "examples",
    "tools",
    "cmake",
    "assets",
    "third_party",
    ".git",
)
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def make_chunk(tag: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + tag
        + payload
        + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
    )


def make_png_rgba(w: int, h: int, color: tuple[int, int, int, int]) -> bytes:
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    row = b"\x00" + bytes(color) * w
    idat = zlib.compress(row * h)
    return PNG_SIG + make_chunk(b"IHDR", ihdr) + make_chunk(b"IDAT", idat) + make_chunk(b"IEND", b"")


def make_png_rgb(w: int, h: int, color: tuple[int, int, int]) -> bytes:
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    row = b"\x00" + bytes(color) * w
    idat = zlib.compress(row * h)
    return PNG_SIG + make_chunk(b"IHDR", ihdr) + make_chunk(b"IDAT", idat) + make_chunk(b"IEND", b"")


def make_png_indexed(w: int, h: int, color: tuple[int, int, int]) -> bytes:
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 3, 0, 0, 0)
    plte = bytes(color) + b"\x00\x00\x00"
    row = b"\x00" + b"\x00" * w
    idat = zlib.compress(row * h)
    return (
        PNG_SIG
        + make_chunk(b"IHDR", ihdr)
        + make_chunk(b"PLTE", plte)
        + make_chunk(b"IDAT", idat)
        + make_chunk(b"IEND", b"")
    )


def make_pe64_bytes(machine: int = 0x8664, payload: bytes = b"mathot-pe64") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", machine, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def make_elf32_file(dest: Path) -> Path:
    buf = bytearray(64)
    buf[0:4] = b"\x7fELF"
    buf[4] = 1
    buf[5] = 1
    struct.pack_into("<H", buf, 18, 0x03)
    dest.write_bytes(bytes(buf))
    dest.chmod(0o755)
    return dest


def make_synthetic_repo(base: Path, *, version: str = "1.43.0", with_fixtures: bool = True) -> Path:
    repo = base / "syn_repo"
    for d in PROTECTED_DIRS:
        (repo / d).mkdir(parents=True, exist_ok=True)
    (repo / "VERSION").write_text(f"{version}\n", encoding="utf-8")
    shutil.copy2(ATLAS_AKTAR_PY, repo / "scripts/atlas-aktar.py")
    shutil.copy2(ROOT / "scripts/studio_png.py", repo / "scripts/studio_png.py")
    if with_fixtures:
        (repo / "tests/fixtures/images").mkdir(parents=True, exist_ok=True)
        (repo / "tests/fixtures/audio").mkdir(parents=True, exist_ok=True)
        shutil.copy2(FIX_PNG, repo / "tests/fixtures/images/red.png")
        shutil.copy2(FIX_WAV, repo / "tests/fixtures/audio/tone.wav")
    return repo


def build_elf_wrapper(dest: Path, driver_py: Path) -> Path:
    cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not cc:
        raise RuntimeError("ELF64 sarmalayıcı derlemek için C derleyicisi bulunamadı.")
    src = (
        "#include <stdlib.h>\n"
        "#include <unistd.h>\n"
        "int main(int argc, char **argv) {\n"
        "  char **nargv = calloc((size_t)argc + 3, sizeof(char *));\n"
        "  if (!nargv) return 127;\n"
        f'  nargv[0] = "{sys.executable}";\n'
        f'  nargv[1] = "{driver_py}";\n'
        "  for (int i = 0; i < argc; ++i) nargv[i + 2] = argv[i];\n"
        "  nargv[argc + 2] = NULL;\n"
        f'  execv("{sys.executable}", nargv);\n'
        "  return 127;\n"
        "}\n"
    )
    res = subprocess.run(
        [cc, "-O0", "-x", "c", "-", "-o", str(dest)],
        input=src,
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    if res.returncode != 0 or not dest.is_file():
        raise RuntimeError(f"ELF64 sarmalayıcı derlenemedi:\n{res.stdout}\n{res.stderr}")
    dest.chmod(0o755)
    return dest


def populate_editor_dir(bdir: Path, wrapper: Path) -> tuple[Path, Path]:
    (bdir / "editor-data").mkdir(parents=True, exist_ok=True)
    (bdir / "editor-data/font.bin").write_bytes(b"FONT")
    ed = bdir / "mathot-editor"
    pl = bdir / "mathot-player"
    shutil.copy2(wrapper, ed)
    shutil.copy2(wrapper, pl)
    ed.chmod(0o755)
    pl.chmod(0o755)
    return ed, pl


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"Modül yüklenemedi: {path}")
    mod = importlib.util.module_from_spec(spec)
    with mock.patch.object(sys, "path", [str(path.parent), *sys.path]):
        spec.loader.exec_module(mod)
    return mod


def run_expect_ok(
    cmd: list[str], label: str, env: dict[str, str] | None = None
) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30, check=False)
    if res.returncode != 0:
        raise AssertionError(
            f"{label} beklenmeyen hata (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def run_expect_fail(
    cmd: list[str], label: str, env: dict[str, str] | None = None
) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30, check=False)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined or "Traceback" in combined:
        raise AssertionError(
            f"{label} beklenen biçimde reddedilmedi (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def snapshot_dir(d: Path) -> dict[str, bytes]:
    return {p.name: p.read_bytes() for p in sorted(d.iterdir()) if os.path.isfile(p) and not os.path.islink(p)}


def seed_sentinels(shots_dir: Path, json_path: Path) -> tuple[dict[str, bytes], bytes]:
    shots_dir.mkdir(parents=True, exist_ok=True)
    json_path.parent.mkdir(parents=True, exist_ok=True)
    (shots_dir / "sentinel.png").write_bytes(b"SENTINEL-PNG")
    json_data = b'{"sentinel": true}\n'
    json_path.write_bytes(json_data)
    return snapshot_dir(shots_dir), json_data


def assert_sentinels(shots_dir: Path, json_path: Path, snap: dict[str, bytes], json_data: bytes, label: str) -> None:
    if snapshot_dir(shots_dir) != snap:
        raise AssertionError(f"{label}: --shots-dir önceki içeriği korunmadı!")
    if json_path.read_bytes() != json_data:
        raise AssertionError(f"{label}: --json-out önceki içeriği korunmadı!")


FAKE_DRIVER_SRC = r"""import os
from pathlib import Path
import struct
import sys
import time
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def fnv1a64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def checksummed(tag: str, body: str) -> bytes:
    raw = body.encode("utf-8")
    return f"{tag}\nchecksum={fnv1a64(raw)}\n".encode("utf-8") + raw


def chunk(tag: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + tag
        + payload
        + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
    )


def write_png(path: Path, w: int, h: int, color: tuple[int, int, int, int]) -> None:
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    row = b"\x00" + bytes(color) * w
    idat = zlib.compress(row * h)
    path.write_bytes(PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b""))


def main() -> int:
    exe_name = Path(sys.argv[1]).name
    args = sys.argv[2:]
    fault = os.environ.get("FAKE_FAULT", "")

    if args and args[0] in ("--test-panels-160", "--test-panels-160-compact"):
        compact = 1 if args[0].endswith("compact") else 0
        cfg = Path(args[1])
        proj = Path(args[2])
        shot = Path(args[5]) if len(args) >= 6 else None
        (proj / "scenes").mkdir(parents=True, exist_ok=True)
        p_body = "name=Layout160\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n"
        s_body = "1|0|00000000|00000000|00000000|3f800000|3f800000|1|Obj|assets/red.png\n"
        p_bytes = checksummed("mathot-project-v1", p_body)
        s_bytes = checksummed("mathot-scene-v1", s_body)
        if fault == "bad_proj_fnv":
            p_bytes = p_bytes.replace(b"checksum=", b"checksum=0000000000000000", 1)[:len(p_bytes)]
            p_bytes = b"mathot-project-v1\nchecksum=0000000000000000\n" + p_body.encode("utf-8")
        if fault == "bad_scene_fnv":
            s_bytes = b"mathot-scene-v1\nchecksum=ffffffffffffffff\n" + s_body.encode("utf-8")
        (proj / "project.mtproj").write_bytes(p_bytes)
        (proj / "scenes/main.mtscene").write_bytes(s_bytes)
        if fault == "bad_layout_compact" and compact:
            cfg.write_text("mathot-layout-v1\ncustom=1\nleft_w=0.00\nright_w=0.00\nbottom_h=0.00\nhide=0,0,1\nswap=0\nconsole=0\n", encoding="utf-8")
        else:
            cfg.write_text("mathot-layout-v1\ncustom=0\nleft_w=0.00\nright_w=0.00\nbottom_h=0.00\nhide=0,0,1\nswap=0\nconsole=0\n", encoding="utf-8")
        size = "960x660" if compact else "1360x824"
        w, h = (960, 660) if compact else (1360, 824)
        if shot is not None:
            if fault == "bad_compact_png" and compact:
                shot.write_bytes(b"NOT-A-PNG")
            else:
                color = (40, 120, 200, 255) if compact else (20, 90, 160, 255)
                write_png(shot, w, h, color)
                if compact and fault in ("extra_stream", "second_header", "split_idat"):
                    data = shot.read_bytes()
                    if fault == "extra_stream":
                        data = data[:-12] + chunk(b"IDAT", zlib.compress(b"extra")) + data[-12:]
                    elif fault == "second_header":
                        data = data[:33] + data[8:]
                    elif fault == "split_idat":
                        data = data[:33] + chunk(b"IDAT", b"") + chunk(b"tEXt", b"k\0v") + data[33:]
                    shot.write_bytes(data)
        clipped = 1 if fault == "clipped" else 0
        print(
            f"PANELS_160_OK compact={compact} size={size} min_max=1 focus_hist=1 "
            f"console_save=1 corrupt=1 restore=1 folders_scroll=1 editor_filter=1 "
            f"drag_ok=1 shot={1 if shot is not None else 0} clipped={clipped} overlap=0"
        )
        return 0

    if args and args[0] == "--parity-preview":
        scene_out = Path(args[1])
        state_out = Path(args[3])
        s_body = "1|0|00000000|00000000|00000000|3f800000|3f800000|1|Hero|assets/red.png\n"
        if fault == "bad_parity_scene":
            scene_out.write_bytes(b"mathot-scene-v1\nchecksum=0000000000000000\n" + s_body.encode("utf-8"))
        else:
            scene_out.write_bytes(checksummed("mathot-scene-v1", s_body))
        if fault == "crop_oob":
            vx, vy, vw, vh = 900, 500, 320, 200
        elif fault == "oversized_rgb":
            vx, vy, vw, vh = 0, 0, 8192, 8192
        elif os.environ.get("FAKE_PNG_MODE") == "large_canvas_crop":
            vx, vy, vw, vh = 21, 30, 320, 200
        else:
            vx, vy, vw, vh = 20, 30, 320, 200
        steps = 59 if fault == "bad_steps" else 60
        pos_x = "nan" if fault == "nan_node" else "12.500000"
        state_out.write_text(
            f"viewport {vx} {vy} {vw} {vh}\nscore 3\nsteps {steps}\nnode 1 {pos_x} 4.000000 1.000000 1.000000 0.000000\n",
            encoding="utf-8",
        )
        print(f"PARITY_READY {vx} {vy} {vw} {vh}", flush=True)
        time.sleep(5.0)
        return 0

    if exe_name == "mathot-player" and len(args) == 5:
        state_out = Path(args[2])
        vw, vh = int(args[3]), int(args[4])
        score = 9 if fault == "state_mismatch" else 3
        state_out.write_text(
            f"viewport 0 0 {vw} {vh}\nscore {score}\nsteps 60\nnode 1 12.500000 4.000000 1.000000 1.000000 0.000000\n",
            encoding="utf-8",
        )
        print(f"PLAYER_READY 0 0 {vw} {vh}", flush=True)
        time.sleep(5.0)
        return 0

    return 2


if __name__ == "__main__":
    raise SystemExit(main())
"""

FAKE_IMPORT_SRC = r"""#!{python}
import os
from pathlib import Path
import struct
import sys
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def chunk(tag: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + tag
        + payload
        + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
    )


def write_png(path: Path, w: int, h: int, color: tuple[int, int, int], mode: str) -> None:
    if mode == "indexed":
        ihdr = struct.pack(">IIBBBBB", w, h, 8, 3, 0, 0, 0)
        plte = bytes(color) + b"\x00\x00\x00"
        row = b"\x00" + b"\x00" * w
        idat = zlib.compress(row * h)
        data = PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"PLTE", plte) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    elif mode == "rgb":
        ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
        row = b"\x00" + bytes(color) * w
        idat = zlib.compress(row * h)
        data = PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    else:
        ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
        row = b"\x00" + bytes((color[0], color[1], color[2], 255)) * w
        idat = zlib.compress(row * h)
        data = PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    path.write_bytes(data)


def main() -> int:
    title = sys.argv[2]
    out_path = Path(sys.argv[3])
    fault = os.environ.get("FAKE_FAULT", "")
    mode = os.environ.get("FAKE_PNG_MODE", "rgba")
    if fault == "bad_import_png":
        out_path.write_bytes(b"CORRUPT")
        return 0
    if "2D Editor" in title:
        if fault == "oversized_rgb":
            # 1 bit gri satırlar sığar, karşılaştırılan RGB8 alanı 192 MiB olur.
            header = struct.pack(">IIBBBBB", 8192, 8192, 1, 0, 0, 0, 0)
            stream = zlib.compress(bytes(1025 * 8192), 1)
            out_path.write_bytes(PNG_SIG + chunk(b"IHDR", header)
                                 + chunk(b"IDAT", stream) + chunk(b"IEND", b""))
            return 0
        if mode == "large_canvas_crop":
            # Tam RGB8 çıktısı 192 MiB olurken 320x200 kırpma alanı sığar.
            header = struct.pack(">IIBBBBB", 8192, 8192, 1, 0, 0, 0, 0)
            white_row = b"\x00" + b"\xff" * 1024
            crop_buf = bytearray(white_row)
            for x in range(21, 341):
                crop_buf[1 + (x // 8)] &= ~(1 << (7 - (x % 8)))
            crop_row = bytes(crop_buf)
            stream = zlib.compress(white_row * 30 + crop_row * 200 + white_row * (8192 - 230), 1)
            out_path.write_bytes(PNG_SIG + chunk(b"IHDR", header)
                                 + chunk(b"IDAT", stream) + chunk(b"IEND", b""))
            return 0
        write_png(out_path, 420, 300, (12, 34, 56), mode)
        if fault in ("extra_stream", "second_header", "split_idat", "oob_palette"):
            if fault == "oob_palette":
                ihdr = struct.pack(">IIBBBBB", 420, 300, 8, 3, 0, 0, 0)
                plte = bytes((12, 34, 56))
                idat = zlib.compress((b"\x00" + b"\x01" * 420) * 300)
                data = PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"PLTE", plte) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
            else:
                data = out_path.read_bytes()
                if fault == "extra_stream":
                    data = data[:-12] + chunk(b"IDAT", zlib.compress(b"extra")) + data[-12:]
                elif fault == "second_header":
                    data = data[:33] + data[8:]
                elif fault == "split_idat":
                    data = data[:33] + chunk(b"IDAT", b"") + chunk(b"tEXt", b"k\0v") + data[33:]
            out_path.write_bytes(data)
    else:
        if fault == "player_oversized_mismatch":
            header = struct.pack(">IIBBBBB", 8192, 8192, 1, 0, 0, 0, 0)
            stream = zlib.compress(bytes(1025 * 8192), 1)
            out_path.write_bytes(PNG_SIG + chunk(b"IHDR", header)
                                 + chunk(b"IDAT", stream) + chunk(b"IEND", b""))
        elif mode == "large_canvas_crop":
            write_png(out_path, 320, 200, (0, 1, 0), "rgb")
        elif fault == "pae_high":
            write_png(out_path, 320, 200, (12, 40, 56), mode)
        else:
            write_png(out_path, 320, 200, (12, 35, 56), mode)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
"""


def test_studyo_ayirici(tmp: Path, wrapper: Path) -> None:
    repo = make_synthetic_repo(tmp / "ayirici_repo")
    editor, _ = populate_editor_dir(tmp / "ayirici_bin", wrapper)
    shots = tmp / "ayirici_shots"
    jout = tmp / "ayirici.json"

    res = run_expect_ok(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "studyo-ayirici happy",
    )
    if "PANELS_160_ALL_OK shots_count=2" not in res.stdout:
        raise AssertionError(f"Beklenen özet satırı yok: {res.stdout}")
    data = json.loads(jout.read_text(encoding="utf-8"))
    if data["version"] != "1.43.0" or len(data["shots"]) != 2:
        raise AssertionError(f"Beklenmeyen JSON özeti: {data}")
    if not (shots / "layout-drawer-1360x824.png").is_file() or not (shots / "layout-drawer-960x660.png").is_file():
        raise AssertionError("Beklenen PNG dosyaları oluşmadı")

    # $studio/fixtures fallback layout
    repo_nofix = make_synthetic_repo(tmp / "ayirici_nofix", with_fixtures=False)
    ed2, _ = populate_editor_dir(tmp / "ayirici_studio_bin", wrapper)
    (ed2.parent / "fixtures/images").mkdir(parents=True, exist_ok=True)
    (ed2.parent / "fixtures/audio").mkdir(parents=True, exist_ok=True)
    shutil.copy2(FIX_PNG, ed2.parent / "fixtures/images/red.png")
    shutil.copy2(FIX_WAV, ed2.parent / "fixtures/audio/tone.wav")
    res_no = run_expect_ok(
        [sys.executable, str(AYIRICI_PY), str(ed2), "--repo-root", str(repo_nofix)],
        "studyo-ayirici $studio/fixtures no-shots",
    )
    if "PANELS_160_ALL_OK shots_count=0" not in res_no.stdout:
        raise AssertionError(f"no-shots özeti hatalı: {res_no.stdout}")

    # PE64 + SDL3.dll validation via mock
    mod = load_module("ayirici_mod", AYIRICI_PY)
    win_dir = tmp / "ayirici_win"
    win_dir.mkdir(parents=True, exist_ok=True)
    (win_dir / "editor-data").mkdir(parents=True, exist_ok=True)
    (win_dir / "editor-data/font.bin").write_bytes(b"F")
    win_ed = win_dir / "mathot-editor.exe"
    win_ed.write_bytes(make_pe64_bytes())
    (win_dir / "SDL3.dll").write_bytes(make_pe64_bytes())
    with mock.patch.object(mod, "_is_windows", return_value=True):
        mod._validate_studio_binary(win_ed, "mathot-editor")
    (win_dir / "SDL3.dll").write_bytes(b"BAD-DLL")
    with mock.patch.object(mod, "_is_windows", return_value=True):
        try:
            mod._validate_studio_binary(win_ed, "mathot-editor")
        except ValueError:
            pass
        else:
            raise AssertionError("Bozuk SDL3.dll reddedilmedi")

    # Sentinel preservation on hostile/faulty runs
    snap, jdata = seed_sentinels(shots, jout)
    base_cmd = [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(jout)]
    for fault in ("clipped", "bad_proj_fnv", "bad_scene_fnv", "bad_layout_compact", "bad_compact_png",
                  "extra_stream", "second_header", "split_idat"):
        run_expect_fail(base_cmd, f"ayirici fault={fault}", env={**os.environ, "FAKE_FAULT": fault})
        assert_sentinels(shots, jout, snap, jdata, f"ayirici fault={fault}")

    # Protected repo dir, symlink, FIFO, /dev/null, ELF32, bad fixture
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--shots-dir", str(repo / "src")],
        "ayirici protected shots-dir",
    )
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--json-out", "/dev/null"],
        "ayirici /dev/null json-out",
    )
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--shots-dir", "bad\x07dir"],
        "ayirici control char",
    )
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(shots / "collide.png")],
        "ayirici json collides png",
    )
    elf32 = make_elf32_file(tmp / "ayirici_elf32")
    run_expect_fail([sys.executable, str(AYIRICI_PY), str(elf32), "--repo-root", str(repo)], "ayirici ELF32")

    sym_ed = tmp / "ayirici_sym_ed"
    os.symlink(editor, sym_ed)
    run_expect_fail([sys.executable, str(AYIRICI_PY), str(sym_ed), "--repo-root", str(repo)], "ayirici symlink editor")

    sym_png = shots / "evil.png"
    os.symlink(FIX_PNG, sym_png)
    run_expect_fail(base_cmd, "ayirici symlink png in shots-dir")
    sym_png.unlink()

    fifo_path = tmp / "ayirici.fifo"
    os.mkfifo(fifo_path)
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(repo), "--json-out", str(fifo_path)],
        "ayirici FIFO json-out",
    )

    bad_repo = make_synthetic_repo(tmp / "ayirici_bad_fix")
    corrupt_png = bytearray(FIX_PNG.read_bytes())
    corrupt_png[-10] ^= 0xFF
    (bad_repo / "tests/fixtures/images/red.png").write_bytes(bytes(corrupt_png))
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(bad_repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "ayirici corrupt red.png",
    )
    assert_sentinels(shots, jout, snap, jdata, "ayirici corrupt red.png")
    oob_ihdr = struct.pack(">IIBBBBB", 2, 1, 8, 3, 0, 0, 0)
    oob_png = (PNG_SIG + make_chunk(b"IHDR", oob_ihdr) + make_chunk(b"PLTE", bytes(3))
               + make_chunk(b"IDAT", zlib.compress(bytes((0, 0, 1)))) + make_chunk(b"IEND", b""))
    (bad_repo / "tests/fixtures/images/red.png").write_bytes(oob_png)
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(bad_repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "ayirici oob palette red.png",
    )
    assert_sentinels(shots, jout, snap, jdata, "ayirici oob palette red.png")
    assert_sentinels(shots, jout, snap, jdata, "ayirici corrupt red.png")

    (bad_repo / "tests/fixtures/images/red.png").write_bytes(FIX_PNG.read_bytes())
    (bad_repo / "tests/fixtures/audio/tone.wav").write_bytes(b"BAD-WAV")
    run_expect_fail(
        [sys.executable, str(AYIRICI_PY), str(editor), "--repo-root", str(bad_repo)],
        "ayirici corrupt tone.wav",
    )


def test_studyo_eslik(tmp: Path, wrapper: Path) -> None:
    repo = make_synthetic_repo(tmp / "eslik_repo")
    editor, player = populate_editor_dir(tmp / "eslik_bin", wrapper)
    fake_bin = tmp / "fake_bin"
    fake_bin.mkdir(parents=True, exist_ok=True)
    imp = fake_bin / "import"
    imp.write_text(FAKE_IMPORT_SRC.format(python=sys.executable), encoding="utf-8")
    imp.chmod(0o755)
    base_env = {**os.environ, "DISPLAY": ":99", "PATH": f"{fake_bin}{os.pathsep}{os.environ.get('PATH', '')}"}

    shots = tmp / "eslik_shots"
    jout = tmp / "eslik.json"
    for mode in ("rgba", "rgb", "indexed", "large_canvas_crop"):
        res = run_expect_ok(
            [
                sys.executable, str(ESLIK_PY), str(editor), str(player),
                "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(jout),
            ],
            f"studyo-eslik happy mode={mode}",
            env={**base_env, "FAKE_PNG_MODE": mode},
        )
        if "parity_ok viewport=320x200 state_diff=0 PAE=257 " not in res.stdout:
            raise AssertionError(f"Beklenen parity_ok satırı yok ({mode}): {res.stdout}")
        summary = json.loads(jout.read_text(encoding="utf-8"))
        if (summary["steps"] != 60 or summary["state_diff"] != 0
                or summary["pae_q16"] != 257.0
                or abs(summary["mae_q16"] - (257.0 / 3.0)) >= 1e-6):
            raise AssertionError(f"Beklenmeyen parity JSON ({mode}): {summary}")

    snap, jdata = seed_sentinels(shots, jout)
    base_cmd = [
        sys.executable, str(ESLIK_PY), str(editor), str(player),
        "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(jout),
    ]
    for fault in ("bad_parity_scene", "bad_steps", "nan_node", "state_mismatch", "crop_oob",
                  "bad_import_png", "extra_stream", "second_header", "split_idat", "oob_palette",
                  "oversized_rgb", "player_oversized_mismatch", "pae_high"):
        result = run_expect_fail(base_cmd, f"eslik fault={fault}", env={**base_env, "FAKE_FAULT": fault})
        if fault == "oversized_rgb":
            assert "PNG dönüşüm" in result.stdout + result.stderr, result
        elif fault == "player_oversized_mismatch":
            assert "PNG boyutu" in result.stdout + result.stderr, result
        assert_sentinels(shots, jout, snap, jdata, f"eslik fault={fault}")

    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(editor), "--repo-root", str(repo)],
        "eslik editor==player",
        env=base_env,
    )
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(player), "--repo-root", str(repo), "--pae-max", "nan"],
        "eslik pae-max nan",
        env=base_env,
    )
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(player), "--repo-root", str(repo), "--pae-max", "-1"],
        "eslik pae-max negative",
        env=base_env,
    )
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(player), "--repo-root", str(repo)],
        "eslik empty DISPLAY",
        env={**base_env, "DISPLAY": ""},
    )
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(player), "--repo-root", str(repo)],
        "eslik missing import binary",
        env={**base_env, "PATH": str(tmp / "empty_path")},
    )
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(player), "--repo-root", str(repo), "--shots-dir", str(repo / "docs")],
        "eslik protected shots-dir",
        env=base_env,
    )
    sym_pl = tmp / "eslik_sym_pl"
    os.symlink(player, sym_pl)
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(sym_pl), "--repo-root", str(repo)],
        "eslik symlink player",
        env=base_env,
    )
    fifo_path = tmp / "eslik.fifo"
    os.mkfifo(fifo_path)
    run_expect_fail(
        [sys.executable, str(ESLIK_PY), str(editor), str(player), "--repo-root", str(repo), "--json-out", str(fifo_path)],
        "eslik FIFO json-out",
        env=base_env,
    )
    assert_sentinels(shots, jout, snap, jdata, "eslik final sentinels")


def test_studyo_atlas(tmp: Path) -> None:
    repo = make_synthetic_repo(tmp / "atlas_repo")
    shots = tmp / "atlas_shots"
    jout = tmp / "atlas.json"

    res = run_expect_ok(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "studyo-atlas happy",
    )
    if "atlas_ok grid=32x32+m2s4 reorder=yurume[2,1] broken=ziplama[jump_0] bad_rollback=sha_match" not in res.stdout:
        raise AssertionError(f"Beklenen atlas_ok satırı yok: {res.stdout}")
    summary = json.loads(jout.read_text(encoding="utf-8"))
    if not summary["rollback_verified"] or summary["v1_sha256"] == summary["v2_sha256"] or len(summary["shots"]) != 2:
        raise AssertionError(f"Beklenmeyen atlas JSON: {summary}")

    snap, jdata = seed_sentinels(shots, jout)
    bad_ver_repo = make_synthetic_repo(tmp / "atlas_bad_ver", version="not-semver")
    run_expect_fail(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(bad_ver_repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "atlas bad VERSION",
    )
    assert_sentinels(shots, jout, snap, jdata, "atlas bad VERSION")

    sym_repo = make_synthetic_repo(tmp / "atlas_sym_mod")
    (sym_repo / "scripts/atlas-aktar.py").unlink()
    os.symlink(ATLAS_AKTAR_PY, sym_repo / "scripts/atlas-aktar.py")
    run_expect_fail(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(sym_repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "atlas symlink atlas-aktar.py",
    )
    assert_sentinels(shots, jout, snap, jdata, "atlas symlink atlas-aktar.py")

    broken_repo = make_synthetic_repo(tmp / "atlas_broken_mod")
    (broken_repo / "scripts/atlas-aktar.py").write_text("def init_atlas(): pass\n", encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(broken_repo), "--shots-dir", str(shots), "--json-out", str(jout)],
        "atlas incomplete module",
    )
    assert_sentinels(shots, jout, snap, jdata, "atlas incomplete module")

    run_expect_fail(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(repo), "--shots-dir", str(repo / "assets")],
        "atlas protected shots-dir",
    )
    run_expect_fail(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(repo), "--json-out", "/dev/null"],
        "atlas /dev/null json-out",
    )
    run_expect_fail(
        [sys.executable, str(ATLAS_PY), "--repo-root", str(repo), "--shots-dir", str(shots), "--json-out", str(shots / "x.png")],
        "atlas json collides png",
    )
    assert_sentinels(shots, jout, snap, jdata, "atlas final sentinels")

    atlas_mod = load_module("atlas_mod", ATLAS_PY)
    good_rgba = make_png_rgba(2, 1, (10, 20, 30, 255))
    bad_atlas_pngs = {
        "extra_stream": good_rgba[:-12] + make_chunk(b"IDAT", zlib.compress(b"extra")) + good_rgba[-12:],
        "second_header": good_rgba[:33] + good_rgba[8:],
        "split_idat": good_rgba[:33] + make_chunk(b"IDAT", b"") + make_chunk(b"tEXt", b"k\0v") + good_rgba[33:],
        "rgb8": make_png_rgb(2, 1, (10, 20, 30)),
    }
    probe = tmp / "atlas_probe.png"
    for label, payload in bad_atlas_pngs.items():
        probe.write_bytes(payload)
        try:
            atlas_mod._read_png_validated(probe, label)
        except ValueError as exc:
            if "PNG" not in str(exc):
                raise AssertionError(f"atlas {label} beklenmeyen hata metni: {exc}")
        else:
            raise AssertionError(f"atlas {label} reddedilmedi")
    sub_rgba = (PNG_SIG + make_chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 1, 8, 6, 0, 0, 0))
                + make_chunk(b"IDAT", zlib.compress(bytes((1, 10, 20, 30, 255, 5, 6, 7, 0))))
                + make_chunk(b"IEND", b""))
    probe.write_bytes(sub_rgba)
    aw, ah, _, pixels, _ = atlas_mod._read_png_validated(probe, "sub_rgba")
    if (aw, ah, pixels) != (2, 1, bytes((10, 20, 30, 255, 15, 26, 37, 255))):
        raise AssertionError(f"atlas sub RGBA çözümlenmesi hatalı: {(aw, ah, pixels)}")


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str)
        driver_py = tmp / "fake_driver.py"
        driver_py.write_text(FAKE_DRIVER_SRC, encoding="utf-8")
        wrapper = build_elf_wrapper(tmp / "fake_elf_wrapper", driver_py)
        test_studyo_ayirici(tmp, wrapper)
        test_studyo_eslik(tmp, wrapper)
        test_studyo_atlas(tmp)
    print("STUDIO_SPLITTER_PARITY_ATLAS_OK")


if __name__ == "__main__":
    main()
