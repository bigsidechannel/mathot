"""D7.19: studyo-birlestir.py, studyo-anim.py ve studyo-performans.py regresyon testi."""
import importlib.util
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parents[1]
MERGE_PY = ROOT / "scripts/studyo-birlestir.py"
ANIM_PY = ROOT / "scripts/studyo-anim.py"
PERF_PY = ROOT / "scripts/studyo-performans.py"
SAHNE_BIRLESTIR_PY = ROOT / "scripts/sahne-birlestir.py"
PROTECTED_DIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def make_pe64_bytes(machine: int = 0x8664, payload: bytes = b"mathot-pe64") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", machine, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def make_synthetic_repo(base: Path, *, version: str = "1.43.0") -> Path:
    repo = base / "syn_repo"
    for d in PROTECTED_DIRS:
        (repo / d).mkdir(parents=True, exist_ok=True)
    (repo / "VERSION").write_text(f"{version}\n", encoding="utf-8")
    shutil.copy2(SAHNE_BIRLESTIR_PY, repo / "scripts/sahne-birlestir.py")
    return repo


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


def make_elf32_file(dest: Path) -> Path:
    buf = bytearray(64)
    buf[0:4] = b"\x7fELF"
    buf[4] = 1
    buf[5] = 1
    struct.pack_into("<H", buf, 18, 0x03)
    dest.write_bytes(bytes(buf))
    dest.chmod(0o755)
    return dest


def populate_build_dir(bdir: Path, wrapper: Path) -> Path:
    (bdir / "editor-data").mkdir(parents=True, exist_ok=True)
    (bdir / "editor-data/font.bin").write_bytes(b"FONT")
    ed = bdir / "mathot-editor"
    shutil.copy2(wrapper, ed)
    ed.chmod(0o755)
    return ed


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"Modül yüklenemedi: {path}")
    mod = importlib.util.module_from_spec(spec)
    with mock.patch.object(sys, "path", [str(path.parent), *sys.path]):
        spec.loader.exec_module(mod)
    return mod


def snapshot_dir(d: Path) -> dict[str, bytes]:
    return {p.name: p.read_bytes() for p in sorted(d.iterdir()) if p.is_file()}


