"""D7.15: studyo-kare-olcum.py, studyo-olcek.py ve studyo-guncelleme.py regresyon testi."""
import json
import os
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
from unittest.mock import Mock, patch
import zlib

ROOT = Path(__file__).resolve().parents[1]
KARE_PY = ROOT / "scripts/studyo-kare-olcum.py"
OLCEK_PY = ROOT / "scripts/studyo-olcek.py"
GUNC_PY = ROOT / "scripts/studyo-guncelleme.py"

PROTECTED_DIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def make_png_bytes(width: int, height: int, rgba: tuple[int, int, int, int] = (20, 40, 80, 255)) -> bytes:
    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    row = b"\x00" + bytes(rgba) * width
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(row * height, 1)) + chunk(b"IEND", b"")


def make_synthetic_repo(base: Path) -> Path:
    repo = base / "syn_repo"
    for d in PROTECTED_DIRS:
        (repo / d).mkdir(parents=True, exist_ok=True)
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


def write_exec(path: Path, body: str) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(body, encoding="utf-8")
    path.chmod(0o755)
    return path


def build_fake_probe_so(dest: Path) -> Path:
    cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not cc:
        raise RuntimeError("Sahte ELF .so derlemek için C derleyicisi bulunamadı.")
    res = subprocess.run(
        [cc, "-shared", "-fPIC", "-x", "c", "-", "-o", str(dest)],
        input="void mathot_test_probe(void) {}\n",
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    if res.returncode != 0 or not dest.is_file():
        raise RuntimeError(f"Sahte probe .so derlenemedi:\n{res.stdout}\n{res.stderr}")
    return dest


def test_kare_olcum(tmp: Path) -> None:
    base = tmp / "kare"
    base.mkdir()
    syn = make_synthetic_repo(base)
    bin_dir = base / "bin"
    bin_dir.mkdir()
    magick_dir = base / "tools_bin"
    magick_dir.mkdir()

    probe_so = build_fake_probe_so(base / "fake_probe.so")

    fake_editor_code = f"""#!{sys.executable}
import os
from pathlib import Path
import struct
import sys
import zlib

def write_png(path: str, w: int, h: int, bad: bool = False, mode: str = "ok") -> None:
    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)
    if bad:
        Path(path).write_bytes(b"NOT_A_PNG")
        return
    row = b"\\x00" + bytes((12, 34, 56, 255)) * w
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    stream = zlib.compress(row * h, 1)
    if mode == "trailing_zlib_png":
        idat = chunk(b"IDAT", stream + b"x")
    elif mode == "split_idat_png":
        idat = chunk(b"IDAT", stream[:3]) + chunk(b"tEXt", b"k\\0v") + chunk(b"IDAT", stream[3:])
    else:
        idat = chunk(b"IDAT", stream)
    data = b"\\x89PNG\\r\\n\\x1a\\n" + chunk(b"IHDR", ihdr) + idat + chunk(b"IEND", b"")
    Path(path).write_bytes(data)

mode = os.environ.get("FAKE_PERF_MODE", "ok")
flag = sys.argv[1]
sub = sys.argv[3]
if sub == "build":
    nodes = "64" if mode == "bad_fixture" else "128"
    print(f"FRAME_PERF_FIXTURE_OK nodes={{nodes}} clips=16 rules=3 atlases=2")
    raise SystemExit(0)

shot = sys.argv[4]
is_compact = "compact" in flag
if sub == "edit":
    role = "editor_edit"
    w, h = (960, 660) if is_compact else (1360, 824)
else:
    role = "editor_play"
    w, h = 1360, 824

if mode == "wrong_role":
    role = "wrong_role"
if mode == "wrong_size":
    w, h = 640, 480

bad_png = mode == "bad_png"
png_w, png_h = (100, 100) if mode == "wrong_png_dims" else (w, h)
write_png(shot, png_w, png_h, bad=bad_png, mode=mode)

cpu_p50, cpu_p95 = "120.5", "180.0"
if mode == "nan_metric":
    cpu_p50 = "nan"
elif mode == "inf_metric":
    cpu_p95 = "inf"
elif mode == "inverted_p50_p95":
    cpu_p50, cpu_p95 = "250.0", "100.0"

tex_delta = "1" if mode == "tex_destroy" else "0"
probe_val = "0" if mode == "probe_zero" else ("1" if os.environ.get("LD_PRELOAD") else "0")
life_ok = "0" if mode == "life_fail" else "1"
life_exp = "20"
life_des = "10" if mode == "life_short" else "20"
score = "42" if (mode == "score_mismatch" and sub == "play") else "10"
state_hash = "deadbeefdeadbeef" if (mode == "hash_mismatch" and sub == "play") else "0123456789abcdef"

print(
    f"FRAME_PERF_OK role={{role}} size={{w}}x{{h}} nodes=128 clips=16 warmup=15 "
    f"frames=120 probe={{probe_val}} "
    f"draw_calls_p50=10 draw_calls_p95=12 draw_calls_max=14 "
    f"step_p50_us=10.0 step_p95_us=15.0 draw_p50_us=50.0 draw_p95_us=70.0 "
    f"cpu_p50_us={{cpu_p50}} cpu_p95_us={{cpu_p95}} "
    f"present_p50_us=5.0 present_p95_us=9.0 total_p50_us=125.5 total_p95_us=189.0 "
    f"malloc_sum=0 calloc_sum=0 realloc_sum=0 free_sum=0 alloc_bytes_sum=0 "
    f"alloc_p50=0 alloc_p95=0 realloc_p50=0 realloc_p95=0 "
    f"step_alloc_sum=0 draw_alloc_sum=0 present_alloc_sum=0 "
    f"step_realloc_sum=0 draw_realloc_sum=0 present_realloc_sum=0 "
    f"proc_allocs_sum=0 proc_reallocs_sum=0 "
    f"rss_before_mb=24.50 rss_after_mb=24.75 tex_destroyed_delta={{tex_delta}} "
    f"clipped=0 score={{score}} state_hash={{state_hash}}"
)
print(f"FRAME_PERF_LIFETIME expected={{life_exp}} destroyed={{life_des}} ok={{life_ok}}")
"""
    fake_player_code = f"""#!{sys.executable}
import os
from pathlib import Path
import struct
import sys
import zlib

def write_png(path: str, w: int, h: int) -> None:
    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)
    row = b"\\x00" + bytes((12, 34, 56, 255)) * w
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    data = b"\\x89PNG\\r\\n\\x1a\\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(row * h, 1)) + chunk(b"IEND", b"")
    Path(path).write_bytes(data)

mode = os.environ.get("FAKE_PERF_MODE", "ok")
shot = sys.argv[4]
write_png(shot, 960, 600)
probe_val = "1" if os.environ.get("LD_PRELOAD") else "0"
print(
    f"FRAME_PERF_OK role=player_play size=960x600 nodes=128 clips=16 warmup=15 "
    f"frames=120 probe={{probe_val}} "
    f"draw_calls_p50=10 draw_calls_p95=12 draw_calls_max=14 "
    f"step_p50_us=10.0 step_p95_us=15.0 draw_p50_us=50.0 draw_p95_us=70.0 "
    f"cpu_p50_us=110.0 cpu_p95_us=160.0 "
    f"present_p50_us=5.0 present_p95_us=9.0 total_p50_us=115.0 total_p95_us=169.0 "
    f"malloc_sum=0 calloc_sum=0 realloc_sum=0 free_sum=0 alloc_bytes_sum=0 "
    f"alloc_p50=0 alloc_p95=0 realloc_p50=0 realloc_p95=0 "
    f"step_alloc_sum=0 draw_alloc_sum=0 present_alloc_sum=0 "
    f"step_realloc_sum=0 draw_realloc_sum=0 present_realloc_sum=0 "
    f"proc_allocs_sum=0 proc_reallocs_sum=0 "
    f"rss_before_mb=18.00 rss_after_mb=18.25 tex_destroyed_delta=0 "
    f"clipped=0 score=10 state_hash=0123456789abcdef"
)
print("FRAME_PERF_LIFETIME expected=12 destroyed=12 ok=1")
"""
    fake_magick_code = f"""#!{sys.executable}
import os
import sys

mode = os.environ.get("FAKE_MAGICK_MODE", "ok")
if mode == "error":
    sys.stderr.write("compare failed\\n")
    raise SystemExit(2)
if mode == "nan":
    sys.stderr.write("nan (nan)\\n")
    raise SystemExit(1)
if mode == "high":
    sys.stderr.write("500.0 (0.007)\\n")
    raise SystemExit(1)
sys.stderr.write("12 (0.00018)\\n")
raise SystemExit(0)
"""
    ed = write_exec(bin_dir / "mathot-editor", fake_editor_code)
    pl = write_exec(bin_dir / "mathot-player", fake_player_code)
    write_exec(magick_dir / "magick", fake_magick_code)

    env_base = {**os.environ, "PATH": f"{magick_dir}:{os.environ.get('PATH', '')}"}

    # Happy path 1: --probe, --shots-dir (keep.png korunmalı), --save-ref-dir, --json-out.
    shots = base / "shots"
    shots.mkdir()
    keep_png = shots / "keep.png"
    keep_bytes = make_png_bytes(8, 8)
    keep_png.write_bytes(keep_bytes)
    ref_dir = base / "ref"
    json_out = base / "perf1.json"

    r1 = run_expect_ok(
        [
            sys.executable, str(KARE_PY), str(ed), str(pl),
            "--probe", str(probe_so),
            "--shots-dir", str(shots),
            "--save-ref-dir", str(ref_dir),
            "--json-out", str(json_out),
            "--repo-root", str(syn),
        ],
        "kare happy 1",
        env=env_base,
    )
    assert "FRAME_PERF_ALL_OK" in r1.stdout
    assert keep_png.read_bytes() == keep_bytes
    assert (shots / "scene-perf-1360x824.png").is_file()
    assert (shots / "scene-perf-960x660.png").is_file()
    assert (ref_dir / "metrics.json").is_file()
    parsed1 = json.loads(json_out.read_text(encoding="utf-8"))
    assert set(parsed1["results"].keys()) == {
        "editor_edit_1360x824", "editor_edit_960x660", "editor_play_1360x824", "player_play_960x600"
    }
    assert parsed1["results"]["editor_play_1360x824"]["probe"] == "1"

    # Happy path 2: --compare-ref-dir ve mevcut --json-out atomik güncelleme.
    json_out_bytes_before = json_out.read_bytes()
    r2 = run_expect_ok(
        [
            sys.executable, str(KARE_PY), str(ed), str(pl),
            "--probe", str(probe_so),
            "--compare-ref-dir", str(ref_dir),
            "--json-out", str(json_out),
            "--repo-root", str(syn),
        ],
        "kare happy 2",
        env=env_base,
    )
    assert "FRAME_PERF_PARITY_OK" in r2.stdout
    parsed2 = json.loads(json_out.read_text(encoding="utf-8"))
    assert parsed2["pae"]["editor_edit_1360x824"] == 12.0
    assert json_out.read_bytes() != json_out_bytes_before

    # Hata geri alma: önceki JSON, shots ve ref dosyaları değişmemeli, oluşturulmamış dizin kalmamalı.
    prev_json = b'{"keep":"ok"}\n'
    json_guard = base / "guard.json"
    json_guard.write_bytes(prev_json)
    shot_1360_prev = (shots / "scene-perf-1360x824.png").read_bytes()
    ref_metrics_prev = (ref_dir / "metrics.json").read_bytes()
    uncreated_dir = base / "should_not_exist"

    for mode in (
        "bad_fixture", "wrong_role", "wrong_size", "nan_metric", "inf_metric",
        "inverted_p50_p95", "tex_destroy", "life_fail", "life_short",
        "probe_zero", "bad_png", "wrong_png_dims", "trailing_zlib_png",
        "split_idat_png", "hash_mismatch", "score_mismatch",
    ):
        run_expect_fail(
            [
                sys.executable, str(KARE_PY), str(ed), str(pl),
                "--probe", str(probe_so),
                "--shots-dir", str(shots),
                "--save-ref-dir", str(ref_dir),
                "--json-out", str(json_guard),
                "--repo-root", str(syn),
            ],
            f"kare fail {mode}",
            env={**env_base, "FAKE_PERF_MODE": mode},
        )
        assert json_guard.read_bytes() == prev_json
        assert (shots / "scene-perf-1360x824.png").read_bytes() == shot_1360_prev
        assert (ref_dir / "metrics.json").read_bytes() == ref_metrics_prev

    run_expect_fail(
        [
            sys.executable, str(KARE_PY), str(ed), str(pl),
            "--shots-dir", str(uncreated_dir),
            "--repo-root", str(syn),
        ],
        "kare uncreated dir on fail",
        env={**env_base, "FAKE_PERF_MODE": "bad_fixture"},
    )
    assert not uncreated_dir.exists()

    for m_mode in ("high", "error", "nan"):
        run_expect_fail(
            [
                sys.executable, str(KARE_PY), str(ed), str(pl),
                "--probe", str(probe_so),
                "--compare-ref-dir", str(ref_dir),
                "--json-out", str(json_guard),
                "--repo-root", str(syn),
            ],
            f"kare magick {m_mode}",
            env={**env_base, "FAKE_MAGICK_MODE": m_mode},
        )
        assert json_guard.read_bytes() == prev_json

    bad_ref_nan = base / "bad_ref_nan"
    shutil.copytree(ref_dir, bad_ref_nan)
    (bad_ref_nan / "metrics.json").write_text('{"editor_edit_1360x824": NaN}', encoding="utf-8")
    run_expect_fail(
        [
            sys.executable, str(KARE_PY), str(ed), str(pl),
            "--compare-ref-dir", str(bad_ref_nan),
            "--repo-root", str(syn),
        ],
        "kare ref metrics NaN",
        env=env_base,
    )

    # CLI, yürütülebilir, probe, aygıt, sembolik bağlantı, FIFO ve korumalı dizin reddi.
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(ed)
    sym_pl = base / "sym_pl"
    sym_pl.symlink_to(pl)
    sym_probe = base / "sym_probe.so"
    sym_probe.symlink_to(probe_so)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\nexit 0\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    text_probe = base / "text_probe.so"
    text_probe.write_bytes(b"not an elf library " * 10)
    sym_dir = base / "sym_dir"
    sym_dir.symlink_to(shots)
    fifo_out = base / "fifo.json"
    os.mkfifo(fifo_out)
    sym_json = base / "sym.json"
    sym_json.symlink_to(json_guard)
    sym_shot_dir = base / "sym_shot_dir"
    sym_shot_dir.mkdir()
    (sym_shot_dir / "scene-perf-1360x824.png").symlink_to(keep_png)
    fifo_shot_dir = base / "fifo_shot_dir"
    fifo_shot_dir.mkdir()
    os.mkfifo(fifo_shot_dir / "scene-perf-1360x824.png")

    for cmd, label in [
        ([sys.executable, str(KARE_PY)], "kare missing args"),
        ([sys.executable, str(KARE_PY), "--unknown", str(ed), str(pl)], "kare unknown flag"),
        ([sys.executable, str(KARE_PY), "", str(pl), "--repo-root", str(syn)], "kare empty editor"),
        ([sys.executable, str(KARE_PY), str(ed), "   ", "--repo-root", str(syn)], "kare blank player"),
        ([sys.executable, str(KARE_PY), str(ed), str(ed), "--repo-root", str(syn)], "kare same bin"),
        ([sys.executable, str(KARE_PY), str(sym_ed), str(pl), "--repo-root", str(syn)], "kare sym editor"),
        ([sys.executable, str(KARE_PY), str(ed), str(sym_pl), "--repo-root", str(syn)], "kare sym player"),
        ([sys.executable, str(KARE_PY), str(non_exec), str(pl), "--repo-root", str(syn)], "kare non-exec"),
        ([sys.executable, str(KARE_PY), str(empty_exec), str(pl), "--repo-root", str(syn)], "kare empty exec"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--probe", "", "--repo-root", str(syn)], "kare empty probe"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--probe", str(sym_probe), "--repo-root", str(syn)], "kare sym probe"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--probe", str(text_probe), "--repo-root", str(syn)], "kare non-elf probe"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", "", "--repo-root", str(syn)], "kare empty shots"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--save-ref-dir", " ", "--repo-root", str(syn)], "kare blank save-ref"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--compare-ref-dir", "", "--repo-root", str(syn)], "kare empty compare-ref"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--json-out", "", "--repo-root", str(syn)], "kare empty json-out"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", "/dev", "--repo-root", str(syn)], "kare /dev shots"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "kare NUL json"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", str(syn / "src"), "--repo-root", str(syn)], "kare protected src"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--save-ref-dir", str(syn / "docs"), "--repo-root", str(syn)], "kare protected docs"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", str(syn / "assets"), "--repo-root", str(syn)], "kare protected assets"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--json-out", str(syn / "tests/out.json"), "--repo-root", str(syn)], "kare protected tests"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", str(shots), "--save-ref-dir", str(shots), "--repo-root", str(syn)], "kare colliding shots/ref"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--save-ref-dir", str(ref_dir), "--compare-ref-dir", str(ref_dir), "--repo-root", str(syn)], "kare colliding save/compare"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--compare-ref-dir", str(ref_dir), "--json-out", str(ref_dir / "metrics.json"), "--repo-root", str(syn)], "kare json collides metrics"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", str(sym_dir), "--repo-root", str(syn)], "kare sym shots dir"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", str(sym_shot_dir), "--repo-root", str(syn)], "kare sym shot png"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--shots-dir", str(fifo_shot_dir), "--repo-root", str(syn)], "kare fifo shot png"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--json-out", str(fifo_out), "--repo-root", str(syn)], "kare fifo json"),
        ([sys.executable, str(KARE_PY), str(ed), str(pl), "--json-out", str(sym_json), "--repo-root", str(syn)], "kare sym json"),
    ]:
        run_expect_fail(cmd, label, env=env_base)

    # Otomatik algılanan bozuk/sembolik libmathot_alloc_probe.so reddi.
    auto_bad_dir = base / "auto_bad_bin"
    auto_bad_dir.mkdir()
    auto_ed = write_exec(auto_bad_dir / "mathot-editor", fake_editor_code)
    auto_pl = write_exec(auto_bad_dir / "mathot-player", fake_player_code)
    (auto_bad_dir / "libmathot_alloc_probe.so").write_bytes(b"corrupt probe data" * 10)
    run_expect_fail(
        [sys.executable, str(KARE_PY), str(auto_ed), str(auto_pl), "--repo-root", str(syn)],
        "kare corrupt auto probe",
        env=env_base,
    )
    (auto_bad_dir / "libmathot_alloc_probe.so").unlink()
    (auto_bad_dir / "libmathot_alloc_probe.so").symlink_to(probe_so)
    run_expect_fail(
        [sys.executable, str(KARE_PY), str(auto_ed), str(auto_pl), "--repo-root", str(syn)],
        "kare symlink auto probe",
        env=env_base,
    )


