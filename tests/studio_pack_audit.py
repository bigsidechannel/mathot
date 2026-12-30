"""D7.16: studyo-paket.py, studyo-paketle-editor.py ve studyo-varlik-denetimi.py regresyon testi."""
import hashlib
import io
import json
import os
from pathlib import Path
import runpy
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
from unittest.mock import patch
import wave
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
PAKET_PY = ROOT / "scripts/studyo-paket.py"
PAKETLE_EDITOR_PY = ROOT / "scripts/studyo-paketle-editor.py"
VARLIK_PY = ROOT / "scripts/studyo-varlik-denetimi.py"
OYUN_PAKETLE_SRC = ROOT / "scripts/oyun-paketle.py"
VARLIK_DENETLE_SRC = ROOT / "scripts/varlik-denetle.py"

PROTECTED_DIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def _make_bad_png_fixtures() -> dict[str, bytes]:
    def _chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    fx_stream = zlib.compress((b"\x00" + bytes((220, 20, 20, 255)) * 2) * 2, 1)
    fx_ihdr = struct.pack(">IIBBBBB", 2, 2, 8, 6, 0, 0, 0)
    return {
        "trailing_zlib": PNG_SIG + _chunk(b"IHDR", fx_ihdr) + _chunk(b"IDAT", fx_stream + b"x") + _chunk(b"IEND", b""),
        "split_idat": (
            PNG_SIG + _chunk(b"IHDR", fx_ihdr)
            + _chunk(b"IDAT", fx_stream[:3]) + _chunk(b"tEXt", b"k\0v") + _chunk(b"IDAT", fx_stream[3:])
            + _chunk(b"IEND", b"")
        ),
        "oob_palette": (
            PNG_SIG
            + _chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 1, 8, 3, 0, 0, 0))
            + _chunk(b"PLTE", bytes(6))
            + _chunk(b"IDAT", zlib.compress(b"\x00\x00\x02"))
            + _chunk(b"IEND", b"")
        ),
    }


def make_png_bytes(width: int = 8, height: int = 8, rgba: tuple[int, int, int, int] = (200, 30, 40, 255)) -> bytes:
    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    row = b"\x00" + bytes(rgba) * width
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(row * height, 1)) + chunk(b"IEND", b"")


