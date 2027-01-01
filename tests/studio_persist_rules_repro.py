"""D7.21: studyo-kalici.py, studyo-kurallar.py ve studyo-hata-tekrar.py regresyon testi."""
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
KALICI_PY = ROOT / "scripts/studyo-kalici.py"
KURALLAR_PY = ROOT / "scripts/studyo-kurallar.py"
REPRO_PY = ROOT / "scripts/studyo-hata-tekrar.py"
HELPER_REPRO_PY = ROOT / "scripts/hata-tekrar.py"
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
    shutil.copy2(HELPER_REPRO_PY, repo / "scripts/hata-tekrar.py")
    if with_fixtures:
        (repo / "tests/fixtures/audio").mkdir(parents=True, exist_ok=True)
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


def populate_editor_dir(bdir: Path, wrapper: Path) -> Path:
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
            f"{label} temiz reddedilmedi (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def assert_file_bytes(path: Path, expected: bytes, label: str) -> None:
    if not path.is_file() or path.is_symlink() or path.read_bytes() != expected:
        raise AssertionError(f"{label} değişti veya silindi: {path}")


def write_mock_driver(dest: Path) -> Path:
    code = r'''import os
from pathlib import Path
import shutil
import struct
import sys
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"

def fnv1a(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"

def write_checked(path: Path, tag: str, body: bytes, corrupt: bool = False) -> None:
    sum_hex = "0000000000000000" if corrupt else fnv1a(body)
    path.write_bytes(f"{tag}\nchecksum={sum_hex}\n".encode("utf-8") + body)

def make_chunk(tag: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + tag
        + payload
        + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
    )

def write_png(path: Path, w: int, h: int, rgba: tuple[int, int, int, int], *, indexed: bool = False, bad_crc: bool = False) -> None:
    if indexed:
        ihdr = struct.pack(">IIBBBBB", w, h, 8, 3, 0, 0, 0)
        plte = bytes(rgba[:3]) + b"\x00\x00\x00"
        raw = zlib.compress((b"\x00" + b"\x00" * w) * h)
        data = PNG_SIG + make_chunk(b"IHDR", ihdr) + make_chunk(b"PLTE", plte) + make_chunk(b"IDAT", raw) + make_chunk(b"IEND", b"")
    else:
        ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
        raw = zlib.compress((b"\x00" + bytes(rgba) * w) * h)
        data = PNG_SIG + make_chunk(b"IHDR", ihdr) + make_chunk(b"IDAT", raw) + make_chunk(b"IEND", b"")
    if bad_crc:
        buf = bytearray(data)
        buf[-20] ^= 0xFF
        data = bytes(buf)
    path.write_bytes(data)

def main() -> int:
    mode = os.environ.get("MOCK_STUDIO_MODE", "ok")
    flag = sys.argv[2]

    if flag == "--test-persist-save":
        full_proj = Path(sys.argv[3])
        legacy_proj = Path(sys.argv[4])
        if mode == "persist_mutate_legacy_meta":
            (legacy_proj / "project.meta").write_bytes(b"mathot-assets-v1\n")
        if not (legacy_proj / "project.mtproj").is_file():
            return 2
        scenes = full_proj / "scenes"
        scenes.mkdir(parents=True, exist_ok=True)
        pbody = b"name=Tam Proje\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n"
        write_checked(full_proj / "project.mtproj", "mathot-project-v1", pbody, corrupt=(mode == "persist_bad_proj_sum"))
        sbody = (
            b"1|0|00000000|00000000|00000000|3f99999a|3f99999a|1|Oyuncu|sprites/player.png\n"
            b"2|0|00000000|00000000|00000000|3f800000|3f800000|1|Hedef|sprites/goal.png\n"
        )
        write_checked(scenes / "main.mtscene", "mathot-scene-v1", sbody, corrupt=(mode == "persist_bad_scene_sum"))
        if mode == "persist_bad_tiles_hdr":
            (scenes / "main.mtscene.tiles").write_text("mathot-tiles-v9\ncell 1 1 0 0\n", encoding="utf-8")
        elif mode == "persist_bad_tiles_cell":
            (scenes / "main.mtscene.tiles").write_text("mathot-tiles-v1\ncell 10 1 0 0\ncell 5 0 0 1\n", encoding="utf-8")
        else:
            (scenes / "main.mtscene.tiles").write_text("mathot-tiles-v1\ncell 134 1 0 0\ncell 137 0 0 1\n", encoding="utf-8")
        rbody = (
            b"rule|0|0|1|0|4.0000|0|\n"
            b"rule|1|3|1|2|0.0000|0|\n"
        )
        write_checked(scenes / "main.mtscene.rules", "mathot-rules-v1", rbody, corrupt=(mode == "persist_bad_rules_sum"))
        if mode == "persist_tmp_leftover":
            (scenes / "main.mtscene.tmp1").write_bytes(b"leftover")
        if mode == "persist_bad_score":
            print("persist_save x=-1.0000 score=5")
        else:
            print("persist_save x=-1.0000 score=10")
        return 0

    if flag == "--test-persist-reload":
        full_proj = Path(sys.argv[3])
        bad_ver = Path(sys.argv[5])
        scenes = full_proj / "scenes"
        if mode == "persist_mutate_bad_ver":
            (bad_ver / "scenes/main.mtscene.rules").write_bytes(b"tampered\n")
        if mode == "persist_mutate_full":
            (scenes / "main.mtscene").write_bytes(b"tampered\n")
        if mode == "persist_chmod_fail":
            os.chmod(scenes, 0o555)
            return 3
        if mode == "persist_x_mismatch":
            print("persist_reload x=0.2500 score=10")
        else:
            print("persist_reload x=-1.0000 score=10")
        return 0

    if flag in ("--test-rules", "--test-rules-compact"):
        compact = 1 if flag == "--test-rules-compact" else 0
        size = "960x660" if compact else "1360x824"
        w, h = (960, 660) if compact else (1360, 824)
        wav = Path(sys.argv[3])
        shot = Path(sys.argv[4]) if len(sys.argv) >= 5 else None
        if compact and mode == "rules_compact_fail":
            print("compact boom", file=sys.stderr)
            return 4
        cwd = Path.cwd()
        (cwd / "assets").mkdir(parents=True, exist_ok=True)
        shutil.copy2(wav, cwd / "tone2.wav")
        shutil.copy2(wav, cwd / "assets/tone.wav")
        if mode == "rules_tamper_wav":
            (cwd / "assets/tone2.wav").write_bytes(b"NOT-A-WAV")
        else:
            shutil.copy2(wav, cwd / "assets/tone2.wav")
        sbody = b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Obj|sprites/a.png\n"
        write_checked(cwd / "editor_scene.mtscene", "mathot-scene-v1", sbody)
        rbody = (
            b"rule|2|2|7|0|0.0000|600|restart\n"
            b"rule|1|1|7|5|0.0000|0|assets/tone2.wav\n"
        )
        write_checked(cwd / "editor_scene.mtscene.rules", "mathot-rules-v1", rbody, corrupt=(mode == "rules_bad_sum"))
        (cwd / "editor_scene.mtscene.tiles").write_text("mathot-tiles-v1\n", encoding="utf-8")
        if shot is not None:
            rgba = (20, 40, 80, 255) if not compact else (90, 60, 30, 255)
            if mode == "rules_same_size":
                w, h = 1360, 824
                rgba = (20, 40, 80, 255)
            if mode == "rules_small_shot":
                w, h = 640, 480
            write_png(
                shot,
                w,
                h,
                rgba,
                indexed=(mode == "rules_indexed_shot"),
                bad_crc=(mode == "rules_bad_png_crc"),
            )
        if mode != "rules_missing_play":
            print("rules_play audio_fires=2 scene_switches=1")
        print("rules_ok speed=6 timer_ms=600 target=5 audio=tone2.wav del=1 move_up=1 move_down=1 undo=1 diag_errors=3")
        if mode != "rules_missing_ui":
            print(f"rules_ui_ok compact={compact} size={size} all_types=4 score_row=1 overlap=0 clipped=0")
        return 0

    return 9

raise SystemExit(main())
'''
    dest.write_text(code, encoding="utf-8")
    return dest


