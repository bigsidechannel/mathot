"""D7.18: studyo-sprite-anim.py, studyo-atlas-anim.py ve studyo-kurtarma.py regresyon testi."""
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

ROOT = Path(__file__).resolve().parents[1]
SPRITE_PY = ROOT / "scripts/studyo-sprite-anim.py"
ATLAS_PY = ROOT / "scripts/studyo-atlas-anim.py"
RECOVERY_PY = ROOT / "scripts/studyo-kurtarma.py"
PROTECTED_DIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def make_png_bytes(
    width: int,
    height: int,
    rgba: tuple[int, int, int, int],
    *,
    bad_crc: bool = False,
) -> bytes:
    row = b"\x00" + bytes(rgba) * width
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = png_chunk(b"IDAT", zlib.compress(row * height, 1))
    if bad_crc:
        idat = idat[:-1] + bytes([idat[-1] ^ 0xFF])
    return PNG_SIG + png_chunk(b"IHDR", ihdr) + idat + png_chunk(b"IEND", b"")


def make_synthetic_repo(base: Path, *, version: str = "1.43.0") -> Path:
    repo = base / "syn_repo"
    for d in PROTECTED_DIRS:
        (repo / d).mkdir(parents=True, exist_ok=True)
    (repo / "VERSION").write_text(f"{version}\n", encoding="utf-8")
    fix = repo / "tests/fixtures/images"
    fix.mkdir(parents=True, exist_ok=True)
    (fix / "red.png").write_bytes(make_png_bytes(8, 8, (255, 0, 0, 255)))
    (fix / "green.png").write_bytes(make_png_bytes(8, 8, (0, 255, 0, 255)))
    return repo


def run_case(cmd, label, env):
    start = time.monotonic()
    try:
        return subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30, check=False)
    finally:
        if os.environ.get("MATHOT_TEST_TIMINGS") == "1":
            print(f"{time.monotonic() - start:.3f} {label}", flush=True)