def make_wav_bytes() -> bytes:
    buf = io.BytesIO()
    with wave.open(buf, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(8000)
        wf.writeframes(b"\x00\x00" * 160)
    return buf.getvalue()


def make_pe64_bytes(machine: int = 0x8664, payload: bytes = b"mathot-pe64") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", machine, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def write_exec(path: Path, body: str) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(body, encoding="utf-8")
    path.chmod(0o755)
    return path


def write_fixtures(fixtures_dir: Path) -> None:
    (fixtures_dir / "images").mkdir(parents=True, exist_ok=True)
    (fixtures_dir / "audio").mkdir(parents=True, exist_ok=True)
    (fixtures_dir / "images/red.png").write_bytes(make_png_bytes(8, 8, (220, 20, 20, 255)))
    (fixtures_dir / "images/green.png").write_bytes(make_png_bytes(8, 8, (20, 220, 20, 255)))
    (fixtures_dir / "audio/tone.wav").write_bytes(make_wav_bytes())


def make_synthetic_repo(base: Path, *, with_tests_fixtures: bool = True, with_root_fixtures: bool = False) -> Path:
    repo = base / "syn_repo"
    for d in PROTECTED_DIRS:
        (repo / d).mkdir(parents=True, exist_ok=True)
    (repo / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (repo / "third_party/README.md").write_text("Third-party notices\n", encoding="utf-8")
    shutil.copytree(ROOT / "third_party/licenses", repo / "third_party/licenses", dirs_exist_ok=True)
    shutil.copy2(OYUN_PAKETLE_SRC, repo / "scripts/oyun-paketle.py")
    shutil.copy2(ROOT / "scripts/package_notices.py", repo / "scripts/package_notices.py")
    shutil.copy2(VARLIK_DENETLE_SRC, repo / "scripts/varlik-denetle.py")
    if with_tests_fixtures:
        write_fixtures(repo / "tests/fixtures")
    if with_root_fixtures:
        write_fixtures(repo / "fixtures")
    return repo


def run_expect_ok(cmd: list[str], label: str, env: dict[str, str] | None = None) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30, check=False)
    if res.returncode != 0:
        raise AssertionError(
            f"{label} beklenmeyen hata (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def run_expect_fail(cmd: list[str], label: str, env: dict[str, str] | None = None) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30, check=False)
    if res.returncode == 0:
        raise AssertionError(
            f"{label} hata vermeliydi ama 0 döndürdü\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def expect_raises(fn, label: str) -> None:
    try:
        fn()
    except (ValueError, RuntimeError, OSError, tarfile.TarError, zipfile.BadZipFile):
        return
    raise AssertionError(f"{label} istisna fırlatmalıydı")


def make_checksummed(header: str, body: bytes) -> bytes:
    return f"{header}\nchecksum={fnv1a_64(body)}\n".encode("ascii") + body


def test_studyo_paket(tmp: Path) -> None:
    base = tmp / "paket"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bin_dir = base / "bin"
    (bin_dir / "editor-data").mkdir(parents=True)
    (bin_dir / "editor-data/icon.png").write_bytes(make_png_bytes(4, 4))

    fake_editor = write_exec(
        bin_dir / "mathot-editor",
        f"""#!{sys.executable}
import os
from pathlib import Path
import shutil
import sys

def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{{h:016x}}"

def write_csum(path: Path, header: str, body: bytes) -> None:
    path.write_bytes(f"{{header}}\\nchecksum={{fnv1a_64(body)}}\\n".encode("ascii") + body)

mode = os.environ.get("FAKE_ED_MODE", "ok")
if mode == "rc1":
    raise SystemExit(1)
if sys.argv[1] == "--test-nocode-build":
    proj = Path(sys.argv[2])
    red, green, wav = Path(sys.argv[3]), Path(sys.argv[4]), Path(sys.argv[5])
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    shutil.copy2(red, proj / "assets/red.png")
    shutil.copy2(green, proj / "assets/green.png")
    shutil.copy2(wav, proj / "assets/tone.wav")
    write_csum(proj / "project.mtproj", "mathot-project-v1", b"name=Demo\\nengine=1.43.0\\nmain_scene=scenes/main.mtscene\\n")
    sbody = (
        b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Hero|assets/red.png\\n"
        b"2|0|3f800000|00000000|00000000|3f800000|3f800000|1|Goal|assets/green.png\\n"
    )
    write_csum(proj / "scenes/main.mtscene", "mathot-scene-v1", sbody)
    rbody = b"rule|1|0|1|0|0|0|assets/tone.wav\\n"
    write_csum(proj / "scenes/main.mtscene.rules", "mathot-rules-v1", rbody)
    (proj / "scenes/main.mtscene.selection").write_text("1\\n", encoding="utf-8")
    raise SystemExit(0)
raise SystemExit(2)
""",
    )
    fake_player = write_exec(
        bin_dir / "mathot-player",
        f"""#!{sys.executable}
import os
import sys

mode = os.environ.get("FAKE_PL_MODE", "ok")
if mode == "no_ok":
    print("started")
    raise SystemExit(0)
if mode == "bad_frames":
    print("PLAYER_PROJECT_OK nodes=2 rules=4 frames=99 score=0")
    raise SystemExit(0)
print("PLAYER_PROJECT_OK nodes=2 rules=4 frames=5 score=0")
raise SystemExit(0)
""",
    )

    # Happy path 1: yalnız Linux + --json-out
    j1 = base / "paket_linux.json"
    r1 = run_expect_ok(
        [sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(j1), "--repo-root", str(syn)],
        "studyo-paket linux happy",
    )
    assert "package_ok PLAYER_PROJECT_OK nodes=2 rules=4 frames=5 score=0 missing_dep_rc=3" in r1.stdout
    d1 = json.loads(j1.read_text(encoding="utf-8"))
    assert d1["version"] == "1.43.0"
    assert len(d1["linux_sha256"]) == 64
    assert d1["player_metrics"] == {"nodes": 2, "rules": 4, "frames": 5, "score": 0}
    assert d1["missing_dep_rc"] == 3
    assert d1["windows_packaged"] is False

    # Happy path 2: Linux + Windows PE64 + SDL3.dll + --json-out
    win_pl = base / "mathot-player.exe"
    win_pl.write_bytes(make_pe64_bytes(0x8664, b"player-pe64"))
    win_sdl = base / "SDL3.dll"
    win_sdl.write_bytes(make_pe64_bytes(0x8664, b"sdl3-pe64"))
    j2 = base / "paket_win.json"
    r2 = run_expect_ok(
        [
            sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player),
            "--win-player", str(win_pl), "--win-sdl-dll", str(win_sdl),
            "--json-out", str(j2), "--repo-root", str(syn),
        ],
        "studyo-paket linux+win happy",
    )
    assert "win_zip=kodsuz-ornek-1.43.0-windows-x86_64.zip" in r2.stdout
    d2 = json.loads(j2.read_text(encoding="utf-8"))
    assert d2["windows_packaged"] is True and d2["windows_sdl_dll"] is True
    assert d2["windows_archive"] == "kodsuz-ornek-1.43.0-windows-x86_64.zip"
    assert len(d2["windows_sha256"]) == 64

    # Birim testleri: tar/zip/sha256 kurcalama reddi
    with patch.object(sys, "path", [str(PAKET_PY.parent), *sys.path]):
        mod = runpy.run_path(str(PAKET_PY))
    prefix = "kodsuz-ornek-1.43.0-linux-x86_64"
    tdir = base / "tamper"
    tdir.mkdir()

    def build_tar(path: Path, entries: list[tuple[str, int, int, bytes, str]]) -> None:
        with tarfile.open(path, "w:gz") as tf:
            for name, ttype, mode, content, linkname in entries:
                ti = tarfile.TarInfo(name)
                ti.type = ttype
                ti.mode = mode
                ti.linkname = linkname
                if ttype == tarfile.REGTYPE:
                    ti.size = len(content)
                    tf.addfile(ti, io.BytesIO(content))
                else:
                    tf.addfile(ti)

    tar_cases = [
        ("traversal", [(f"{prefix}/../evil", tarfile.REGTYPE, 0o644, b"x", "")]),
        ("abs_path", [("/etc/evil", tarfile.REGTYPE, 0o644, b"x", "")]),
        ("symlink", [
            (f"{prefix}/oyna.sh", tarfile.REGTYPE, 0o755, b"#!/bin/sh\n", ""),
            (f"{prefix}/mathot-player", tarfile.REGTYPE, 0o755, b"p", ""),
            (f"{prefix}/link", tarfile.SYMTYPE, 0o777, b"", "/etc/passwd"),
        ]),
        ("fifo", [
            (f"{prefix}/oyna.sh", tarfile.REGTYPE, 0o755, b"#!/bin/sh\n", ""),
            (f"{prefix}/mathot-player", tarfile.REGTYPE, 0o755, b"p", ""),
            (f"{prefix}/pipe", tarfile.FIFOTYPE, 0o644, b"", ""),
        ]),
        ("chrdev", [
            (f"{prefix}/oyna.sh", tarfile.REGTYPE, 0o755, b"#!/bin/sh\n", ""),
            (f"{prefix}/mathot-player", tarfile.REGTYPE, 0o755, b"p", ""),
            (f"{prefix}/dev", tarfile.CHRTYPE, 0o644, b"", ""),
        ]),
        ("non_exec_oyna", [
            (f"{prefix}/oyna.sh", tarfile.REGTYPE, 0o644, b"#!/bin/sh\n", ""),
            (f"{prefix}/mathot-player", tarfile.REGTYPE, 0o755, b"p", ""),
        ]),
    ]
    for label, entries in tar_cases:
        tp = tdir / f"{label}.tar.gz"
        build_tar(tp, entries)
        out_clean = tdir / f"clean_{label}"
        out_clean.mkdir()
        expect_raises(lambda p=tp, c=out_clean: mod["_extract_and_validate_linux_tar"](p, c, prefix), f"tar {label}")

    good_tar = tdir / "good.tar.gz"
    build_tar(good_tar, [
        (f"{prefix}/oyna.sh", tarfile.REGTYPE, 0o755, b"#!/bin/sh\n", ""),
        (f"{prefix}/mathot-player", tarfile.REGTYPE, 0o755, b"p", ""),
    ])
    bad_sha = tdir / "good.tar.gz.sha256"
    bad_sha.write_text("0" * 64 + "  good.tar.gz\n", encoding="utf-8")
    expect_raises(lambda: mod["_verify_sha256_sidecar"](good_tar, bad_sha), "sha256 mismatch")

    win_prefix = "kodsuz-ornek-1.43.0-windows-x86_64"
    sel_p = Path("scenes/main.mtscene.selection")
    auto_p = Path("scenes/main.mtscene.autosave")
    asset_p = Path("assets/main.mtscene.selection")

    def base_zip_files() -> dict[str, bytes]:
        return {
            f"{win_prefix}/oyna.bat": b"@echo off\r\n",
            f"{win_prefix}/mathot-player.exe": make_pe64_bytes(),
            f"{win_prefix}/SDL3.dll": make_pe64_bytes(),
            f"{win_prefix}/VERSION.txt": b"game=kodsuz-ornek\nmathot=1.43.0\ntarget=windows\n",
            f"{win_prefix}/LICENSES/third_party.md": b"ok\n",
            f"{win_prefix}/editor-data/icon.png": make_png_bytes(2, 2),
            f"{win_prefix}/project/project.mtproj": b"ok\n",
            f"{win_prefix}/project/assets/red.png": make_png_bytes(2, 2),
            f"{win_prefix}/project/assets/green.png": make_png_bytes(2, 2),
            f"{win_prefix}/project/assets/tone.wav": make_wav_bytes(),
            f"{win_prefix}/project/{asset_p.as_posix()}": b"asset",
        }

    def write_zip(path: Path, files: dict[str, bytes], *, symlink_entry: str | None = None) -> None:
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as zf:
            for k, v in files.items():
                zf.writestr(k, v)
            if symlink_entry is not None:
                zi = zipfile.ZipInfo(symlink_entry)
                zi.external_attr = (stat.S_IFLNK | 0o777) << 16
                zf.writestr(zi, b"target")

    def make_zip_case(name: str, mutator, *, req_sdl: bool = True, symlink_entry: str | None = None) -> None:
        files = base_zip_files()
        mutator(files)
        zp = tdir / f"{name}.zip"
        write_zip(zp, files, symlink_entry=symlink_entry)
        expect_raises(
            lambda p=zp: mod["_validate_windows_zip"](
                p, win_prefix, "1.43.0", sel_p, auto_p, asset_p, require_sdl_dll=req_sdl
            ),
            f"zip {name}",
        )

    make_zip_case("traversal", lambda f: f.__setitem__(f"{win_prefix}/../evil", b"x"))
    make_zip_case("symlink", lambda f: None, symlink_entry=f"{win_prefix}/lnk")
    make_zip_case("leaked_sel", lambda f: f.__setitem__(f"{win_prefix}/project/{sel_p.as_posix()}", b"1"))
    make_zip_case("leaked_auto", lambda f: f.__setitem__(f"{win_prefix}/project/{auto_p.as_posix()}", b"1"))
    make_zip_case("bad_pe", lambda f: f.__setitem__(f"{win_prefix}/mathot-player.exe", b"NOTPE"))
    make_zip_case("missing_sdl", lambda f: f.pop(f"{win_prefix}/SDL3.dll"), req_sdl=True)

    corrupt_zip = tdir / "corrupt_crc.zip"
    good_files = base_zip_files()
    write_zip(corrupt_zip, good_files)
    with zipfile.ZipFile(corrupt_zip, "r") as zf:
        zi = zf.getinfo(f"{win_prefix}/oyna.bat")
        data_pos = zi.header_offset + 30 + len(zi.filename.encode("utf-8")) + len(zi.extra)
    raw_z = bytearray(corrupt_zip.read_bytes())
    assert data_pos < len(raw_z), "zip payload offset out of range"
    raw_z[data_pos] ^= 0xFF
    corrupt_zip.write_bytes(bytes(raw_z))
    expect_raises(
        lambda: mod["_validate_windows_zip"](
            corrupt_zip, win_prefix, "1.43.0", sel_p, auto_p, asset_p, require_sdl_dll=True
        ),
        "zip corrupt crc",
    )

    # Hata geri alma: önceki JSON korunmalı
    guard_bytes = b'{"paket":"prev"}\n'
    guard_json = base / "guard.json"
    guard_json.write_bytes(guard_bytes)
    bad_pe_file = base / "bad_pe.exe"
    bad_pe_file.write_bytes(b"NOT_A_PE_BINARY")
    bad_arch_pe = base / "pe32.exe"
    bad_arch_pe.write_bytes(make_pe64_bytes(0x014C))

    for cmd, label, env in [
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(guard_json), "--repo-root", str(syn)], "paket editor rc1", {**os.environ, "FAKE_ED_MODE": "rc1"}),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(guard_json), "--repo-root", str(syn)], "paket player no_ok", {**os.environ, "FAKE_PL_MODE": "no_ok"}),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(guard_json), "--repo-root", str(syn)], "paket player bad_frames", {**os.environ, "FAKE_PL_MODE": "bad_frames"}),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--win-player", str(bad_pe_file), "--json-out", str(guard_json), "--repo-root", str(syn)], "paket bad win pe", None),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--win-player", str(bad_arch_pe), "--json-out", str(guard_json), "--repo-root", str(syn)], "paket pe32 arch", None),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--win-sdl-dll", str(win_sdl), "--json-out", str(guard_json), "--repo-root", str(syn)], "paket sdl without win-player", None),
    ]:
        run_expect_fail(cmd, label, env=env)
        assert guard_json.read_bytes() == guard_bytes, f"{label} önceki JSON'u bozdu"

    for tag, blob in _make_bad_png_fixtures().items():
        bad_pk_repo = base / f"pk_bad_{tag}"
        shutil.copytree(syn, bad_pk_repo)
        (bad_pk_repo / "tests/fixtures/images/red.png").write_bytes(blob)
        run_expect_fail(
            [sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(guard_json), "--repo-root", str(bad_pk_repo)],
            f"paket bad fixture {tag}",
        )
        assert guard_json.read_bytes() == guard_bytes

    # CLI, sembolik bağlantı, FIFO, aygıt, boş/çalıştırılamaz yürütülebilir, korumalı dizin reddi
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(fake_editor)
    fifo_ed = base / "fifo_ed"
    os.mkfifo(fifo_ed)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(guard_json)
    fifo_json = base / "fifo.json"
    os.mkfifo(fifo_json)
    dir_json = base / "dir_json"
    dir_json.mkdir()

    # Bozuk PNG/WAV fikstürü ve sembolik editor-data
    bad_repo = base / "bad_repo"
    shutil.copytree(syn, bad_repo)
    (bad_repo / "tests/fixtures/images/red.png").write_bytes(b"CORRUPT")
    bad_wav_repo = base / "bad_wav_repo"
    shutil.copytree(syn, bad_wav_repo)
    (bad_wav_repo / "tests/fixtures/audio/tone.wav").write_bytes(b"NOT_WAV")
    sym_data_bin = base / "sym_data_bin"
    sym_data_bin.mkdir()
    sym_pl_in = write_exec(sym_data_bin / "mathot-player", "#!/bin/sh\nexit 0\n")
    (sym_data_bin / "editor-data").symlink_to(bin_dir / "editor-data")

    for cmd, label in [
        ([sys.executable, str(PAKET_PY)], "paket missing args"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--unknown"], "paket unknown flag"),
        ([sys.executable, str(PAKET_PY), "", str(fake_player), "--repo-root", str(syn)], "paket empty editor"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), "   ", "--repo-root", str(syn)], "paket blank player"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_editor), "--repo-root", str(syn)], "paket same ed/pl"),
        ([sys.executable, str(PAKET_PY), str(sym_ed), str(fake_player), "--repo-root", str(syn)], "paket sym ed"),
        ([sys.executable, str(PAKET_PY), str(fifo_ed), str(fake_player), "--repo-root", str(syn)], "paket fifo ed"),
        ([sys.executable, str(PAKET_PY), str(non_exec), str(fake_player), "--repo-root", str(syn)], "paket non-exec ed"),
        ([sys.executable, str(PAKET_PY), str(empty_exec), str(fake_player), "--repo-root", str(syn)], "paket empty exec"),
        ([sys.executable, str(PAKET_PY), "/dev/null", str(fake_player), "--repo-root", str(syn)], "paket /dev/null ed"),
        ([sys.executable, str(PAKET_PY), str(base / "NUL"), str(fake_player), "--repo-root", str(syn)], "paket NUL ed"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(sym_pl_in), "--repo-root", str(syn)], "paket sym editor-data"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--repo-root", str(bad_repo)], "paket bad png"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--repo-root", str(bad_wav_repo)], "paket bad wav"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(sym_json), "--repo-root", str(syn)], "paket sym json"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(fifo_json), "--repo-root", str(syn)], "paket fifo json"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(dir_json), "--repo-root", str(syn)], "paket dir json"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", "/dev/null", "--repo-root", str(syn)], "paket /dev/null json"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(base / "COM1.json"), "--repo-root", str(syn)], "paket COM1 json"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "paket protected docs"),
        ([sys.executable, str(PAKET_PY), str(fake_editor), str(fake_player), "--json-out", str(fake_editor), "--repo-root", str(syn)], "paket json collides editor"),
    ]:
        run_expect_fail(cmd, label)