def test_kalici(repo: Path, editor: Path, work: Path) -> None:
    out_json = work / "persist.json"
    sentinel = b'{"keep": "kalici"}\n'
    out_json.write_bytes(sentinel)

    ok_res = run_expect_ok(
        [sys.executable, "-B", str(KALICI_PY), str(editor), "--repo-root", str(repo), "--json-out", str(out_json)],
        "studyo-kalici pozitif",
    )
    if "persist_ok persist_reload x=-1.0000 score=10" not in ok_res.stdout:
        raise AssertionError(f"Beklenmeyen persist_ok çıktısı:\n{ok_res.stdout}")
    payload = json.loads(out_json.read_text(encoding="utf-8"))
    if (
        payload["score"] != 10
        or payload["tiles_cells"] != 2
        or not payload["legacy_preserved"]
        or not payload["bad_version_rejected"]
        or not payload["readonly_save_protected"]
    ):
        raise AssertionError(f"Beklenmeyen persist.json:\n{payload}")

    out_json.write_bytes(sentinel)
    for fault in (
        "persist_bad_proj_sum",
        "persist_bad_scene_sum",
        "persist_bad_tiles_hdr",
        "persist_bad_tiles_cell",
        "persist_bad_rules_sum",
        "persist_tmp_leftover",
        "persist_bad_score",
        "persist_x_mismatch",
        "persist_mutate_legacy_meta",
        "persist_mutate_bad_ver",
        "persist_mutate_full",
        "persist_chmod_fail",
    ):
        env = {**os.environ, "MOCK_STUDIO_MODE": fault}
        run_expect_fail(
            [sys.executable, "-B", str(KALICI_PY), str(editor), "--repo-root", str(repo), "--json-out", str(out_json)],
            f"studyo-kalici {fault}",
            env=env,
        )
        assert_file_bytes(out_json, sentinel, f"persist sentinel ({fault})")