FAKE_DRIVER_SRC = r'''import os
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


def checksummed(tag: str, body: str) -> bytes:
    raw = body.encode("utf-8")
    return f"{tag}\nchecksum={fnv1a64(raw)}\n".encode("utf-8") + raw


def png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def make_png(
    w: int,
    h: int,
    rgba: tuple[int, int, int, int],
    *,
    level: int = 1,
    bad_crc: bool = False,
    trunc: bool = False,
    trailing_zlib: bool = False,
    split_idat: bool = False,
) -> bytes:
    row = b"\x00" + bytes(rgba) * w
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    stream = zlib.compress(row * h, level)
    if trailing_zlib:
        idat = png_chunk(b"IDAT", stream + b"x")
    elif split_idat:
        idat = png_chunk(b"IDAT", stream[:3]) + png_chunk(b"tEXt", b"k\0v") + png_chunk(b"IDAT", stream[3:])
    else:
        idat = png_chunk(b"IDAT", stream)
    if bad_crc:
        idat = idat[:-1] + bytes([idat[-1] ^ 0xFF])
    data = PNG_SIG + png_chunk(b"IHDR", ihdr) + idat + png_chunk(b"IEND", b"")
    if trunc:
        data = data[:-10]
    return data


def main() -> int:
    mode = os.environ.get("FAKE_STUDIO_MODE", "ok")
    args = sys.argv[2:]
    if not args:
        return 2
    flag = args[0]

    if flag == "--test-recovery-verify":
        if mode == "verify_fail":
            return 1
        proj = Path(args[1])
        mtproj_text = (proj / "project.mtproj").read_text(encoding="utf-8")
        engine = "0.0.0"
        for line in mtproj_text.splitlines():
            if line.startswith("engine="):
                engine = line.split("=", 1)[1]
        scene_lines = (proj / "scenes/main.mtscene").read_text(encoding="utf-8").splitlines()[2:]
        count = len(scene_lines)
        if mode == "verify_wrong_nodes":
            count += 1
        first_cols = scene_lines[0].split("|")
        fx = struct.unpack(">f", bytes.fromhex(first_cols[2]))[0]
        fy = struct.unpack(">f", bytes.fromhex(first_cols[3]))[0]
        if mode == "verify_wrong_xy":
            fx = 9.99
        print(f"verify_state engine={engine} nodes={count} rules=0 x={fx:.2f} y={fy:.2f}")
        return 0

    if flag in ("--test-anim-save", "--test-anim-save-compact"):
        is_compact = flag == "--test-anim-save-compact"
        w, h = (960, 660) if is_compact else (1360, 824)
        if is_compact and mode == "compact_save_fail":
            return 1
        before_png = Path(args[1])
        after_png = Path(args[2])
        scene_bytes = checksummed(
            "mathot-scene-v1",
            "1|0|00000000|00000000|00000000|3f800000|3f800000|1|Obj|sprites/a.png\n",
        )
        if mode == "bad_mtscene_fnv":
            scene_bytes = scene_bytes.replace(b"Obj", b"Bad", 1)
        Path("editor_scene.mtscene").write_bytes(scene_bytes)
        anim_text = (
            "mathot-anim-v1\nmode=1\ncount=3\n"
            "frame 0 150000000\nframe 2 200000000\nframe 1 100000000\n"
        )
        if mode == "bad_anim_header":
            anim_text = anim_text.replace("mathot-anim-v1", "mathot-anim-v9", 1)
        elif mode == "bad_anim_frames":
            anim_text = anim_text.replace("200000000", "250000000", 1)
        Path("editor_scene.mtscene.anim").write_text(anim_text, encoding="utf-8")
        if mode == "same_pixels_recompressed":
            before_png.write_bytes(make_png(w, h, (40, 80, 120, 255), level=0))
            after_png.write_bytes(make_png(w, h, (40, 80, 120, 255), level=9))
        else:
            before_png.write_bytes(
                make_png(
                    w, h, (200, 30, 30, 255),
                    bad_crc=(mode == "bad_png_crc"),
                    trunc=(mode == "bad_png_trunc"),
                    trailing_zlib=(mode == "bad_png_trailing_zlib"),
                    split_idat=(mode == "bad_png_split_idat"),
                )
            )
            after_png.write_bytes(make_png(w, h, (30, 200, 30, 255)))
        print("anim_save_ok frames=3 del=1 play_guard=1 mode=1")
        print(
            f"anim_save_detail size={w}x{h} frames=3 del=1 "
            "empty_reset=1 clean_dirty=1 play_guard=1 mode=1"
        )
        return 0

    if flag == "--test-anim-reload":
        if mode == "reload_fail":
            return 1
        if not Path("editor_scene.mtscene.anim").is_file():
            return 1
        if mode == "reload_bad_line":
            print("anim_reload_ok frames=3 order=0,1,2 ms=150,200,100 samples=18")
        else:
            print("anim_reload_ok frames=3 order=0,2,1 ms=150,200,100 samples=18")
        return 0

    if flag == "--test-perf":
        proj = Path(args[1])
        count = int(args[2])
        (proj / "scenes").mkdir(parents=True, exist_ok=True)
        proj_bytes = checksummed(
            "mathot-project-v1",
            "name=Perf\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n",
        )
        if mode == "perf_bad_mtproj_fnv":
            proj_bytes = proj_bytes.replace(b"Perf", b"Bozk", 1)
        (proj / "project.mtproj").write_bytes(proj_bytes)

        row_count = count - 1 if mode == "perf_wrong_scene_rows" else count
        rows = [
            f"{i + 1}|0|00000000|00000000|00000000|3f800000|3f800000|1|N{i + 1}|sprites/box.png"
            for i in range(row_count)
        ]
        scene_bytes = checksummed("mathot-scene-v1", "\n".join(rows) + "\n")
        if mode == "perf_bad_mtscene_fnv":
            scene_bytes = scene_bytes.replace(b"sprites/box.png", b"sprites/bad.png", 1)
        (proj / "scenes/main.mtscene").write_bytes(scene_bytes)

        tiles_text = "mathot-tiles-v9\n" if mode == "perf_bad_tiles_hdr" else "mathot-tiles-v1\n"
        (proj / "scenes/main.mtscene.tiles").write_text(tiles_text, encoding="utf-8")

        rules_bytes = checksummed("mathot-rules-v1", "")
        if mode == "perf_bad_rules_fnv":
            rules_bytes = rules_bytes.replace(b"checksum=", b"checksum=f", 1)[:-1]
        (proj / "scenes/main.mtscene.rules").write_bytes(rules_bytes)

        nodes = count + 1 if mode == "perf_wrong_nodes" else count
        p50 = 15.0 if mode == "perf_p50_gt_p95" else 8.0
        p95 = 14.0
        if mode == "sw_only_latency":
            p95 = 120.0
        elif mode == "perf_over_limit":
            p95 = 999.0
        rss = 0.0 if mode == "perf_zero_rss" else 64.5
        p95_str = "NaN" if mode == "perf_bad_float" else f"{p95:.3f}"
        line = (
            f"PERF_OK nodes={nodes} open_ms=12.500 select_ms=0.2500 save_ms=4.500 "
            f"frame_p50_ms={p50:.3f} frame_p95_ms={p95_str} rss_mb={rss:.2f}"
        )
        print(line)
        if mode == "perf_duplicate_line":
            print(line)
        return 0

    return 2


if __name__ == "__main__":
    raise SystemExit(main())
'''