def test_studyo_paketle_editor(tmp: Path) -> None:
    base = tmp / "paketle_editor"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bin_dir = base / "bin"
    (bin_dir / "editor-data").mkdir(parents=True)
    (bin_dir / "editor-data/icon.png").write_bytes(make_png_bytes(4, 4))

    fake_player = write_exec(
        bin_dir / "mathot-player",
        f"""#!{sys.executable}
import os
from pathlib import Path
import sys

mode = os.environ.get("FAKE_ED_MODE", "ok")
if mode == "no_switch":
    print("PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0")
    raise SystemExit(0)
if mode == "bad_frames":
    print("PLAYER_PROJECT_OK nodes=2 rules=4 frames=9 score=0")
    raise SystemExit(0)
frames = "5"
if "--smoke-frames" in sys.argv:
    frames = sys.argv[sys.argv.index("--smoke-frames") + 1]
proj = Path(sys.argv[sys.argv.index("--project") + 1])
if (proj / "scenes/scene2.mtscene").is_file():
    print(f"PLAYER_PROJECT_OK nodes=2 rules=0 frames={{frames}} score=0")
    print("PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2")
else:
    print(f"PLAYER_PROJECT_OK nodes=2 rules=4 frames={{frames}} score=0")
""",
    )
    fake_editor = write_exec(
        bin_dir / "mathot-editor",
        f"""#!{sys.executable}
import os
from pathlib import Path
import shutil
import sys

mode = os.environ.get("FAKE_ED_MODE", "ok")
cmd = sys.argv[1]
if cmd == "--test-nocode-build":
    proj = Path(sys.argv[2])
    red, green, wav = Path(sys.argv[3]), Path(sys.argv[4]), Path(sys.argv[5])
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    shutil.copy2(red, proj / "assets/red.png")
    shutil.copy2(green, proj / "assets/green.png")
    shutil.copy2(wav, proj / "assets/tone.wav")
    (proj / "project.mtproj").write_text("ok\\n", encoding="utf-8")
    (proj / "scenes/main.mtscene").write_text("scene\\n", encoding="utf-8")
    (proj / "scenes/main.mtscene.selection").write_text("1\\n", encoding="utf-8")
    raise SystemExit(0)
if cmd == "--test-multi-scene":
    proj = Path(sys.argv[2])
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    (proj / "project.mtproj").write_text("ok\\n", encoding="utf-8")
    (proj / "scenes/main.mtscene").write_text("s1\\n", encoding="utf-8")
    (proj / "scenes/scene2.mtscene").write_text("s2\\n", encoding="utf-8")
    raise SystemExit(0)
if cmd == "--test-export-game":
    proj = Path(sys.argv[2])
    out = Path(sys.argv[3])
    out.mkdir(parents=True, exist_ok=True)
    (out / "editor-data").mkdir()
    (out / "editor-data/icon.png").write_bytes(b"icon")
    (out / "LICENSES").mkdir()
    (out / "LICENSES/third_party.md").write_text("ok\\n", encoding="utf-8")
    (out / "VERSION.txt").write_text("mathot=1.43.0\\n", encoding="utf-8")
    sibling_pl = Path(__file__).resolve().with_name("mathot-player")
    shutil.copy2(sibling_pl, out / "mathot-player")
    (out / "mathot-player").chmod(0o755)
    launcher = out / "oyna.sh"
    launcher.write_text('#!/usr/bin/env sh\\nDIR="$(cd "$(dirname "$0")" && pwd)"\\nexec "$DIR/mathot-player" --project "$DIR/project" "$@"\\n', encoding="utf-8")
    launcher.chmod(0o755)
    def ignore_fn(d, names):
        if mode == "leak_selection":
            return []
        if Path(d).name == "scenes":
            return [n for n in names if n.endswith((".selection", ".autosave"))]
        return []
    shutil.copytree(proj, out / "project", ignore=ignore_fn)
    if mode == "plant_symlink":
        (out / "bad_link").symlink_to(out / "VERSION.txt")
    if mode == "no_guard":
        print("export_game_ok files=6")
    else:
        print("export_game_ok files=6 guard=preserved")
    raise SystemExit(0)
raise SystemExit(2)
""",
    )

    j1 = base / "exp1.json"
    r1 = run_expect_ok(
        [sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(j1), "--repo-root", str(syn)],
        "studyo-paketle-editor happy",
    )
    assert r1.stdout.strip() == "editor_export_game_ok moved_clean=1 unicode_space=1 multi_scene_export=1 PLAYER_PROJECT_OK"
    d1 = json.loads(j1.read_text(encoding="utf-8"))
    assert d1["moved_clean"] is True and d1["unicode_space"] is True and d1["multi_scene_export"] is True
    assert d1["single_scene_player"] == {"nodes": 2, "rules": 4, "frames": 5, "score": 0}
    assert d1["multi_scene_player"] == {"nodes": 2, "rules": 0, "frames": 20, "score": 0}

    # fixtures/ geri dönüş yolu
    alt_repo_base = base / "alt_repo_wrap"
    alt_repo = make_synthetic_repo(alt_repo_base, with_tests_fixtures=False, with_root_fixtures=True)
    run_expect_ok(
        [sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--repo-root", str(alt_repo)],
        "studyo-paketle-editor root fixtures fallback",
    )

    # Hata geri alma: guard JSON korunmalı
    guard_bytes = b'{"export":"prev"}\n'
    guard_json = base / "exp_guard.json"
    guard_json.write_bytes(guard_bytes)
    for bad_mode in ("no_guard", "leak_selection", "plant_symlink", "no_switch", "bad_frames"):
        run_expect_fail(
            [sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(guard_json), "--repo-root", str(syn)],
            f"paketle-editor {bad_mode}",
            env={**os.environ, "FAKE_ED_MODE": bad_mode},
        )
        assert guard_json.read_bytes() == guard_bytes

    for tag, blob in _make_bad_png_fixtures().items():
        bad_repo = base / f"pe_bad_{tag}"
        shutil.copytree(syn, bad_repo)
        (bad_repo / "tests/fixtures/images/red.png").write_bytes(blob)
        run_expect_fail(
            [sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(guard_json), "--repo-root", str(bad_repo)],
            f"paketle-editor bad fixture {tag}",
        )
        assert guard_json.read_bytes() == guard_bytes

    # CLI, sembolik, FIFO, aygıt, eksik kardeş player/editor-data ve korumalı dizin reddi
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(fake_editor)
    fifo_ed = base / "fifo_ed"
    os.mkfifo(fifo_ed)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(guard_json)
    fifo_json = base / "fifo.json"
    os.mkfifo(fifo_json)
    dir_json = base / "dir_json"
    dir_json.mkdir()
    alone_dir = base / "alone"
    alone_ed = write_exec(alone_dir / "mathot-editor", "#!/bin/sh\nexit 0\n")

    for cmd, label in [
        ([sys.executable, str(PAKETLE_EDITOR_PY)], "pe missing args"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--unknown"], "pe unknown flag"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), "", "--repo-root", str(syn)], "pe empty ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), "   ", "--repo-root", str(syn)], "pe blank ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(sym_ed), "--repo-root", str(syn)], "pe sym ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fifo_ed), "--repo-root", str(syn)], "pe fifo ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(non_exec), "--repo-root", str(syn)], "pe non-exec ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(empty_exec), "--repo-root", str(syn)], "pe empty exec"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(alone_ed), "--repo-root", str(syn)], "pe missing sibling player"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), "/dev/null", "--repo-root", str(syn)], "pe /dev/null ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(base / "NUL"), "--repo-root", str(syn)], "pe NUL ed"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(sym_json), "--repo-root", str(syn)], "pe sym json"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(fifo_json), "--repo-root", str(syn)], "pe fifo json"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(dir_json), "--repo-root", str(syn)], "pe dir json"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "pe protected docs"),
        ([sys.executable, str(PAKETLE_EDITOR_PY), str(fake_editor), "--json-out", str(fake_player), "--repo-root", str(syn)], "pe json collides player"),
    ]:
        run_expect_fail(cmd, label)