def test_kurallar(repo: Path, editor: Path, wrapper: Path, work: Path) -> None:
    shots_dir = work / "rules_shots"
    shots_dir.mkdir(parents=True, exist_ok=True)
    out_json = work / "rules.json"
    s1 = shots_dir / "rules-1360x824.png"
    s2 = shots_dir / "rules-960x660.png"
    stale = shots_dir / "stale.png"
    b1 = b"SENTINEL-NORMAL-PNG"
    b2 = b"SENTINEL-COMPACT-PNG"
    bs = b"SENTINEL-STALE-PNG"
    js_sentinel = b'{"keep": "kurallar"}\n'
    s1.write_bytes(b1)
    s2.write_bytes(b2)
    stale.write_bytes(bs)
    out_json.write_bytes(js_sentinel)

    # Compact hata verirse önceki PNG ve JSON kesinlikle korunmalı.
    for fault in (
        "rules_compact_fail",
        "rules_bad_png_crc",
        "rules_small_shot",
        "rules_same_size",
        "rules_indexed_shot",
        "rules_bad_sum",
        "rules_tamper_wav",
        "rules_missing_play",
        "rules_missing_ui",
    ):
        env = {**os.environ, "MOCK_STUDIO_MODE": fault}
        run_expect_fail(
            [
                sys.executable,
                "-B",
                str(KURALLAR_PY),
                str(editor),
                "--repo-root",
                str(repo),
                "--shots-dir",
                str(shots_dir),
                "--json-out",
                str(out_json),
            ],
            f"studyo-kurallar {fault}",
            env=env,
        )
        assert_file_bytes(s1, b1, f"rules s1 ({fault})")
        assert_file_bytes(s2, b2, f"rules s2 ({fault})")
        assert_file_bytes(stale, bs, f"rules stale ({fault})")
        assert_file_bytes(out_json, js_sentinel, f"rules json ({fault})")

    # JSON yazımı başarısız olursa commit edilen ekran görüntüleri geri alınmalı.
    kmod = load_module("studyo_kurallar_rb", KURALLAR_PY)
    with mock.patch.object(kmod, "_write_json_atomic", side_effect=OSError("disk full")):
        failed = False
        try:
            kmod.main(
                [
                    str(editor),
                    "--repo-root",
                    str(repo),
                    "--shots-dir",
                    str(shots_dir),
                    "--json-out",
                    str(out_json),
                ]
            )
        except OSError:
            failed = True
        if not failed:
            raise AssertionError("Rollback testi hata fırlatmadı.")
    assert_file_bytes(s1, b1, "rules rollback s1")
    assert_file_bytes(s2, b2, "rules rollback s2")
    assert_file_bytes(stale, bs, "rules rollback stale")
    assert_file_bytes(out_json, js_sentinel, "rules rollback json")

    # Pozitif çalışma ve eski stale.png temizliği.
    ok_res = run_expect_ok(
        [
            sys.executable,
            "-B",
            str(KURALLAR_PY),
            str(editor),
            "--repo-root",
            str(repo),
            "--shots-dir",
            str(shots_dir),
            "--json-out",
            str(out_json),
        ],
        "studyo-kurallar pozitif",
    )
    if "RULES_SHOTS_OK count=2 shots=rules-1360x824.png,rules-960x660.png" not in ok_res.stdout:
        raise AssertionError(f"Beklenmeyen RULES_SHOTS_OK:\n{ok_res.stdout}")
    if stale.exists():
        raise AssertionError("Eski stale.png temizlenmedi.")
    summary = json.loads(out_json.read_text(encoding="utf-8"))
    if summary["modes"]["normal"]["png_size"] != [1360, 824]:
        raise AssertionError(f"Normal PNG boyutu hatalı: {summary}")
    if summary["modes"]["compact"]["png_size"] != [960, 660]:
        raise AssertionError(f"Kompakt PNG boyutu hatalı: {summary}")

    # $studio/fixtures yerleşimi desteği (depo içinde tests/fixtures yokken).
    no_fix_repo = make_synthetic_repo(work / "nofix", with_fixtures=False)
    pkg_dir = work / "pkg_studio"
    pkg_ed = populate_editor_dir(pkg_dir, wrapper)
    (pkg_dir / "fixtures/audio").mkdir(parents=True, exist_ok=True)
    shutil.copy2(FIX_WAV, pkg_dir / "fixtures/audio/tone.wav")
    run_expect_ok(
        [
            sys.executable,
            "-B",
            str(KURALLAR_PY),
            str(pkg_ed),
            "--repo-root",
            str(no_fix_repo),
        ],
        "studyo-kurallar $studio/fixtures",
    )