def run_expect_ok(
    cmd: list[str], label: str, env: dict[str, str] | None = None
) -> subprocess.CompletedProcess[str]:
    res = run_case(cmd, label, env)
    if res.returncode != 0:
        raise AssertionError(
            f"{label} beklenmeyen hata (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def run_expect_fail(
    cmd: list[str], label: str, env: dict[str, str] | None = None
) -> subprocess.CompletedProcess[str]:
    res = run_case(cmd, label, env)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined or "Traceback" in combined:
        raise AssertionError(
            f"{label} beklenen biçimde reddedilmedi (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def build_elf_wrapper(dest: Path, driver_py: Path) -> Path:
    cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not cc:
        raise RuntimeError("ELF64 sarmalayıcı derlemek için C derleyicisi bulunamadı.")
    # Yapay editör ve oyuncu yalnız standart kitaplık kullanır.
    src = (
        "#include <stdlib.h>\n"
        "#include <unistd.h>\n"
        "int main(int argc, char **argv) {\n"
        "  char **nargv = calloc((size_t)argc + 4, sizeof(char *));\n"
        "  if (!nargv) return 127;\n"
        f'  nargv[0] = "{sys.executable}";\n'
        '  nargv[1] = "-S";\n'
        f'  nargv[2] = "{driver_py}";\n'
        "  for (int i = 0; i < argc; ++i) nargv[i + 3] = argv[i];\n"
        "  nargv[argc + 3] = NULL;\n"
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


def make_elf32_file(dest: Path) -> Path:
    buf = bytearray(64)
    buf[0:4] = b"\x7fELF"
    buf[4] = 1  # ELF32
    buf[5] = 1  # little-endian
    struct.pack_into("<H", buf, 18, 0x03)
    dest.write_bytes(bytes(buf))
    dest.chmod(0o755)
    return dest


def populate_build_dir(bdir: Path, wrapper: Path) -> tuple[Path, Path]:
    (bdir / "editor-data").mkdir(parents=True, exist_ok=True)
    (bdir / "editor-data/font.bin").write_bytes(b"FONT")
    ed = bdir / "mathot-editor"
    pl = bdir / "mathot-player"
    shutil.copy2(wrapper, ed)
    shutil.copy2(wrapper, pl)
    ed.chmod(0o755)
    pl.chmod(0o755)
    return ed, pl


def snapshot_dir(d: Path) -> dict[str, bytes]:
    return {p.name: p.read_bytes() for p in sorted(d.iterdir()) if p.is_file()}


FAKE_DRIVER_SRC = r'''import json
import os
from pathlib import Path
import struct
import sys
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def fnv1a64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def checksummed(tag: str, body: str, *, corrupt: bool = False) -> bytes:
    raw = body.encode("utf-8")
    digest = fnv1a64(raw)
    if corrupt:
        digest = ("0" if digest[0] != "0" else "1") + digest[1:]
    return f"{tag}\nchecksum={digest}\n".encode("utf-8") + raw


def png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def write_png(
    path: Path,
    width: int,
    height: int,
    rgba: tuple[int, int, int, int],
    *,
    corner_rgba: tuple[int, int, int, int] | None = None,
    bad_crc: bool = False,
) -> None:
    row = bytes([0]) + bytes(rgba) * width
    raw = bytearray(row) * height
    if corner_rgba is not None:
        raw[1:5] = bytes(corner_rgba)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = png_chunk(b"IDAT", zlib.compress(raw, 1))
    if bad_crc:
        idat = idat[:-1] + bytes([idat[-1] ^ 0xFF])
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(PNG_SIG + png_chunk(b"IHDR", ihdr) + idat + png_chunk(b"IEND", b""))


def make_trace(is_atlas: bool, mode_id: int, *, short: bool = False, flip: bool = False) -> str:
    count = 23 if short else 24
    lines = []
    for f in range(count):
        if f < 12:
            cur, fin = 0, 0
            ref = "assets/hero.atlas.json#walk_0" if is_atlas else "assets/red.png"
        elif f < 23:
            cur, fin = 1, 0
            ref = "assets/hero.atlas.json#walk_1" if is_atlas else "assets/green.png"
        else:
            if mode_id == 1:
                cur, fin = 0, 0
                ref = "assets/hero.atlas.json#walk_0" if is_atlas else "assets/red.png"
            else:
                cur, fin = 1, 1
                ref = "assets/hero.atlas.json#walk_1" if is_atlas else "assets/green.png"
        if flip and f == 0:
            cur = 1
        key = "atlas" if is_atlas else "asset"
        lines.append(f"frame={f} node=1 current={cur} elapsed_ns={f * 16666666} finished={fin} {key}={ref}")
    return "\n".join(lines) + "\n"


def handle_player(args: list[str], fault: str) -> int:
    if fault == "player_fail":
        sys.stderr.write("player boom\n")
        return 1
    proj = Path(args[args.index("--project") + 1])
    trace_idx = args.index("--anim-trace")
    trace_path = Path(args[trace_idx + 1])
    shots = [Path(a) for a in args[trace_idx + 2 :] if not a.startswith("-")]
    anim_text = (proj / "scenes/main.mtscene.anim").read_text(encoding="utf-8")
    is_atlas = "|atlas|" in anim_text
    mode_id = 0 if "clip|1|0|2" in anim_text else 1
    trace_path.write_text(
        make_trace(is_atlas, mode_id, flip=(fault == "trace_mismatch")),
        encoding="utf-8",
    )
    red = (255, 0, 0, 255)
    green = (0, 255, 0, 255)
    if len(shots) >= 1:
        if fault == "transparent_red":
            # Renk doğru olsa da RGB8 anahtar rengi bu kareyi görünmez yapar.
            header = struct.pack(">IIBBBBB", 16, 16, 8, 2, 0, 0, 0)
            key = struct.pack(">HHH", *red[:3])
            pixels = (bytes([0]) + bytes(red[:3]) * 16) * 16
            shots[0].parent.mkdir(parents=True, exist_ok=True)
            shots[0].write_bytes(PNG_SIG + png_chunk(b"IHDR", header)
                                 + png_chunk(b"tRNS", key)
                                 + png_chunk(b"IDAT", zlib.compress(pixels))
                                 + png_chunk(b"IEND", b""))
        else:
            write_png(shots[0], 16, 16, green if fault == "bad_center_color" else red)
    if len(shots) >= 2:
        write_png(shots[1], 16, 16, green)
    if len(shots) >= 3:
        end_color = red if mode_id == 1 else green
        write_png(shots[2], 16, 16, end_color, bad_crc=(fault == "bad_png_crc"))
    return 0


def handle_sprite_anim(args: list[str], fault: str) -> int:
    flag = args[0]
    is_atlas = os.environ.get("MATHOT_TEST_ATLAS") == "1"
    mode_id = 0 if os.environ.get("MATHOT_TEST_SPRITE_ANIM_MODE") == "once" else 1

    if flag in ("--test-sprite-anim-save", "--test-sprite-anim-save-compact"):
        proj = Path(args[1])
        before_png = Path(args[4]) if args[4] else None
        after_png = Path(args[5]) if args[5] else None
        w, h = (960, 660) if flag.endswith("-compact") else (1360, 824)
        (proj / "scenes").mkdir(parents=True, exist_ok=True)
        (proj / "assets").mkdir(parents=True, exist_ok=True)

        pbody = "name=AnimTest\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n"
        (proj / "project.mtproj").write_bytes(
            checksummed("mathot-project-v1", pbody, corrupt=(fault == "bad_mtproj_fnv"))
        )
        sbody = "count=1\nnode|1|0|00000000|00000000|00000000|3f800000|3f800000|1|Hero|assets/red.png\n"
        (proj / "scenes/main.mtscene").write_bytes(
            checksummed("mathot-scene-v1", sbody, corrupt=(fault == "bad_mtscene_fnv"))
        )
        if is_atlas:
            (proj / "scenes/main.mtscene.anim").write_text(
                f"mathot-anim-v2\nmode={mode_id}\ncount=0\nclips=1\nclip|1|{mode_id}|2\n"
                "cframe|0|150000000|atlas|assets/hero.atlas.json|walk_0\n"
                "cframe|1|200000000|atlas|assets/hero.atlas.json|walk_1\n",
                encoding="utf-8",
            )
            (proj / "assets/hero.atlas.json").write_text(
                json.dumps({
                    "format": "mathot-atlas-v1",
                    "image": "sheet.png",
                    "cell_w": 16,
                    "cell_h": 16,
                    "frames": [{"id": "walk_0"}, {"id": "walk_1"}],
                }),
                encoding="utf-8",
            )
            write_png(proj / "assets/sheet.png", 32, 16, (255, 0, 0, 255))
            if after_png is not None:
                write_png(after_png, w, h, (20, 20, 28, 255), bad_crc=(fault == "bad_png_crc"))
            print(f"atlas_ui_bounds size={w}x{h} atlas_btns=6 atlas_overlap=0")
            print(f"atlas_save_ok size={w}x{h} clips=1 frames=2 mode={mode_id} ms=150,200 bind=1 play_guard=1 reload=1")
        else:
            (proj / "scenes/main.mtscene.anim").write_text(
                f"mathot-anim-v2\nmode={mode_id}\ncount=0\nclips=1\nclip|1|{mode_id}|2\n"
                "cframe|0|150000000|png|assets/red.png\n"
                "cframe|1|200000000|png|assets/green.png\n",
                encoding="utf-8",
            )
            write_png(proj / "assets/red.png", 8, 8, (255, 0, 0, 255))
            write_png(proj / "assets/green.png", 8, 8, (0, 255, 0, 255))
            if before_png is not None:
                write_png(before_png, w, h, (20, 20, 28, 255))
            if after_png is not None:
                corner = None if fault == "same_before_after" else (255, 255, 255, 255)
                write_png(
                    after_png,
                    w,
                    h,
                    (20, 20, 28, 255),
                    corner_rgba=corner,
                    bad_crc=(fault == "bad_png_crc"),
                )
            print(f"sprite_anim_ui_bounds size={w}x{h} add=1 bind=1 next=1")
            print(f"sprite_anim_save_ok size={w}x{h} clips=1 frames=2 mode={mode_id} ms=150,200 bind=1 play_guard=1 next_fallback=0")
        if fault == "save_fail":
            return 1
        return 0

    if flag == "--test-sprite-anim-reopen":
        if is_atlas:
            print(f"atlas_reopen_ok clips=1 frames=2 mode={mode_id} ids=walk_0,walk_1 cleanup=1")
        else:
            print(f"sprite_anim_reopen_ok clips=1 frames=2 mode={mode_id} ms=150,200 src=assets/red.png,assets/green.png")
        return 0

    if flag == "--test-sprite-anim-switch":
        proj = Path(args[1])
        (proj / "scenes").mkdir(parents=True, exist_ok=True)
        (proj / "project.mtproj").write_bytes(
            checksummed("mathot-project-v1", "name=Sw\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n")
        )
        (proj / "scenes/main.mtscene").write_bytes(
            checksummed("mathot-scene-v1", "count=1\nnode|1|0|00000000|00000000|00000000|3f800000|3f800000|1|A|assets/red.png\n")
        )
        (proj / "scenes/scene2.mtscene").write_bytes(
            checksummed("mathot-scene-v1", "count=1\nnode|10|0|00000000|00000000|00000000|3f800000|3f800000|1|B|assets/green.png\n")
        )
        (proj / "scenes/main.mtscene.anim").write_text(
            "mathot-anim-v2\nmode=1\ncount=0\nclips=1\nclip|1|1|2\n"
            "cframe|0|100000000|png|assets/red.png\ncframe|1|100000000|png|assets/green.png\n",
            encoding="utf-8",
        )
        (proj / "scenes/scene2.mtscene.anim").write_text(
            "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|10|0|2\n"
            "cframe|0|100000000|png|assets/green.png\ncframe|1|100000000|png|assets/red.png\n",
            encoding="utf-8",
        )
        print("sprite_anim_switch_ok restart=1 switch_s2=1 restore_s1=1")
        return 0

    if flag == "--test-sprite-anim-format":
        if is_atlas:
            print("atlas_format_ok bad_atlas=1 reimport_preserve=1 reorder=1")
        else:
            print("sprite_anim_format_ok v1=1 bad_rejected=14 atomic_preserved=1")
        return 0

    if flag == "--test-sprite-anim-missing":
        if is_atlas:
            print("atlas_missing_ok diag=1 status=1")
        else:
            print("sprite_anim_missing_ok diag=1 status=1")
        return 0

    if flag == "--test-sprite-anim-empty":
        proj_dir = Path(args[1]).parent
        (proj_dir / "scenes/main.mtscene.anim").write_text(
            "mathot-anim-v2\nmode=1\ncount=0\nclips=1\nclip|1|1|0\n",
            encoding="utf-8",
        )
        print("sprite_anim_empty_ok count=0 saved=1 play_safe=1 diag=0")
        return 0

    if flag == "--test-sprite-anim-parity":
        proj_dir = Path(args[1]).parent
        trace_path = Path(args[2])
        shot0 = Path(args[3]) if args[3] else None
        shot1 = Path(args[4]) if args[4] else None
        anim_text = (proj_dir / "scenes/main.mtscene.anim").read_text(encoding="utf-8")
        mode_id = 0 if "clip|1|0|2" in anim_text else 1
        trace_path.write_text(
            make_trace(is_atlas, mode_id, short=(fault == "short_trace")),
            encoding="utf-8",
        )
        if shot0 is not None:
            write_png(shot0, 16, 16, (255, 0, 0, 255))
        if shot1 is not None:
            write_png(shot1, 16, 16, (0, 255, 0, 255))
        end_cur = 0 if mode_id == 1 else 1
        end_fin = 0 if mode_id == 1 else 1
        prefix = "atlas_parity_editor_ok" if is_atlas else "sprite_anim_parity_editor_ok"
        print(f"{prefix} mode={mode_id} frames=24 end_current={end_cur} end_finished={end_fin} center_rgb=1")
        return 0

    return 2


def handle_recovery(args: list[str], fault: str) -> int:
    flag = args[0]
    proj = Path(args[1])
    scenes = proj / "scenes"
    scene_file = scenes / "main.mtscene"
    autosave_file = scenes / "main.mtscene.autosave"
    rules_file = scenes / "main.mtscene.rules"
    origin_body = "count=1\nnode|1|0|00000000|00000000|00000000|3f800000|3f800000|1|Oyuncu|sprites/player.png\n"
    moved_body = "count=1\nnode|1|0|40880000|bfc00000|00000000|3f800000|3f800000|1|Oyuncu|sprites/player.png\n"

    if flag == "--test-recovery-prep":
        scenes.mkdir(parents=True, exist_ok=True)
        (proj / "assets").mkdir(parents=True, exist_ok=True)
        (proj / "project.mtproj").write_bytes(
            checksummed("mathot-project-v1", "name=Kurtarma\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n")
        )
        scene_file.write_bytes(checksummed("mathot-scene-v1", origin_body))
        autosave_file.write_bytes(
            checksummed("mathot-scene-v1", moved_body, corrupt=(fault == "bad_autosave_fnv"))
        )
        print("recovery_prep_ok")
        return 0

    if flag in ("--test-recovery-discard", "--test-recovery-discard-compact"):
        if fault != "keep_autosave" and autosave_file.exists():
            autosave_file.unlink()
        print("recovery_discard_ok x=0.00 y=0.00 ui=1 play_guard=1")
        return 0

    if flag == "--test-recovery-corrupt":
        print("recovery_corrupt_ok preserved=1 x=0.00 y=0.00")
        return 0

    if flag == "--test-recovery-apply":
        if autosave_file.exists():
            autosave_file.unlink()
        scene_file.write_bytes(
            checksummed("mathot-scene-v1", moved_body, corrupt=(fault == "bad_apply_fnv"))
        )
        print("recovery_apply_ok x=4.25 y=-1.50 ui=1 undo=1 redo=1")
        return 0

    if flag == "--test-recovery-migrate":
        mig_body = (
            "count=2\n"
            "node|1|0|00000000|00000000|00000000|3f800000|3f800000|1|Oyuncu|sprites/player.png\n"
            "node|2|0|40000000|3f800000|00000000|3f800000|3f800000|1|Tasindi|sprites/goal.png\n"
        )
        scene_file.write_bytes(checksummed("mathot-scene-v1", mig_body))
        rules_file.write_bytes(
            checksummed("mathot-rules-v1", "rule|0|0|1|0|3.0000|0|\n", corrupt=(fault == "bad_rules_fnv"))
        )
        print("migrate_state engine=1.28.0 nodes=2 rules=1")
        return 0

    if flag == "--test-recovery-verify":
        p_text = (proj / "project.mtproj").read_text(encoding="utf-8")
        eng = "1.43.0"
        for line in p_text.splitlines():
            if line.startswith("engine="):
                eng = line.split("=", 1)[1]
        s_text = scene_file.read_text(encoding="utf-8")
        nodes = 2 if "count=2" in s_text else 1
        rules = 1 if rules_file.exists() else 0
        x, y = ("4.25", "-1.50") if "40880000|bfc00000" in s_text else ("0.00", "0.00")
        print(f"verify_state engine={eng} nodes={nodes} rules={rules} x={x} y={y}")
        return 0

    return 2


def main() -> int:
    args = sys.argv[2:]
    fault = os.environ.get("FAKE_STUDIO_MODE", "ok")
    if "--project" in args:
        return handle_player(args, fault)
    if args and args[0].startswith("--test-sprite-anim-"):
        return handle_sprite_anim(args, fault)
    if args and args[0].startswith("--test-recovery-"):
        return handle_recovery(args, fault)
    sys.stderr.write(f"unexpected args: {args}\n")
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
'''


def test_studyo_sprite_anim(tmp: Path, wrapper: Path) -> None:
    base = tmp / "sprite"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bdir = base / "build"
    ed, pl = populate_build_dir(bdir, wrapper)
    shots = base / "shots"
    shots.mkdir()
    (shots / "stale.png").write_bytes(b"STALE_PNG")
    (shots / "stale.trace").write_bytes(b"STALE_TRACE")
    jout = base / "sprite.json"

    ok = run_expect_ok(
        [sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-sprite-anim happy",
    )
    assert "SPRITE_ANIM_ALL_OK" in ok.stdout
    assert not (shots / "stale.png").exists()
    assert not (shots / "stale.trace").exists()
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert len(data["files"]) == 18
    assert data["switch_ok"] and data["format_ok"] and data["missing_ok"] and data["empty_ok"]

    # $studio/fixtures fallback
    studio = base / "studio"
    (studio / "fixtures/images").mkdir(parents=True)
    (studio / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    shutil.copy2(syn / "tests/fixtures/images/red.png", studio / "fixtures/images/red.png")
    shutil.copy2(syn / "tests/fixtures/images/green.png", studio / "fixtures/images/green.png")
    shots2 = base / "shots2"
    run_expect_ok(
        [sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(shots2), "--repo-root", str(studio)],
        "studyo-sprite-anim $studio/fixtures",
    )

    # Failure preservation
    snap_before = snapshot_dir(shots)
    guard_json = b'{"keep":"sprite"}\n'
    jout.write_bytes(guard_json)
    for fault in (
        "save_fail",
        "bad_mtproj_fnv",
        "bad_mtscene_fnv",
        "bad_png_crc",
        "same_before_after",
        "short_trace",
        "trace_mismatch",
        "bad_center_color",
        "transparent_red",
        "player_fail",
    ):
        result = run_expect_fail(
            [sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn)],
            f"sprite fault={fault}",
            env={**os.environ, "FAKE_STUDIO_MODE": fault},
        )
        if fault == "transparent_red":
            assert "expect=red rgba=(255,0,0,0)" in result.stdout + result.stderr, result
        assert snapshot_dir(shots) == snap_before, f"{fault} shots bozuldu"
        assert jout.read_bytes() == guard_json, f"{fault} JSON bozuldu"

    # Input / symlink / device / protected rejections
    non_elf = base / "not_elf"
    non_elf.write_text("#!/bin/sh\necho hi\n", encoding="utf-8")
    non_elf.chmod(0o755)
    elf32 = make_elf32_file(base / "elf32")
    bad_fix = base / "bad_fix"
    bad_fix.mkdir()
    (bad_fix / "red.png").write_bytes(make_png_bytes(8, 8, (255, 0, 0, 255), bad_crc=True))
    (bad_fix / "green.png").write_bytes(make_png_bytes(8, 8, (0, 255, 0, 255)))
    sym_shots = base / "sym_shots"
    sym_shots.symlink_to(shots)
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    fifo = base / "fifo_node"
    os.mkfifo(fifo)
    sym_png_dir = base / "sym_png_dir"
    sym_png_dir.mkdir()
    (sym_png_dir / "old.png").symlink_to(syn / "tests/fixtures/images/red.png")
    bad_ed_data_dir = base / "bad_build"
    populate_build_dir(bad_ed_data_dir, wrapper)
    (bad_ed_data_dir / "editor-data/link").symlink_to(syn / "VERSION")

    for cmd, label in [
        ([sys.executable, str(SPRITE_PY), str(non_elf), str(pl), "--repo-root", str(syn)], "non-ELF editor"),
        ([sys.executable, str(SPRITE_PY), str(elf32), str(pl), "--repo-root", str(syn)], "ELF32 editor"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(ed), "--repo-root", str(syn)], "editor equals player"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(bad_ed_data_dir / "mathot-player"), "--repo-root", str(syn)], "symlink in editor-data"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--fixtures", str(bad_fix), "--repo-root", str(syn)], "corrupt PNG fixture"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(sym_shots), "--repo-root", str(syn)], "symlink shots-dir"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(sym_png_dir), "--repo-root", str(syn)], "symlink png inside shots-dir"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(syn / "scripts/shots"), "--repo-root", str(syn)], "protected shots-dir"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", "/dev/null", "--repo-root", str(syn)], "/dev/null shots-dir"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--shots-dir", str(base / "AUX"), "--repo-root", str(syn)], "AUX shots-dir"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--json-out", str(fifo), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
        ([sys.executable, str(SPRITE_PY), str(ed), str(pl), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "NUL json"),
    ]:
        run_expect_fail(cmd, f"sprite {label}")


def test_studyo_atlas_anim(tmp: Path, wrapper: Path) -> None:
    base = tmp / "atlas"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bdir = base / "build"
    ed, pl = populate_build_dir(bdir, wrapper)
    shots = base / "shots"
    shots.mkdir()
    (shots / "stale.png").write_bytes(b"STALE_ATLAS")
    jout = base / "atlas.json"

    ok = run_expect_ok(
        [sys.executable, str(ATLAS_PY), str(ed), str(pl), "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-atlas-anim happy",
    )
    assert "ATLAS_ANIM_ALL_OK shots_count=4" in ok.stdout
    assert not (shots / "stale.png").exists()
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert data["shots_count"] == 4
    assert len(data["shots"]) == 4

    snap_before = snapshot_dir(shots)
    guard_json = b'{"keep":"atlas"}\n'
    jout.write_bytes(guard_json)
    for fault in (
        "save_fail",
        "bad_mtproj_fnv",
        "bad_mtscene_fnv",
        "bad_png_crc",
        "short_trace",
        "trace_mismatch",
        "bad_center_color",
        "transparent_red",
        "player_fail",
    ):
        result = run_expect_fail(
            [sys.executable, str(ATLAS_PY), str(ed), str(pl), "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn)],
            f"atlas fault={fault}",
            env={**os.environ, "FAKE_STUDIO_MODE": fault},
        )
        if fault == "transparent_red":
            assert "expect=red rgba=(255,0,0,0)" in result.stdout + result.stderr, result
        assert snapshot_dir(shots) == snap_before, f"{fault} atlas shots bozuldu"
        assert jout.read_bytes() == guard_json, f"{fault} atlas JSON bozuldu"

    sym_shots = base / "sym_shots"
    sym_shots.symlink_to(shots)
    sym_png_dir = base / "sym_png_dir"
    sym_png_dir.mkdir()
    (sym_png_dir / "old.png").symlink_to(syn / "tests/fixtures/images/red.png")
    for cmd, label in [
        ([sys.executable, str(ATLAS_PY), str(ed), str(pl), "--shots-dir", str(sym_shots), "--repo-root", str(syn)], "symlink shots-dir"),
        ([sys.executable, str(ATLAS_PY), str(ed), str(pl), "--shots-dir", str(sym_png_dir), "--repo-root", str(syn)], "symlink png in shots-dir"),
        ([sys.executable, str(ATLAS_PY), str(ed), str(pl), "--shots-dir", str(base / "CON"), "--repo-root", str(syn)], "CON shots-dir"),
        ([sys.executable, str(ATLAS_PY), str(ed), str(pl), "--json-out", "/dev/null", "--repo-root", str(syn)], "/dev/null json"),
        ([sys.executable, str(ATLAS_PY), str(ed), str(pl), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
    ]:
        run_expect_fail(cmd, f"atlas {label}")


def test_studyo_kurtarma(tmp: Path, wrapper: Path) -> None:
    base = tmp / "recovery"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bdir = base / "build"
    ed, _ = populate_build_dir(bdir, wrapper)
    jout = base / "recovery.json"

    ok = run_expect_ok(
        [sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-kurtarma happy",
    )
    assert "recovery_ok discard=(0.00,0.00) apply=(4.25,-1.50)" in ok.stdout
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert data["migrated_version"] == "1.43.0"
    assert data["rollback_version"] == "1.28.0"

    guard_json = b'{"keep":"recovery"}\n'
    jout.write_bytes(guard_json)
    for fault in ("bad_autosave_fnv", "keep_autosave", "bad_apply_fnv", "bad_rules_fnv"):
        run_expect_fail(
            [sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(jout), "--repo-root", str(syn)],
            f"recovery fault={fault}",
            env={**os.environ, "FAKE_STUDIO_MODE": fault},
        )
        assert jout.read_bytes() == guard_json, f"{fault} recovery JSON bozuldu"

    legacy_repo = base / "legacy_ver_repo"
    legacy_repo.mkdir()
    (legacy_repo / "VERSION").write_text("1.28.0\n", encoding="utf-8")
    non_elf = base / "not_elf"
    non_elf.write_text("#!/bin/sh\necho hi\n", encoding="utf-8")
    non_elf.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    fifo = base / "fifo_node"
    os.mkfifo(fifo)

    for cmd, label in [
        ([sys.executable, str(RECOVERY_PY), str(non_elf), "--repo-root", str(syn)], "non-ELF editor"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--repo-root", str(legacy_repo)], "VERSION equals 1.28.0"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(fifo), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--json-out", "/dev/null", "--repo-root", str(syn)], "/dev/null json"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "NUL json"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
        ([sys.executable, str(RECOVERY_PY), str(ed), "--json-out", str(ed), "--repo-root", str(syn)], "colliding json"),
    ]:
        run_expect_fail(cmd, f"recovery {label}")


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        driver_py = tmp / "fake_studio_driver.py"
        driver_py.write_text(FAKE_DRIVER_SRC, encoding="utf-8")
        wrapper = build_elf_wrapper(tmp / "fake_elf_wrapper", driver_py)
        test_studyo_sprite_anim(tmp, wrapper)
        test_studyo_atlas_anim(tmp, wrapper)
        test_studyo_kurtarma(tmp, wrapper)
    print("STUDIO_ANIM_RECOVERY_OK")


if __name__ == "__main__":
    main()