def test_studyo_birlestir(tmp: Path, wrapper: Path) -> None:
    base = tmp / "merge"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bdir = base / "build"
    ed = populate_build_dir(bdir, wrapper)
    jout = base / "merge.json"

    ok = run_expect_ok(
        [sys.executable, str(MERGE_PY), str(ed), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-birlestir happy",
    )
    assert "merge_ok changed=[1,2,3,4] field_conflict=(4.0 vs 5.0) keep=4 del=3 cancel_bytes=unchanged" in ok.stdout
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert data["version"] == "1.43.0"
    assert data["keep_nodes"] == 4 and data["delete_nodes"] == 3
    assert data["cancel_preserved"] is True and data["unresolved_preserved"] is True

    # fhex sonlu olmayan float değerlerini reddetmeli.
    merge_mod = load_module("studyo_birlestir_mod", MERGE_PY)
    for bad_val in (float("nan"), float("inf"), float("-inf")):
        try:
            merge_mod.fhex(bad_val)
        except ValueError:
            pass
        else:
            raise AssertionError(f"fhex sonlu olmayan değeri kabul etti: {bad_val!r}")

    guard_json = b'{"keep":"merge"}\n'
    jout.write_bytes(guard_json)
    for fault in ("verify_fail", "verify_wrong_nodes", "verify_wrong_xy"):
        run_expect_fail(
            [sys.executable, str(MERGE_PY), str(ed), "--json-out", str(jout), "--repo-root", str(syn)],
            f"merge fault={fault}",
            env={**os.environ, "FAKE_STUDIO_MODE": fault},
        )
        assert jout.read_bytes() == guard_json, f"{fault} merge JSON bozuldu"

    # Bozuk sahne-birlestir.py çözülmemiş çakışmada çıktıyı değiştirirse yakalanmalı.
    bad_repo = make_synthetic_repo(base / "bad_merger_host")
    (bad_repo / "scripts/sahne-birlestir.py").write_text(
        "import json, pathlib, sys\n"
        "args = sys.argv[1:]\n"
        "if '--cancel' in args:\n"
        "    print(json.dumps({'changed_ids':[1,2,3,4],'field_conflicts':[{'id':3,'field':'x','left':'4.0000','right':'5.0000'}],'delete_edit_conflicts':[{'id':4}],'hierarchy_conflicts':[],'written':True}))\n"
        "    raise SystemExit(0)\n"
        "raise SystemExit(1)\n",
        encoding="utf-8",
    )
    run_expect_fail(
        [sys.executable, str(MERGE_PY), str(ed), "--json-out", str(jout), "--repo-root", str(bad_repo)],
        "merge broken cancel written=True",
    )
    assert jout.read_bytes() == guard_json

    no_merger_repo = base / "no_merger_repo"
    no_merger_repo.mkdir()
    (no_merger_repo / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    non_elf = base / "not_elf"
    non_elf.write_text("#!/bin/sh\necho hi\n", encoding="utf-8")
    non_elf.chmod(0o755)
    elf32 = make_elf32_file(base / "elf32_ed")
    no_data = base / "no_data"
    no_data.mkdir()
    no_data_ed = no_data / "mathot-editor"
    shutil.copy2(wrapper, no_data_ed)
    sym_data = base / "sym_data"
    sym_data.mkdir()
    (sym_data / "editor-data").symlink_to(bdir / "editor-data")
    sym_data_ed = sym_data / "mathot-editor"
    shutil.copy2(wrapper, sym_data_ed)
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    fifo = base / "fifo_node"
    os.mkfifo(fifo)

    for cmd, label in [
        ([sys.executable, str(MERGE_PY), str(non_elf), "--repo-root", str(syn)], "non-ELF editor"),
        ([sys.executable, str(MERGE_PY), str(elf32), "--repo-root", str(syn)], "ELF32 editor"),
        ([sys.executable, str(MERGE_PY), str(no_data_ed), "--repo-root", str(syn)], "missing editor-data"),
        ([sys.executable, str(MERGE_PY), str(sym_data_ed), "--repo-root", str(syn)], "symlink editor-data"),
        ([sys.executable, str(MERGE_PY), str(ed), "--repo-root", str(no_merger_repo)], "missing sahne-birlestir"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", str(fifo), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", "/dev/null", "--repo-root", str(syn)], "/dev/null json"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "NUL json"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", str(base / "CON"), "--repo-root", str(syn)], "CON json"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
        ([sys.executable, str(MERGE_PY), str(ed), "--json-out", str(ed), "--repo-root", str(syn)], "colliding json"),
    ]:
        run_expect_fail(cmd, f"merge {label}")


def test_studyo_anim(tmp: Path, wrapper: Path) -> None:
    base = tmp / "anim"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bdir = base / "build"
    ed = populate_build_dir(bdir, wrapper)
    shots = base / "shots"
    shots.mkdir()
    (shots / "stale.png").write_bytes(b"stale")
    jout = base / "anim.json"

    ok = run_expect_ok(
        [sys.executable, str(ANIM_PY), str(ed), "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-anim happy",
    )
    assert "anim_shot_ok mode=normal png=1360x824" in ok.stdout
    assert "anim_shot_ok mode=compact png=960x660" in ok.stdout
    expected_shots = sorted([
        "anim-normal-before.png",
        "anim-normal-after.png",
        "anim-compact-before.png",
        "anim-compact-after.png",
    ])
    assert sorted(p.name for p in shots.iterdir()) == expected_shots
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert data["frames"] == 3 and data["order"] == [0, 2, 1]
    assert data["durations_ms"] == [150, 200, 100] and data["samples"] == 18
    assert data["shots"] == expected_shots

    snap_before = snapshot_dir(shots)
    guard_json = b'{"keep":"anim"}\n'
    jout.write_bytes(guard_json)
    for fault in (
        "compact_save_fail",
        "bad_mtscene_fnv",
        "bad_anim_header",
        "bad_anim_frames",
        "bad_png_crc",
        "bad_png_trunc",
        "bad_png_trailing_zlib",
        "bad_png_split_idat",
        "same_pixels_recompressed",
        "reload_fail",
        "reload_bad_line",
    ):
        run_expect_fail(
            [sys.executable, str(ANIM_PY), str(ed), "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn)],
            f"anim fault={fault}",
            env={**os.environ, "FAKE_STUDIO_MODE": fault},
        )
        assert snapshot_dir(shots) == snap_before, f"{fault} anim shots bozuldu"
        assert jout.read_bytes() == guard_json, f"{fault} anim JSON bozuldu"

    sym_shots = base / "sym_shots"
    sym_shots.symlink_to(shots)
    sym_png_dir = base / "sym_png_dir"
    sym_png_dir.mkdir()
    (sym_png_dir / "old.png").symlink_to(shots / "anim-normal-before.png")
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    fifo = base / "fifo_node"
    os.mkfifo(fifo)
    non_elf = base / "not_elf"
    non_elf.write_text("#!/bin/sh\necho hi\n", encoding="utf-8")
    non_elf.chmod(0o755)
    elf32 = make_elf32_file(base / "elf32_ed")
    no_data = base / "no_data"
    no_data.mkdir()
    no_data_ed = no_data / "mathot-editor"
    shutil.copy2(wrapper, no_data_ed)

    for cmd, label in [
        ([sys.executable, str(ANIM_PY), str(non_elf), "--repo-root", str(syn)], "non-ELF editor"),
        ([sys.executable, str(ANIM_PY), str(elf32), "--repo-root", str(syn)], "ELF32 editor"),
        ([sys.executable, str(ANIM_PY), str(no_data_ed), "--repo-root", str(syn)], "missing editor-data"),
        ([sys.executable, str(ANIM_PY), str(ed), "--shots-dir", str(sym_shots), "--repo-root", str(syn)], "symlink shots-dir"),
        ([sys.executable, str(ANIM_PY), str(ed), "--shots-dir", str(sym_png_dir), "--repo-root", str(syn)], "symlink png in shots-dir"),
        ([sys.executable, str(ANIM_PY), str(ed), "--shots-dir", str(base / "CON"), "--repo-root", str(syn)], "CON shots-dir"),
        ([sys.executable, str(ANIM_PY), str(ed), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(ANIM_PY), str(ed), "--json-out", str(fifo), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(ANIM_PY), str(ed), "--json-out", "/dev/null", "--repo-root", str(syn)], "/dev/null json"),
        ([sys.executable, str(ANIM_PY), str(ed), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "NUL json"),
        ([sys.executable, str(ANIM_PY), str(ed), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
        ([sys.executable, str(ANIM_PY), str(ed), "--shots-dir", str(shots), "--json-out", str(shots / "anim-normal-before.png"), "--repo-root", str(syn)], "colliding shot json"),
        ([sys.executable, str(ANIM_PY), str(ed), "--json-out", str(ed), "--repo-root", str(syn)], "colliding editor json"),
    ]:
        run_expect_fail(cmd, f"anim {label}")


def test_studyo_performans(tmp: Path, wrapper: Path) -> None:
    base = tmp / "perf"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bdir = base / "build"
    ed = populate_build_dir(bdir, wrapper)
    jout = base / "perf.json"

    ok = run_expect_ok(
        [sys.executable, str(PERF_PY), str(ed), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-performans hw happy",
    )
    assert "perf_pass nodes=8 " in ok.stdout and "perf_pass nodes=256 " in ok.stdout
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert data["version"] == "1.43.0" and data["software"] is False
    assert set(data["runs"].keys()) == {"8", "256"}

    # windows-gpu.yml $studio düzeni (src/ ve CMakeLists.txt olmadan).
    studio_kit = base / "studio_kit"
    (studio_kit / "editor-data").mkdir(parents=True, exist_ok=True)
    (studio_kit / "editor-data/font.bin").write_bytes(b"FONT")
    (studio_kit / "scripts").mkdir(parents=True, exist_ok=True)
    (studio_kit / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (studio_kit / "COMMIT").write_text("0000000\n", encoding="utf-8")
    (studio_kit / "SDL3.dll").write_bytes(make_pe64_bytes(0x8664, b"sdl3"))
    kit_ed = studio_kit / "mathot-editor"
    shutil.copy2(wrapper, kit_ed)
    kit_ed.chmod(0o755)
    kit_perf = studio_kit / "scripts/studyo-performans.py"
    shutil.copy2(PERF_PY, kit_perf)
    sw_env = {**os.environ, "FAKE_STUDIO_MODE": "sw_only_latency"}
    run_expect_fail(
        [sys.executable, str(kit_perf), str(kit_ed)],
        "studio_kit hw rejects software latency",
        env=sw_env,
    )
    sw_json = base / "perf_sw.json"
    sw_ok = run_expect_ok(
        [sys.executable, str(kit_perf), str(kit_ed), "--software", "--json-out", str(sw_json)],
        "studio_kit sw happy",
        env=sw_env,
    )
    assert "perf_pass nodes=8 " in sw_ok.stdout and "perf_pass nodes=256 " in sw_ok.stdout
    assert json.loads(sw_json.read_text(encoding="utf-8"))["software"] is True

    # PE64 + kardeş SDL3.dll birim testleri.
    perf_mod = load_module("studyo_performans_mod", PERF_PY)
    pe_dir = base / "pe_case"
    (pe_dir / "editor-data").mkdir(parents=True, exist_ok=True)
    (pe_dir / "editor-data/font.bin").write_bytes(b"FONT")
    pe_ed = pe_dir / "mathot-editor.exe"
    pe_ed.write_bytes(make_pe64_bytes(0x8664, b"ed"))
    pe_sdl = pe_dir / "SDL3.dll"
    pe_sdl.write_bytes(make_pe64_bytes(0x8664, b"sdl3"))
    with mock.patch.object(perf_mod, "_is_windows", return_value=True):
        assert perf_mod._validate_studio_binary(pe_ed, "mathot-editor") == pe_ed.resolve()
        for label, bad_bytes in (
            ("pe32", make_pe64_bytes(0x014C, b"x86")),
            ("bad_mz", b"XX" + b"\x00" * 80),
            ("bad_pe_off", b"MZ" + b"\x00" * 0x3A + struct.pack("<I", 9999) + b"\x00" * 16),
        ):
            pe_ed.write_bytes(bad_bytes)
            try:
                perf_mod._validate_studio_binary(pe_ed, "mathot-editor")
            except ValueError:
                pass
            else:
                raise AssertionError(f"PE64 kontrolü bozuk ikiliyi kabul etti: {label}")
        pe_ed.write_bytes(make_pe64_bytes(0x8664, b"ed"))
        pe_sdl.write_bytes(b"not-a-dll")
        try:
            perf_mod._validate_studio_binary(pe_ed, "mathot-editor")
        except ValueError:
            pass
        else:
            raise AssertionError("Bozuk SDL3.dll kabul edildi")
        pe_sdl.unlink()
        real_sdl = base / "real_sdl.dll"
        real_sdl.write_bytes(make_pe64_bytes(0x8664, b"sdl3"))
        pe_sdl.symlink_to(real_sdl)
        try:
            perf_mod._validate_studio_binary(pe_ed, "mathot-editor")
        except ValueError:
            pass
        else:
            raise AssertionError("Sembolik bağlantı SDL3.dll kabul edildi")

    guard_json = b'{"keep":"perf"}\n'
    jout.write_bytes(guard_json)
    for fault in (
        "perf_wrong_nodes",
        "perf_p50_gt_p95",
        "perf_zero_rss",
        "perf_bad_float",
        "perf_over_limit",
        "perf_bad_mtproj_fnv",
        "perf_bad_mtscene_fnv",
        "perf_wrong_scene_rows",
        "perf_bad_tiles_hdr",
        "perf_bad_rules_fnv",
        "perf_duplicate_line",
    ):
        run_expect_fail(
            [sys.executable, str(PERF_PY), str(ed), "--json-out", str(jout), "--repo-root", str(syn)],
            f"perf fault={fault}",
            env={**os.environ, "FAKE_STUDIO_MODE": fault},
        )
        assert jout.read_bytes() == guard_json, f"{fault} perf JSON bozuldu"

    non_elf = base / "not_elf"
    non_elf.write_text("#!/bin/sh\necho hi\n", encoding="utf-8")
    non_elf.chmod(0o755)
    elf32 = make_elf32_file(base / "elf32_ed")
    no_data = base / "no_data"
    no_data.mkdir()
    no_data_ed = no_data / "mathot-editor"
    shutil.copy2(wrapper, no_data_ed)
    sym_data = base / "sym_data"
    sym_data.mkdir()
    (sym_data / "editor-data").symlink_to(bdir / "editor-data")
    sym_data_ed = sym_data / "mathot-editor"
    shutil.copy2(wrapper, sym_data_ed)
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    fifo = base / "fifo_node"
    os.mkfifo(fifo)

    for cmd, label in [
        ([sys.executable, str(PERF_PY), str(non_elf), "--repo-root", str(syn)], "non-ELF editor"),
        ([sys.executable, str(PERF_PY), str(elf32), "--repo-root", str(syn)], "ELF32 editor"),
        ([sys.executable, str(PERF_PY), str(no_data_ed), "--repo-root", str(syn)], "missing editor-data"),
        ([sys.executable, str(PERF_PY), str(sym_data_ed), "--repo-root", str(syn)], "symlink editor-data"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", str(fifo), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", "/dev/null", "--repo-root", str(syn)], "/dev/null json"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "NUL json"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", str(base / "CON"), "--repo-root", str(syn)], "CON json"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
        ([sys.executable, str(PERF_PY), str(ed), "--json-out", str(ed), "--repo-root", str(syn)], "colliding json"),
    ]:
        run_expect_fail(cmd, f"perf {label}")


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        driver_py = tmp / "fake_studio_driver.py"
        driver_py.write_text(FAKE_DRIVER_SRC, encoding="utf-8")
        wrapper = build_elf_wrapper(tmp / "fake_elf_wrapper", driver_py)
        test_studyo_birlestir(tmp, wrapper)
        test_studyo_anim(tmp, wrapper)
        test_studyo_performans(tmp, wrapper)
    print("STUDIO_MERGE_ANIM_PERF_OK")


if __name__ == "__main__":
    main()