def test_olcek(tmp: Path) -> None:
    base = tmp / "olcek"
    base.mkdir()
    syn = make_synthetic_repo(base)

    # wait_for_display doğrudan birim doğrulaması.
    wait_for_display = runpy.run_path(str(OLCEK_PY))["wait_for_display"]
    proc = Mock()
    proc.poll.return_value = None
    sock = Mock()
    sock.is_socket.side_effect = [False, True, True]
    owns = Mock(side_effect=[False, True])
    with patch("time.sleep") as sleep:
        wait_for_display(proc, sock, owns)
    assert owns.call_count == 2 and sleep.call_count == 2
    for bad_timeout in (-1, float("nan"), float("inf"), True):
        try:
            wait_for_display(proc, sock, lambda: True, timeout=bad_timeout)
        except ValueError:
            pass
        else:
            raise AssertionError(f"bad timeout kabul edildi: {bad_timeout!r}")

    sock.is_socket.side_effect = None
    sock.is_socket.return_value = True
    proc.poll.return_value = 9
    try:
        wait_for_display(proc, sock, lambda: True)
    except RuntimeError as exc:
        assert "çıkış kodu 9" in str(exc)
    else:
        raise AssertionError("Mutter erken çıkış yakalanmadı")

    # Sahte dbus-run-session, mutter, gi.repository.Gio ve mathot-editor.
    fake_bin = base / "fake_bin"
    fake_bin.mkdir()
    fake_py = base / "fake_py"
    gio_pkg = fake_py / "gi" / "repository"
    gio_pkg.mkdir(parents=True)
    (fake_py / "gi" / "__init__.py").write_text("", encoding="utf-8")
    (gio_pkg / "__init__.py").write_text("", encoding="utf-8")
    (gio_pkg / "Gio.py").write_text(
        """import os

class BusType:
    SESSION = 1

class DBusProxy:
    _scale = 1.0
    _serial = 1

    @classmethod
    def new_for_bus_sync(cls, *args):
        return cls()

    def NameHasOwner(self, sig, name, timeout=1000):
        return True

    def GetCurrentState(self):
        return (self._serial, [(("Virtual-1",), [("3840x2160@60",)])], [(0, 0, self._scale, 0, True, [])])

    def ApplyMonitorsConfig(self, sig, serial, method, logical, props):
        if os.environ.get("FAKE_SCALE_MODE") == "scale_stuck":
            return
        self._scale = float(logical[0][2])
        self._serial += 1
""",
        encoding="utf-8",
    )

    write_exec(
        fake_bin / "dbus-run-session",
        f"""#!{sys.executable}
import os
import subprocess
import sys

if os.environ.get("FAKE_DBUS_MODE") == "noop":
    raise SystemExit(0)
idx = sys.argv.index("--")
cmd = sys.argv[idx + 1:]
raise SystemExit(subprocess.run(cmd, check=False).returncode)
""",
    )
    write_exec(
        fake_bin / "mutter",
        f"""#!{sys.executable}
import os
from pathlib import Path
import socket
import sys
import time

if os.environ.get("FAKE_MUTTER_MODE") == "early_exit":
    raise SystemExit(5)

sock_path = Path(os.environ["XDG_RUNTIME_DIR"]) / "mathot-test"
srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
srv.bind(str(sock_path))
srv.listen(1)
try:
    while True:
        time.sleep(0.05)
finally:
    srv.close()
""",
    )
    fake_ed = write_exec(
        base / "mathot-editor",
        f"""#!{sys.executable}
import os
import sys

scale = int(sys.argv[2])
mode = os.environ.get("FAKE_PLACE_MODE", "ok")
if mode == "empty":
    raise SystemExit(0)
w, h = 1360, 824
pw, ph = w * scale, h * scale
density = float(scale)
err = "0.00000"
picks = [(5, 0), (6, 9), (7, 9), (8, 8)]
if mode == "nan_err":
    err = "nan"
elif mode == "high_err":
    err = "0.75000"
elif mode == "bad_pixels" and scale == 2:
    pw = w
elif mode == "bad_pick":
    picks = [(5, 9), (6, 9), (7, 9), (8, 8)]
print(f"window={{w}}x{{h}} pixels={{pw}}x{{ph}} density={{density:.2f}}")
print(f"camera=(0.0000,0.0000) zoom=80.000 id=8 drop=(500.0,300.0) error={{err}} px")
print(f"camera=(0.0000,0.0000) zoom=80.000 id=9 drop=(500.0,300.0) error=0.00000 px")
for step, picked in picks:
    print(f"step={{step}} picked={{picked}}")
""",
    )

    env_ok = {
        **os.environ,
        "PATH": f"{fake_bin}:{os.environ.get('PATH', '')}",
        "PYTHONPATH": f"{fake_py}:{os.environ.get('PYTHONPATH', '')}".rstrip(":"),
    }

    # Happy path with --json-out.
    json_out = base / "scale.json"
    run_expect_ok(
        [sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(json_out), "--repo-root", str(syn)],
        "olcek happy",
        env=env_ok,
    )
    data = json.loads(json_out.read_text(encoding="utf-8"))
    assert data["scales"]["1x"]["density"] == 1.0
    assert data["scales"]["2x"]["density"] == 2.0
    assert data["scales"]["2x"]["pixels"] == [2720, 1648]

    # Hata geri alma: önceki JSON korunmalı.
    guard_bytes = b'{"scale":"prev"}\n'
    json_guard = base / "scale_guard.json"
    json_guard.write_bytes(guard_bytes)
    for place_mode in ("empty", "nan_err", "high_err", "bad_pixels", "bad_pick"):
        run_expect_fail(
            [sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(json_guard), "--repo-root", str(syn)],
            f"olcek place {place_mode}",
            env={**env_ok, "FAKE_PLACE_MODE": place_mode},
        )
        assert json_guard.read_bytes() == guard_bytes

    for extra_env, label in [
        ({"FAKE_SCALE_MODE": "scale_stuck"}, "olcek scale stuck"),
        ({"FAKE_MUTTER_MODE": "early_exit"}, "olcek mutter early exit"),
        ({"FAKE_DBUS_MODE": "noop"}, "olcek noop dbus"),
    ]:
        run_expect_fail(
            [sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(json_guard), "--repo-root", str(syn)],
            label,
            env={**env_ok, **extra_env},
        )
        assert json_guard.read_bytes() == guard_bytes

    # CLI, yürütülebilir, araç, aygıt, sembolik, FIFO ve korumalı dizin reddi.
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(fake_ed)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(json_guard)
    fifo_json = base / "fifo.json"
    os.mkfifo(fifo_json)
    dir_json = base / "dir_json"
    dir_json.mkdir()

    for cmd, label, env_override in [
        ([sys.executable, str(OLCEK_PY)], "olcek missing args", env_ok),
        ([sys.executable, str(OLCEK_PY), "--unknown", str(fake_ed)], "olcek unknown flag", env_ok),
        ([sys.executable, str(OLCEK_PY), "", "--repo-root", str(syn)], "olcek empty editor", env_ok),
        ([sys.executable, str(OLCEK_PY), "   ", "--repo-root", str(syn)], "olcek blank editor", env_ok),
        ([sys.executable, str(OLCEK_PY), str(sym_ed), "--repo-root", str(syn)], "olcek sym editor", env_ok),
        ([sys.executable, str(OLCEK_PY), str(non_exec), "--repo-root", str(syn)], "olcek non-exec editor", env_ok),
        ([sys.executable, str(OLCEK_PY), str(empty_exec), "--repo-root", str(syn)], "olcek empty exec", env_ok),
        ([sys.executable, str(OLCEK_PY), "/dev/null", "--repo-root", str(syn)], "olcek /dev/null", env_ok),
        ([sys.executable, str(OLCEK_PY), str(base / "NUL"), "--repo-root", str(syn)], "olcek NUL", env_ok),
        ([sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", "", "--repo-root", str(syn)], "olcek empty json", env_ok),
        ([sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(sym_json), "--repo-root", str(syn)], "olcek sym json", env_ok),
        ([sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(fifo_json), "--repo-root", str(syn)], "olcek fifo json", env_ok),
        ([sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(dir_json), "--repo-root", str(syn)], "olcek dir json", env_ok),
        ([sys.executable, str(OLCEK_PY), str(fake_ed), "--json-out", str(syn / "src/out.json"), "--repo-root", str(syn)], "olcek protected src", env_ok),
        ([sys.executable, str(OLCEK_PY), str(fake_ed), "--repo-root", str(syn)], "olcek missing tools", {**env_ok, "PATH": str(base / "empty_path")}),
    ]:
        run_expect_fail(cmd, label, env=env_override)


def test_guncelleme(tmp: Path) -> None:
    base = tmp / "gunc"
    base.mkdir()
    syn = make_synthetic_repo(base)

    with patch.object(sys, "path", [str(GUNC_PY.parent), *sys.path]):
        mod = runpy.run_path(str(GUNC_PY))
    assert mod["f32_hex"](1.0) == "3f800000"

    def _chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    rgba_stream = zlib.compress((b"\x00" + bytes((1, 2, 3, 255)) * 2) * 2, 1)
    ihdr_rgba = struct.pack(">IIBBBBB", 2, 2, 8, 6, 0, 0, 0)
    ihdr_rgb = struct.pack(">IIBBBBB", 2, 2, 8, 2, 0, 0, 0)
    bad_png_cases = {
        "trailing_zlib": PNG_SIG + _chunk(b"IHDR", ihdr_rgba) + _chunk(b"IDAT", rgba_stream + b"x") + _chunk(b"IEND", b""),
        "split_idat": (
            PNG_SIG + _chunk(b"IHDR", ihdr_rgba)
            + _chunk(b"IDAT", rgba_stream[:3]) + _chunk(b"tEXt", b"k\0v") + _chunk(b"IDAT", rgba_stream[3:])
            + _chunk(b"IEND", b"")
        ),
        "rgb24": PNG_SIG + _chunk(b"IHDR", ihdr_rgb) + _chunk(b"IDAT", zlib.compress((b"\x00" + bytes((1, 2, 3)) * 2) * 2, 1)) + _chunk(b"IEND", b""),
        "wrong_dims": make_png_bytes(3, 2),
    }
    bad_png_path = base / "bad_gunc.png"
    for label, blob in bad_png_cases.items():
        bad_png_path.write_bytes(blob)
        try:
            mod["_validate_png_file"](bad_png_path, 2, 2)
        except ValueError:
            pass
        else:
            raise AssertionError(f"studyo-guncelleme {label} PNG reddedilmedi")
    for bad_f in (float("nan"), float("inf"), float("-inf"), True):
        try:
            mod["f32_hex"](bad_f)
        except ValueError:
            pass
        else:
            raise AssertionError(f"f32_hex geçersiz değeri kabul etti: {bad_f!r}")

    saves_dir = base / "saves_unit"
    saves_dir.mkdir()
    valid_save = saves_dir / "valid.mtsave"
    mod["write_save"](valid_save, 1, 2, 100, "anahtar")
    assert mod["read_save"](valid_save, 2) == {"ver": 1, "level": 2, "score": 100, "inventory": "anahtar"}

    # Bozuk kayıt senaryoları -> None dönmeli.
    bad_save = saves_dir / "bad.mtsave"
    body = b"level=2\nscore=100\ninventory=a\n"
    chk = mod["fnv1a_64"](body)
    bad_cases = [
        b"\xff\xfe\xfd\n",
        f"mathot-save-v1\nchecksum={chk}\nlevel=2\nscore=100\ninventory=a".encode("utf-8"),  # eksik \n
        f"mathot-save-v1\r\nchecksum={chk}\r\nlevel=2\r\nscore=100\r\ninventory=a\r\n".encode("utf-8"),
        b"mathot-save-v1a\nchecksum=0000000000000000\nlevel=1\nscore=1\ninventory=a\n",
        (
            f"mathot-save-v1\nchecksum={mod['fnv1a_64'](b'level=1\nlevel=2\nscore=1\ninventory=a\n')}\n"
            "level=1\nlevel=2\nscore=1\ninventory=a\n"
        ).encode("utf-8"),
        (
            f"mathot-save-v1\nchecksum={mod['fnv1a_64'](b'level=1\nscore=abc\ninventory=a\n')}\n"
            "level=1\nscore=abc\ninventory=a\n"
        ).encode("utf-8"),
    ]
    for raw in bad_cases:
        bad_save.write_bytes(raw)
        assert mod["read_save"](bad_save, 2) is None, f"Bozuk kayıt kabul edildi: {raw!r}"

    sym_save = saves_dir / "sym.mtsave"
    sym_save.symlink_to(valid_save)
    fifo_save = saves_dir / "fifo.mtsave"
    os.mkfifo(fifo_save)
    for bad_path in (sym_save, fifo_save):
        try:
            mod["read_save"](bad_path, 2)
        except ValueError:
            pass
        else:
            raise AssertionError(f"read_save güvensiz yolu kabul etti: {bad_path}")

    # Happy path 1: --player olmadan ve --json-out ile.
    j1 = base / "upd1.json"
    r1 = run_expect_ok(
        [sys.executable, str(GUNC_PY), "--json-out", str(j1), "--repo-root", str(syn)],
        "guncelleme happy no player",
    )
    assert "update_saves_ok" in r1.stdout and "legacy_player=1" not in r1.stdout
    d1 = json.loads(j1.read_text(encoding="utf-8"))
    assert d1["slots"] == 3 and d1["valid"] == 3 and d1["corrupted"] == 1 and d1["legacy_player"] is False

    # Happy path 2: sahte --player ile.
    fake_pl = write_exec(
        base / "mathot-player",
        f"""#!{sys.executable}
import os
mode = os.environ.get("FAKE_PL_MODE", "ok")
if mode == "rc1":
    raise SystemExit(1)
if mode == "empty":
    raise SystemExit(0)
if mode == "bad_score":
    print("PLAYER_PROJECT_OK nodes=1 rules=3 frames=35 score=0")
    raise SystemExit(0)
if mode == "bad_frames":
    print("PLAYER_PROJECT_OK nodes=1 rules=3 frames=20 score=10")
    raise SystemExit(0)
if mode == "bad_rules":
    print("PLAYER_PROJECT_OK nodes=1 rules=2 frames=35 score=10")
    raise SystemExit(0)
print("PLAYER_PROJECT_OK nodes=1 rules=3 frames=35 score=10")
""",
    )
    j2 = base / "upd2.json"
    r2 = run_expect_ok(
        [sys.executable, str(GUNC_PY), "--player", str(fake_pl), "--json-out", str(j2), "--repo-root", str(syn)],
        "guncelleme happy with player",
    )
    assert "legacy_player=1" in r2.stdout
    d2 = json.loads(j2.read_text(encoding="utf-8"))
    assert d2["legacy_player"] is True and d2["player_metrics"] == {"nodes": 1, "rules": 3, "frames": 35, "score": 10}

    # windows-gpu.yml $studio bağımsız düzen uyumluluğu.
    studio_dir = base / "studio"
    (studio_dir / "scripts").mkdir(parents=True)
    shutil.copy2(GUNC_PY, studio_dir / "scripts/studyo-guncelleme.py")
    shutil.copy2(ROOT / "scripts/studio_png.py", studio_dir / "scripts/studio_png.py")
    run_expect_ok(
        [sys.executable, str(studio_dir / "scripts/studyo-guncelleme.py"), "--player", str(fake_pl), "--repo-root", str(studio_dir)],
        "guncelleme standalone studio layout",
    )
    wf_text = (ROOT / ".github/workflows/windows-gpu.yml").read_text(encoding="utf-8")
    assert "scripts/studio_png.py" in wf_text, "windows-gpu.yml studio_png.py paketlemeli"

    # Hata geri alma: önceki JSON korunmalı.
    guard_bytes = b'{"update":"prev"}\n'
    j_guard = base / "upd_guard.json"
    j_guard.write_bytes(guard_bytes)
    for pl_mode in ("rc1", "empty", "bad_score", "bad_frames", "bad_rules"):
        run_expect_fail(
            [sys.executable, str(GUNC_PY), "--player", str(fake_pl), "--json-out", str(j_guard), "--repo-root", str(syn)],
            f"guncelleme player {pl_mode}",
            env={**os.environ, "FAKE_PL_MODE": pl_mode},
        )
        assert j_guard.read_bytes() == guard_bytes

    # CLI, yürütülebilir, aygıt, sembolik, FIFO ve korumalı dizin reddi.
    sym_pl = base / "sym_pl"
    sym_pl.symlink_to(fake_pl)
    fifo_pl = base / "fifo_pl"
    os.mkfifo(fifo_pl)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(j_guard)
    fifo_json = base / "fifo.json"
    os.mkfifo(fifo_json)
    dir_json = base / "dir_json"
    dir_json.mkdir()

    for cmd, label in [
        ([sys.executable, str(GUNC_PY), "--unknown"], "gunc unknown flag"),
        ([sys.executable, str(GUNC_PY), "--player", "", "--repo-root", str(syn)], "gunc empty player"),
        ([sys.executable, str(GUNC_PY), "--player", "   ", "--repo-root", str(syn)], "gunc blank player"),
        ([sys.executable, str(GUNC_PY), "--json-out", "", "--repo-root", str(syn)], "gunc empty json"),
        ([sys.executable, str(GUNC_PY), "--json-out", " ", "--repo-root", str(syn)], "gunc blank json"),
        ([sys.executable, str(GUNC_PY), "--player", str(sym_pl), "--repo-root", str(syn)], "gunc sym player"),
        ([sys.executable, str(GUNC_PY), "--player", str(fifo_pl), "--repo-root", str(syn)], "gunc fifo player"),
        ([sys.executable, str(GUNC_PY), "--player", str(non_exec), "--repo-root", str(syn)], "gunc non-exec player"),
        ([sys.executable, str(GUNC_PY), "--player", str(empty_exec), "--repo-root", str(syn)], "gunc empty exec"),
        ([sys.executable, str(GUNC_PY), "--player", "/dev/null", "--repo-root", str(syn)], "gunc /dev/null player"),
        ([sys.executable, str(GUNC_PY), "--player", str(base / "NUL"), "--repo-root", str(syn)], "gunc NUL player"),
        ([sys.executable, str(GUNC_PY), "--json-out", str(sym_json), "--repo-root", str(syn)], "gunc sym json"),
        ([sys.executable, str(GUNC_PY), "--json-out", str(fifo_json), "--repo-root", str(syn)], "gunc fifo json"),
        ([sys.executable, str(GUNC_PY), "--json-out", str(dir_json), "--repo-root", str(syn)], "gunc dir json"),
        ([sys.executable, str(GUNC_PY), "--json-out", "/dev/null", "--repo-root", str(syn)], "gunc /dev/null json"),
        ([sys.executable, str(GUNC_PY), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "gunc NUL json"),
        ([sys.executable, str(GUNC_PY), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "gunc protected docs"),
        ([sys.executable, str(GUNC_PY), "--player", str(fake_pl), "--json-out", str(fake_pl), "--repo-root", str(syn)], "gunc json collides player"),
    ]:
        run_expect_fail(cmd, label)


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        test_kare_olcum(tmp)
        test_olcek(tmp)
        test_guncelleme(tmp)
    print("FRAME_SCALE_UPDATE_OK")


if __name__ == "__main__":
    main()