def test_repro(repo: Path, work: Path) -> None:
    out_json = work / "repro.json"
    sentinel = b'{"keep": "repro"}\n'
    out_json.write_bytes(sentinel)

    ok_res = run_expect_ok(
        [sys.executable, "-B", str(REPRO_PY), "--repo-root", str(repo), "--json-out", str(out_json)],
        "studyo-hata-tekrar pozitif",
    )
    if "repro_ok consent=enforced pii=redacted mismatch=2 div=(step=4,node=1) minimal_steps=5" not in ok_res.stdout:
        raise AssertionError(f"Beklenmeyen repro_ok:\n{ok_res.stdout}")
    summary = json.loads(out_json.read_text(encoding="utf-8"))
    if (
        not summary["consent_enforced"]
        or not summary["pii_redacted"]
        or summary["minimal_steps"] != 5
        or summary["divergence"]["step"] != 4
    ):
        raise AssertionError(f"Beklenmeyen repro.json:\n{summary}")

    # Eksik, boş, eksik işlevli ve sembolik bağlantı hata-tekrar.py reddi.
    out_json.write_bytes(sentinel)
    bad_cases = [
        ("missing", None),
        ("empty", ""),
        ("broken_syntax", "def oops(:\n"),
        ("missing_fn", "def sanitize_bundle(x): return x\n"),
    ]
    for label, content in bad_cases:
        brepo = make_synthetic_repo(work / f"brepo_{label}")
        helper = brepo / "scripts/hata-tekrar.py"
        if content is None:
            helper.unlink()
        else:
            helper.write_text(content, encoding="utf-8")
        run_expect_fail(
            [sys.executable, "-B", str(REPRO_PY), "--repo-root", str(brepo), "--json-out", str(out_json)],
            f"studyo-hata-tekrar {label}",
        )
        assert_file_bytes(out_json, sentinel, f"repro sentinel ({label})")

    sym_repo = make_synthetic_repo(work / "sym_repro_repo")
    sym_helper = sym_repo / "scripts/hata-tekrar.py"
    sym_helper.unlink()
    os.symlink(HELPER_REPRO_PY, sym_helper)
    run_expect_fail(
        [sys.executable, "-B", str(REPRO_PY), "--repo-root", str(sym_repo), "--json-out", str(out_json)],
        "studyo-hata-tekrar symlink helper",
    )
    assert_file_bytes(out_json, sentinel, "repro sentinel (symlink helper)")