def test_studyo_varlik_denetimi(tmp: Path) -> None:
    base = tmp / "varlik"
    base.mkdir()
    syn = make_synthetic_repo(base)

    fake_editor_src = f"""#!{sys.executable}
import os
from pathlib import Path
import shutil
import sys

def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{{h:016x}}"

def write_csum(path: Path, header: str, body: bytes) -> None:
    path.write_bytes(f"{{header}}\\nchecksum={{fnv1a_64(body)}}\\n".encode("ascii") + body)

def verify_csum(path: Path, header: str) -> str:
    raw = path.read_bytes()
    prefix = f"{{header}}\\nchecksum=".encode("ascii")
    assert raw.startswith(prefix)
    got = raw[len(prefix):len(prefix) + 16].decode("ascii")
    body = raw[len(prefix) + 17:]
    assert fnv1a_64(body) == got
    return body.decode("utf-8")

mode = os.environ.get("FAKE_ED_MODE", "ok")
cmd = sys.argv[1]
if cmd == "--test-nocode-build":
    if mode == "build_fail":
        raise SystemExit(1)
    proj = Path(sys.argv[2])
    red, green, wav = Path(sys.argv[3]), Path(sys.argv[4]), Path(sys.argv[5])
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    shutil.copy2(red, proj / "assets/red.png")
    shutil.copy2(green, proj / "assets/green.png")
    shutil.copy2(wav, proj / "assets/tone.wav")
    write_csum(proj / "project.mtproj", "mathot-project-v1", b"name=Audit\\nengine=1.43.0\\nmain_scene=scenes/main.mtscene\\n")
    sbody = (
        b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Hero|assets/red.png\\n"
        b"2|0|3f800000|00000000|00000000|3f800000|3f800000|1|Goal|assets/green.png\\n"
    )
    write_csum(proj / "scenes/main.mtscene", "mathot-scene-v1", sbody)
    rbody = b"rule|1|0|1|0|0|0|assets/tone.wav\\n"
    write_csum(proj / "scenes/main.mtscene.rules", "mathot-rules-v1", rbody)
    raise SystemExit(0)
if cmd == "--test-nocode-play":
    if mode == "play_bad":
        print("max_x=0.500 final_x=-1.700 audio=0 score=0 restarts=1")
        raise SystemExit(0)
    proj = Path(sys.argv[2])
    rtext = verify_csum(proj / "scenes/main.mtscene.rules", "mathot-rules-v1")
    l2text = verify_csum(proj / "scenes/level2.mtscene", "mathot-scene-v1")
    assert "assets/tone.wav" in rtext and "TONE.WAV" not in rtext
    assert "assets/green.png" in l2text and "eksik_dusman.png" not in l2text
    print("nocode_play max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1")
    raise SystemExit(0)
raise SystemExit(2)
"""
    fake_editor = write_exec(base / "mathot-editor", fake_editor_src)

    # Happy path 1: standart depo düzeni
    j1 = base / "varlik1.json"
    r1 = run_expect_ok(
        [sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(j1), "--repo-root", str(syn)],
        "studyo-varlik-denetimi happy",
    )
    assert r1.stdout.strip() == "asset_audit_ok before=(missing=1,dup=1,unused=2,case=2) after=(missing=0,case=0) audio=1"
    d1 = json.loads(j1.read_text(encoding="utf-8"))
    assert d1["before"] == {"missing": 1, "duplicates": 1, "unused": 2, "case_conflicts": 2}
    assert d1["after"]["missing"] == 0 and d1["after"]["case_conflicts"] == 0
    assert d1["unused_preserved"] is True and d1["checksums_verified"] is True and d1["play_verified"] is True

    # Happy path 2: windows-gpu.yml $studio düzeni (fixtures/ ve scripts/varlik-denetle.py)
    studio = base / "studio"
    studio_scripts = studio / "scripts"
    studio_scripts.mkdir(parents=True)
    shutil.copy2(VARLIK_DENETLE_SRC, studio_scripts / "varlik-denetle.py")
    write_fixtures(studio / "fixtures")
    studio_ed = write_exec(studio / "mathot-editor", fake_editor_src)
    j2 = base / "varlik2.json"
    run_expect_ok(
        [sys.executable, str(VARLIK_PY), str(studio_ed), "--json-out", str(j2), "--repo-root", str(studio)],
        "studyo-varlik-denetimi $studio layout",
    )
    assert json.loads(j2.read_text(encoding="utf-8"))["audio"] == 1

    # Hata geri alma: önceki JSON korunmalı
    guard_bytes = b'{"audit":"prev"}\n'
    guard_json = base / "varlik_guard.json"
    guard_json.write_bytes(guard_bytes)
    for bad_mode in ("build_fail", "play_bad"):
        run_expect_fail(
            [sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(guard_json), "--repo-root", str(syn)],
            f"varlik {bad_mode}",
            env={**os.environ, "FAKE_ED_MODE": bad_mode},
        )
        assert guard_json.read_bytes() == guard_bytes

    # Bozuk denetleyici JSON çıktısı
    broken_repo = base / "broken_auditor_repo"
    shutil.copytree(syn, broken_repo)
    (broken_repo / "scripts/varlik-denetle.py").write_text('print("not-json")\n', encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(guard_json), "--repo-root", str(broken_repo)],
        "varlik broken auditor json",
    )
    assert guard_json.read_bytes() == guard_bytes

    for tag, blob in _make_bad_png_fixtures().items():
        bad_vd_repo = base / f"vd_bad_{tag}"
        shutil.copytree(syn, bad_vd_repo)
        (bad_vd_repo / "tests/fixtures/images/red.png").write_bytes(blob)
        run_expect_fail(
            [sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(guard_json), "--repo-root", str(bad_vd_repo)],
            f"varlik bad fixture {tag}",
        )
        assert guard_json.read_bytes() == guard_bytes

    # CLI, sembolik, FIFO, aygıt, sembolik fixture ve korumalı dizin reddi
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(fake_editor)
    fifo_ed = base / "fifo_ed"
    os.mkfifo(fifo_ed)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(guard_json)
    fifo_json = base / "fifo.json"
    os.mkfifo(fifo_json)
    dir_json = base / "dir_json"
    dir_json.mkdir()

    sym_fix_repo = base / "sym_fix_repo"
    shutil.copytree(syn, sym_fix_repo)
    (sym_fix_repo / "tests/fixtures/images/red.png").unlink()
    (sym_fix_repo / "tests/fixtures/images/red.png").symlink_to(syn / "tests/fixtures/images/red.png")

    for cmd, label in [
        ([sys.executable, str(VARLIK_PY)], "vd missing args"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--unknown"], "vd unknown flag"),
        ([sys.executable, str(VARLIK_PY), "", "--repo-root", str(syn)], "vd empty ed"),
        ([sys.executable, str(VARLIK_PY), "  ", "--repo-root", str(syn)], "vd blank ed"),
        ([sys.executable, str(VARLIK_PY), str(sym_ed), "--repo-root", str(syn)], "vd sym ed"),
        ([sys.executable, str(VARLIK_PY), str(fifo_ed), "--repo-root", str(syn)], "vd fifo ed"),
        ([sys.executable, str(VARLIK_PY), str(non_exec), "--repo-root", str(syn)], "vd non-exec ed"),
        ([sys.executable, str(VARLIK_PY), str(empty_exec), "--repo-root", str(syn)], "vd empty exec"),
        ([sys.executable, str(VARLIK_PY), "/dev/null", "--repo-root", str(syn)], "vd /dev/null ed"),
        ([sys.executable, str(VARLIK_PY), str(base / "NUL"), "--repo-root", str(syn)], "vd NUL ed"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--repo-root", str(sym_fix_repo)], "vd sym fixture"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(sym_json), "--repo-root", str(syn)], "vd sym json"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(fifo_json), "--repo-root", str(syn)], "vd fifo json"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(dir_json), "--repo-root", str(syn)], "vd dir json"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "vd protected docs"),
        ([sys.executable, str(VARLIK_PY), str(fake_editor), "--json-out", str(fake_editor), "--repo-root", str(syn)], "vd json collides editor"),
    ]:
        run_expect_fail(cmd, label)


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        test_studyo_paket(tmp)
        test_studyo_paketle_editor(tmp)
        test_studyo_varlik_denetimi(tmp)
    print("STUDIO_PACK_AUDIT_OK")


if __name__ == "__main__":
    main()