def test_security_and_cross_platform(repo: Path, editor: Path, work: Path) -> None:
    elf32 = make_elf32_file(work / "editor_elf32")
    non_exec = work / "editor_non_exec"
    shutil.copy2(editor, non_exec)
    non_exec.chmod(0o644)
    text_sh = work / "editor_text.sh"
    text_sh.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
    text_sh.chmod(0o755)
    sym_ed = work / "editor_sym"
    os.symlink(editor, sym_ed)

    for script, extra in ((KALICI_PY, []), (KURALLAR_PY, [])):
        run_expect_fail([sys.executable, "-B", str(script), "--unknown"], f"{script.name} unknown flag")
        for bad_ed in ("", "bad\x01name", "/dev/null", "/proc/self/exe", "CON", str(elf32), str(non_exec), str(text_sh), str(sym_ed)):
            run_expect_fail([sys.executable, "-B", str(script), bad_ed, "--repo-root", str(repo), *extra], f"{script.name} bad editor {bad_ed!r}")
        for bad_json in ("/dev/null", str(work / "NUL.json"), str(repo), str(repo / "src/out.json"), str(repo / "docs/out.json")):
            run_expect_fail([sys.executable, "-B", str(script), str(editor), "--repo-root", str(repo), "--json-out", bad_json], f"{script.name} bad json {bad_json}")

    # Boş / sembolik bağlantılı editor-data reddi.
    bad_ed_dir = work / "bad_ed_dir"
    bad_ed_dir.mkdir(parents=True, exist_ok=True)
    bad_ed = bad_ed_dir / "mathot-editor"
    shutil.copy2(editor, bad_ed)
    bad_ed.chmod(0o755)
    run_expect_fail([sys.executable, "-B", str(KALICI_PY), str(bad_ed), "--repo-root", str(repo)], "missing editor-data")
    (bad_ed_dir / "editor-data").mkdir()
    os.symlink(FIX_WAV, bad_ed_dir / "editor-data/link.bin")
    run_expect_fail([sys.executable, "-B", str(KURALLAR_PY), str(bad_ed), "--repo-root", str(repo)], "symlink in editor-data")

    # Symlink PNG inside --shots-dir and symlink json-out rejected.
    shots_sym_dir = work / "shots_sym_dir"
    shots_sym_dir.mkdir()
    os.symlink(FIX_WAV, shots_sym_dir / "rules-1360x824.png")
    run_expect_fail(
        [sys.executable, "-B", str(KURALLAR_PY), str(editor), "--repo-root", str(repo), "--shots-dir", str(shots_sym_dir)],
        "symlink png in shots-dir",
    )
    json_target = work / "real.json"
    json_target.write_bytes(b"{}\n")
    json_sym = work / "link.json"
    os.symlink(json_target, json_sym)
    run_expect_fail(
        [sys.executable, "-B", str(REPRO_PY), "--repo-root", str(repo), "--json-out", str(json_sym)],
        "repro symlink json-out",
    )
    assert_file_bytes(json_target, b"{}\n", "repro symlink json target")
    run_expect_fail(
        [sys.executable, "-B", str(REPRO_PY), "--repo-root", str(repo), "--json-out", str(repo / "scripts/out.json")],
        "repro protected json-out",
    )

    # Bozuk VERSION reddi.
    bad_ver_repo = make_synthetic_repo(work / "bad_ver_repo", version="not-a-semver")
    run_expect_fail([sys.executable, "-B", str(REPRO_PY), "--repo-root", str(bad_ver_repo)], "bad VERSION")

    # Sahte Windows PE64 + kardeş SDL3.dll doğrulaması (kalici ve kurallar).
    win_dir = work / "win_studio"
    (win_dir / "editor-data").mkdir(parents=True, exist_ok=True)
    (win_dir / "editor-data/font.bin").write_bytes(b"FONT")
    win_ed = win_dir / "mathot-editor.exe"
    win_sdl = win_dir / "SDL3.dll"
    win_ed.write_bytes(make_pe64_bytes(0x8664))
    win_sdl.write_bytes(make_pe64_bytes(0x8664))
    for name, spath in (("kalici_win", KALICI_PY), ("kurallar_win", KURALLAR_PY)):
        mod = load_module(name, spath)
        with mock.patch.object(mod, "_is_windows", return_value=True):
            mod._validate_studio_binary(win_ed, "mathot-editor")
            win_ed.write_bytes(make_pe64_bytes(0xAA64))
            bad_ok = False
            try:
                mod._validate_studio_binary(win_ed, "mathot-editor")
            except ValueError:
                bad_ok = True
            if not bad_ok:
                raise AssertionError(f"{name}: ARM64 PE reddedilmedi")
            win_ed.write_bytes(make_pe64_bytes(0x8664))
            win_sdl.write_bytes(b"NOT-PE")
            bad_sdl = False
            try:
                mod._validate_studio_binary(win_ed, "mathot-editor")
            except ValueError:
                bad_sdl = True
            if not bad_sdl:
                raise AssertionError(f"{name}: Bozuk SDL3.dll reddedilmedi")
            win_sdl.write_bytes(make_pe64_bytes(0x8664))


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        repo = make_synthetic_repo(work)
        driver = write_mock_driver(work / "mock_driver.py")
        wrapper = build_elf_wrapper(work / "mock_wrapper", driver)
        editor = populate_editor_dir(work / "studio_bin", wrapper)
        test_kalici(repo, editor, work)
        test_kurallar(repo, editor, wrapper, work)
        test_repro(repo, work)
        test_security_and_cross_platform(repo, editor, work)
    print("STUDIO_PERSIST_RULES_REPRO_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
