"""D7.14: gorev.py, tools/editor_art.py ve studyo-zorder-hizala.py regresyonu."""
import importlib.util
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
from unittest import mock
import zlib

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
GOREV_PY = REPO / "scripts" / "gorev.py"
EDITOR_ART_PY = REPO / "tools" / "editor_art.py"
ZORDER_PY = REPO / "scripts" / "studyo-zorder-hizala.py"

REQUIRED_SKILLS = sorted(
    "architecture c23 conduct documentation editor implement memory "
    "performance review testing ui-design verify vulkan".split()
)
EXPECTED_SPECS = {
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


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    mod = importlib.util.module_from_spec(spec)
    with mock.patch.object(sys, "path", [str(path.parent), *sys.path]):
        spec.loader.exec_module(mod)
    return mod


def write_exec(path: Path, text: str) -> None:
    path.write_text(text, encoding="utf-8")
    path.chmod(0o755)


def _png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def make_valid_png(w: int, h: int, rgba: tuple[int, int, int, int] = (40, 180, 90, 255)) -> bytes:
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    row = b"\x00" + bytes(rgba) * w
    raw = row * h
    return b"\x89PNG\r\n\x1a\n" + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", zlib.compress(raw)) + _png_chunk(b"IEND", b"")


def make_valid_jpeg() -> bytes:
    return b"\xff\xd8\xff\xe0\x00\x10JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00" + (b"\x00" * 32) + b"\xff\xd9"


def verify_png(path: Path, exp_w: int, exp_h: int) -> bytes:
    data = path.read_bytes()
    assert data.startswith(b"\x89PNG\r\n\x1a\n")
    pos = 8
    idats: list[bytes] = []
    ihdr = None
    iend = False
    while pos + 12 <= len(data):
        (ln,) = struct.unpack_from(">I", data, pos)
        ct = data[pos + 4 : pos + 8]
        pl = data[pos + 8 : pos + 8 + ln]
        (crc_got,) = struct.unpack_from(">I", data, pos + 8 + ln)
        assert crc_got == (zlib.crc32(ct + pl) & 0xFFFFFFFF)
        if ct == b"IHDR":
            ihdr = struct.unpack(">IIBBBBB", pl)
        elif ct == b"IDAT":
            idats.append(pl)
        elif ct == b"IEND":
            assert ln == 0
            pos += 12 + ln
            iend = True
            break
        pos += 12 + ln
    assert ihdr is not None and iend and pos == len(data) and idats
    assert ihdr[0] == exp_w and ihdr[1] == exp_h
    assert zlib.decompress(b"".join(idats))
    return data


def run_expect_fail(
    cmd: list[str],
    label: str,
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    expect_substr: str | None = None,
) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, env=env, cwd=cwd, text=True, capture_output=True, timeout=20, check=False)
    if res.returncode == 0:
        raise AssertionError(f"{label} beklenmedik biçimde başarılı oldu.\nstdout={res.stdout}\nstderr={res.stderr}")
    if expect_substr and expect_substr not in (res.stdout + res.stderr):
        raise AssertionError(f"{label} beklenen iletiyi ({expect_substr!r}) içermiyor:\n{res.stdout}{res.stderr}")
    return res


def run_expect_ok(
    cmd: list[str],
    label: str,
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    expect_substr: str | None = None,
) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, env=env, cwd=cwd, text=True, capture_output=True, timeout=30, check=False)
    if res.returncode != 0:
        raise AssertionError(f"{label} başarısız oldu (kod {res.returncode}):\nstdout={res.stdout}\nstderr={res.stderr}")
    if expect_substr and expect_substr not in (res.stdout + res.stderr):
        raise AssertionError(f"{label} beklenen iletiyi ({expect_substr!r}) içermiyor:\n{res.stdout}{res.stderr}")
    return res


def build_gorev_repo(root: Path) -> None:
    for d in (
        "docs",
        "include/mathot",
        "src/core",
        "src/editor",
        "src/renderer/vulkan",
        "apps/studio",
        "apps/player",
        "examples",
        "tests",
        "scripts",
        ".agents/skills",
    ):
        (root / d).mkdir(parents=True)
    (root / "AGENTS.md").write_text("# Kurallar\n", encoding="utf-8")
    (root / "docs/DURUM.md").write_text("# Durum\n\n## Sıradaki iş\nBeklemede — sınama\n", encoding="utf-8")
    (root / "docs/KABUL_KRITERLERI.md").write_text("# Kabul\n", encoding="utf-8")
    (root / "docs/AJAN_ORKESTRASYONU.md").write_text("# Orkestrasyon\n", encoding="utf-8")
    (root / "CMakeLists.txt").write_text(
        "add_library(mathot_studio_runtime OBJECT apps/studio/theme.c)\n"
        "add_executable(mathot_player apps/player/player.c)\n"
        "target_link_libraries(mathot_player PRIVATE mathot_studio_runtime)\n",
        encoding="utf-8",
    )
    (root / "include/mathot/mathot.h").write_text("#pragma once\n", encoding="utf-8")
    (root / "include/mathot/editor_scene.h").write_text("#pragma once\n", encoding="utf-8")
    (root / "src/core/a.c").write_text('#include "mathot/mathot.h"\nint a(void){return 0;}\n', encoding="utf-8")
    (root / "src/editor/scene.c").write_text('#include "mathot/editor_scene.h"\nint s(void){return 0;}\n', encoding="utf-8")
    (root / "src/editor/tools.c").write_text("int t(void){return 0;}\n", encoding="utf-8")
    (root / "src/renderer/vulkan/present.c").write_text("int p(void){return 0;}\n", encoding="utf-8")
    (root / "examples/clear.c").write_text("int main(void){return 0;}\n", encoding="utf-8")
    (root / "apps/player/player.c").write_text("int main(void){return 0;}\n", encoding="utf-8")
    (root / "apps/studio/theme.c").write_text("int th(void){return 0;}\n", encoding="utf-8")
    (root / "apps/studio/workspace.c").write_text("int w(void){return 0;}\n", encoding="utf-8")
    (root / "apps/studio/frame_metrics.c").write_text("int f(void){return 0;}\n", encoding="utf-8")
    for tf in (
        "tests/kalite_kontrol.py",
        "tests/editor_scene.c",
        "tests/editor_tools.c",
        "tests/editor_scale.c",
        "scripts/tuketici-kontrol.py",
        "scripts/belge-kontrol.py",
        "scripts/kalite-kontrol.py",
        "scripts/studyo-zorder-hizala.py",
    ):
        (root / tf).write_text("# stub\n", encoding="utf-8")
    for key in REQUIRED_SKILLS:
        sd = root / ".agents/skills" / f"mathot-{key}"
        sd.mkdir()
        (sd / "SKILL.md").write_text(
            f"---\nname: mathot-{key}\ndescription: {key} becerisi\n---\n\nKabul: ok.\n",
            encoding="utf-8",
        )
    env = {
        **os.environ,
        "GIT_AUTHOR_NAME": "Test",
        "GIT_AUTHOR_EMAIL": "t@example.invalid",
        "GIT_COMMITTER_NAME": "Test",
        "GIT_COMMITTER_EMAIL": "t@example.invalid",
    }
    subprocess.run(["git", "init", "-q"], cwd=root, env=env, check=True)
    subprocess.run(["git", "add", "."], cwd=root, env=env, check=True)
    subprocess.run(["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "init"], cwd=root, env=env, check=True)


def test_gorev(tmp: Path) -> None:
    run_expect_ok([sys.executable, str(REPO / "tests/gorev.py")], "real tests/gorev.py")

    base = tmp / "gorev"
    base.mkdir()
    syn = base / "repo"
    build_gorev_repo(syn)
    sym_root = base / "sym_repo"
    sym_root.symlink_to(syn)

    run_expect_ok(
        [sys.executable, str(GOREV_PY), "sahne", "seçimi", "--root", str(syn)],
        "gorev valid query",
        expect_substr="mathot-editor/SKILL.md",
    )
    run_expect_ok(
        [sys.executable, str(GOREV_PY), "--grafik", "mathot_player", "--root", str(syn)],
        "gorev valid graph",
        expect_substr='"mathot_player" -> "mathot_studio_runtime"',
    )

    for cmd, label in [
        ([sys.executable, str(GOREV_PY), "--unknown"], "gorev unknown"),
        ([sys.executable, str(GOREV_PY), "--root", str(syn)], "gorev no args"),
        ([sys.executable, str(GOREV_PY), "", "--root", str(syn)], "gorev empty query"),
        ([sys.executable, str(GOREV_PY), "   ", "--root", str(syn)], "gorev blank query"),
        ([sys.executable, str(GOREV_PY), "sahne", "--grafik", "mathot_player", "--root", str(syn)], "gorev query+grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", "", "--root", str(syn)], "gorev empty grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", "   ", "--root", str(syn)], "gorev blank grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", 'a"b', "--root", str(syn)], "gorev quote grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", "a\nb", "--root", str(syn)], "gorev newline grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", r"a\b", "--root", str(syn)], "gorev bslash grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", "/dev/null", "--root", str(syn)], "gorev /dev grafik"),
        ([sys.executable, str(GOREV_PY), "--grafik", "olmayan_hedef", "--root", str(syn)], "gorev missing grafik"),
        ([sys.executable, str(GOREV_PY), "sahne", "--root", ""], "gorev empty root"),
        ([sys.executable, str(GOREV_PY), "sahne", "--root", "   "], "gorev blank root"),
        ([sys.executable, str(GOREV_PY), "sahne", "--root", str(sym_root)], "gorev symlink root"),
        ([sys.executable, str(GOREV_PY), "sahne", "--root", "/dev"], "gorev /dev root"),
    ]:
        run_expect_fail(cmd, label)

    def mutate(name: str, fn, args: list[str] | None = None, env: dict[str, str] | None = None) -> None:
        copy = base / f"case_{name}"
        shutil.copytree(syn, copy)
        fn(copy)
        run_expect_fail(
            [sys.executable, str(GOREV_PY), *(args or ["sahne"]), "--root", str(copy)],
            f"gorev {name}",
            env=env,
        )

    mutate("no_durum", lambda r: (r / "docs/DURUM.md").unlink())
    mutate("sym_durum", lambda r: ((r / "docs/DURUM.md").unlink(), (r / "docs/DURUM.md").symlink_to(syn / "docs/DURUM.md")))
    mutate("fifo_durum", lambda r: ((r / "docs/DURUM.md").unlink(), os.mkfifo(r / "docs/DURUM.md")))
    mutate("dup_durum", lambda r: (r / "docs/DURUM.md").write_text("## Sıradaki iş\na\n## Sıradaki iş\nb\n", encoding="utf-8"))
    mutate("sym_src_sub", lambda r: (r / "src/sub").symlink_to(base), args=["--grafik", "mathot_player"])
    mutate("fifo_src", lambda r: os.mkfifo(r / "src/core/pipe"), args=["--grafik", "mathot_player"])
    mutate("nul_c", lambda r: (r / "src/core/a.c").write_bytes(b"int x;\x00"), args=["--grafik", "mathot_player"])
    mutate("utf8_c", lambda r: (r / "src/core/a.c").write_bytes(b"\xff\xfe"), args=["--grafik", "mathot_player"])
    mutate("missing_skill", lambda r: (r / ".agents/skills/mathot-editor/SKILL.md").unlink())
    mutate(
        "sym_skill",
        lambda r: (
            (r / ".agents/skills/mathot-editor/SKILL.md").unlink(),
            (r / ".agents/skills/mathot-editor/SKILL.md").symlink_to(syn / ".agents/skills/mathot-editor/SKILL.md"),
        ),
    )
    run_expect_fail(
        [sys.executable, str(GOREV_PY), "sahne", "--root", str(syn)],
        "gorev missing git",
        env={**os.environ, "PATH": str(base / "empty_path")},
    )


class _FakeGradient:
    def __init__(self, *args):
        pass

    def add_color_stop_rgb(self, *args):
        pass

    def add_color_stop_rgba(self, *args):
        pass


class _FakeExtents:
    x_advance = 10.0


class _FakeContext:
    def __init__(self, surface):
        self.surface = surface

    def text_extents(self, _ch):
        return _FakeExtents()

    def __getattr__(self, _name):
        return lambda *args, **kwargs: None


class _FakeSurface:
    def __init__(self, _fmt, w, h, *, mod):
        self.w = w
        self.h = h
        self.mod = mod

    def status(self):
        return self.mod.fail_status

    def write_to_png(self, path_str: str):
        self.mod.write_count += 1
        name = Path(path_str).stem
        if self.mod.fail_on_name == name:
            raise RuntimeError(f"injected write failure on {name}")
        if self.mod.corrupt_name == name:
            Path(path_str).write_bytes(b"not-a-valid-png")
            return
        if self.mod.bad_dim_name == name:
            Path(path_str).write_bytes(make_valid_png(self.w + 1, self.h))
            return
        if name in self.mod.custom_bytes:
            Path(path_str).write_bytes(self.mod.custom_bytes[name])
            return
        Path(path_str).write_bytes(make_valid_png(self.w, self.h, (self.mod.write_count % 250, 120, 200, 255)))


class _FakeCairoModule:
    FORMAT_ARGB32 = 0
    LINE_JOIN_ROUND = 1
    LINE_CAP_ROUND = 1

    def __init__(
        self,
        *,
        fail_on_name=None,
        corrupt_name=None,
        bad_dim_name=None,
        fail_status=0,
        custom_bytes: dict[str, bytes] | None = None,
    ):
        self.fail_on_name = fail_on_name
        self.corrupt_name = corrupt_name
        self.bad_dim_name = bad_dim_name
        self.fail_status = fail_status
        self.custom_bytes = custom_bytes or {}
        self.write_count = 0

    def ImageSurface(self, fmt, w, h):
        return _FakeSurface(fmt, w, h, mod=self)

    def Context(self, surface):
        return _FakeContext(surface)

    def LinearGradient(self, *args):
        return _FakeGradient(*args)

    def RadialGradient(self, *args):
        return _FakeGradient(*args)


def test_editor_art(tmp: Path) -> None:
    base = tmp / "art"
    base.mkdir()
    art_mod = load_module("mathot_editor_art_test_mod", EDITOR_ART_PY)

    out_ok = base / "out_ok"
    out_ok.mkdir()
    (out_ok / "mathot_sdk2d.h").write_bytes(b"/* keep */\n")
    (out_ok / "OFL.txt").write_bytes(b"OFL\n")
    for name in EXPECTED_SPECS:
        (out_ok / f"{name}.png").write_bytes(b"OLD_" + name.encode("ascii"))

    fsync_calls: list[int] = []
    real_fsync = os.fsync

    def tracking_fsync(fd: int) -> None:
        fsync_calls.append(fd)
        real_fsync(fd)

    os.fsync = tracking_fsync
    try:
        written = art_mod.generate_editor_art(out_ok, cairo_module=_FakeCairoModule())
    finally:
        os.fsync = real_fsync
    assert len(written) == 9
    assert len(fsync_calls) >= 10, f"9 dosya + üst dizin fsync bekleniyordu: {len(fsync_calls)}"
    assert (out_ok / "mathot_sdk2d.h").read_bytes() == b"/* keep */\n"
    assert (out_ok / "OFL.txt").read_bytes() == b"OFL\n"
    assert not list(out_ok.glob(".editor-art-stage-*"))
    for name, (w, h) in EXPECTED_SPECS.items():
        verify_png(out_ok / f"{name}.png", w, h)

    # Gerçek pycairo varsa determinizm ve tüm 9 PNG doğrulaması (yalnız geçici klasör).
    try:
        import cairo  # noqa: F401
        has_cairo = True
    except ImportError:
        has_cairo = False
    if has_cairo:
        r1 = base / "real_1"
        r2 = base / "real_2"
        run_expect_ok([sys.executable, str(EDITOR_ART_PY), str(r1)], "editor_art real 1")
        run_expect_ok([sys.executable, str(EDITOR_ART_PY), "--output-dir", str(r2)], "editor_art real 2")
        for name, (w, h) in EXPECTED_SPECS.items():
            b1 = verify_png(r1 / f"{name}.png", w, h)
            b2 = verify_png(r2 / f"{name}.png", w, h)
            assert b1 == b2, f"Gerçek cairo çıktısı deterministik değil: {name}"

    # CLI negatif senaryolar.
    sym_dir = base / "sym_out"
    sym_dir.symlink_to(out_ok)
    reg_file = base / "reg_file"
    reg_file.write_bytes(b"file")
    for cmd, label in [
        ([sys.executable, str(EDITOR_ART_PY), "--unknown"], "art unknown flag"),
        ([sys.executable, str(EDITOR_ART_PY), str(base / "a"), "--output-dir", str(base / "b")], "art conflict args"),
        ([sys.executable, str(EDITOR_ART_PY), ""], "art empty path"),
        ([sys.executable, str(EDITOR_ART_PY), "   "], "art blank path"),
        ([sys.executable, str(EDITOR_ART_PY), str(base / "bad\n")], "art newline path"),
        ([sys.executable, str(EDITOR_ART_PY), str(base / "NUL")], "art NUL"),
        ([sys.executable, str(EDITOR_ART_PY), str(base / "CON")], "art CON"),
        ([sys.executable, str(EDITOR_ART_PY), "/dev"], "art /dev"),
        ([sys.executable, str(EDITOR_ART_PY), "/dev/null"], "art /dev/null"),
        ([sys.executable, str(EDITOR_ART_PY), "/proc"], "art /proc"),
        ([sys.executable, str(EDITOR_ART_PY), "/sys"], "art /sys"),
        ([sys.executable, str(EDITOR_ART_PY), str(sym_dir)], "art symlink dir"),
        ([sys.executable, str(EDITOR_ART_PY), str(reg_file)], "art file dir"),
        ([sys.executable, str(EDITOR_ART_PY), str(sym_dir / "nested")], "art symlink parent"),
    ]:
        run_expect_fail(cmd, label)

    # Hedef ikon PNG'si sembolik/dizin/FIFO ise önceden reddet.
    for kind in ("live_sym", "dangling_sym", "subdir", "fifo"):
        d = base / f"bad_dst_{kind}"
        d.mkdir()
        target = d / "icons.png"
        if kind == "live_sym":
            target.symlink_to(reg_file)
        elif kind == "dangling_sym":
            target.symlink_to(d / "missing.png")
        elif kind == "subdir":
            target.mkdir()
        else:
            os.mkfifo(target)
        try:
            art_mod.generate_editor_art(d, cairo_module=_FakeCairoModule())
            raise AssertionError(f"bad_dst_{kind} reddedilmeliydi")
        except ValueError:
            pass

    # Üretim ortası hata, bozuk PNG, yanlış boyut, cairo status!=0 -> sentinel korunur.
    def make_sentinel_dir(tag: str) -> tuple[Path, dict[str, bytes]]:
        d = base / tag
        d.mkdir()
        sentinels = {}
        for name in EXPECTED_SPECS:
            raw = f"SENTINEL_{name}".encode("ascii")
            (d / f"{name}.png").write_bytes(raw)
            sentinels[name] = raw
        return d, sentinels

    for tag, fake_kw in [
        ("mid_fail", {"fail_on_name": "player"}),
        ("corrupt_png", {"corrupt_name": "icons"}),
        ("bad_dim", {"bad_dim_name": "icons"}),
        ("bad_status", {"fail_status": 2}),
    ]:
        d, sent = make_sentinel_dir(tag)
        try:
            art_mod.generate_editor_art(d, cairo_module=_FakeCairoModule(**fake_kw))
            raise AssertionError(f"{tag} hata vermeliydi")
        except (ValueError, RuntimeError):
            pass
        for name, raw in sent.items():
            assert (d / f"{name}.png").read_bytes() == raw, f"{tag} sonrası {name}.png bozuldu"
        assert not list(d.glob(".editor-art-stage-*"))

    # CRC doğru olsa da bozuk IDAT akışı, bölünmüş IDAT, IEND sonrası veri, geçersiz filtre ve indeksli PNG reddedilir.
    icons_w, icons_h = EXPECTED_SPECS["icons"]
    icons_ihdr = struct.pack(">IIBBBBB", icons_w, icons_h, 8, 6, 0, 0, 0)
    icons_raw = (b"\x00" + bytes((40, 180, 90, 255)) * icons_w) * icons_h
    icons_stream = zlib.compress(icons_raw, 1)
    bad_icons_cases = {
        "extra_stream": (
            b"\x89PNG\r\n\x1a\n"
            + _png_chunk(b"IHDR", icons_ihdr)
            + _png_chunk(b"IDAT", icons_stream + b"x")
            + _png_chunk(b"IEND", b"")
        ),
        "split_idat": (
            b"\x89PNG\r\n\x1a\n"
            + _png_chunk(b"IHDR", icons_ihdr)
            + _png_chunk(b"IDAT", icons_stream[:12])
            + _png_chunk(b"tEXt", b"k\x00v")
            + _png_chunk(b"IDAT", icons_stream[12:])
            + _png_chunk(b"IEND", b"")
        ),
        "trailing_iend": make_valid_png(icons_w, icons_h) + b"x",
        "bad_filter": (
            b"\x89PNG\r\n\x1a\n"
            + _png_chunk(b"IHDR", icons_ihdr)
            + _png_chunk(b"IDAT", zlib.compress(b"\x05" + icons_raw[1:], 1))
            + _png_chunk(b"IEND", b"")
        ),
        "indexed_png": (
            b"\x89PNG\r\n\x1a\n"
            + _png_chunk(b"IHDR", struct.pack(">IIBBBBB", icons_w, icons_h, 8, 3, 0, 0, 0))
            + _png_chunk(b"PLTE", bytes((10, 20, 30, 40, 50, 60)))
            + _png_chunk(b"IDAT", zlib.compress((b"\x00" + b"\x00" * icons_w) * icons_h, 1))
            + _png_chunk(b"IEND", b"")
        ),
    }
    for tag, bad_bytes in bad_icons_cases.items():
        d, sent = make_sentinel_dir(f"bad_icons_{tag}")
        try:
            art_mod.generate_editor_art(d, cairo_module=_FakeCairoModule(custom_bytes={"icons": bad_bytes}))
            raise AssertionError(f"bad_icons_{tag} hata vermeliydi")
        except ValueError as exc:
            assert "PNG" in str(exc), f"bad_icons_{tag} beklenmeyen hata: {exc}"
        for name, raw in sent.items():
            assert (d / f"{name}.png").read_bytes() == raw, f"bad_icons_{tag} sonrası {name}.png bozuldu"
        assert not list(d.glob(".editor-art-stage-*"))

    # Commit ortasında 5. dosyada hata -> ilk 4 dosya yedekten geri alınır.
    d_rb, sent_rb = make_sentinel_dir("commit_rollback")
    orig_replace = art_mod._replace_atomic
    calls = {"n": 0}

    def failing_replace(src: Path, dst: Path) -> None:
        calls["n"] += 1
        if calls["n"] == 5:
            raise OSError("disk full simulated")
        orig_replace(src, dst)

    art_mod._replace_atomic = failing_replace
    try:
        try:
            art_mod.generate_editor_art(d_rb, cairo_module=_FakeCairoModule())
            raise AssertionError("commit_rollback hata vermeliydi")
        except OSError:
            pass
    finally:
        art_mod._replace_atomic = orig_replace
    for name, raw in sent_rb.items():
        assert (d_rb / f"{name}.png").read_bytes() == raw, f"Geri alma {name}.png dosyasını korumadı"

    # cairo modülü yokken temiz hata.
    d_nc = base / "no_cairo"
    prev_cairo = sys.modules.get("cairo", False)
    sys.modules["cairo"] = None
    try:
        try:
            art_mod.generate_editor_art(d_nc)
            raise AssertionError("cairo yokken hata bekleniyordu")
        except ValueError as exc:
            assert "cairo" in str(exc)
    finally:
        if prev_cairo is False:
            sys.modules.pop("cairo", None)
        else:
            sys.modules["cairo"] = prev_cairo
    assert not d_nc.exists()


def test_zorder(tmp: Path) -> None:
    base = tmp / "zorder"
    base.mkdir()
    syn = base / "repo"
    img_dir = syn / "tests" / "fixtures" / "images"
    img_dir.mkdir(parents=True)
    for prot in ("src", "docs/ui", "assets/editor"):
        (syn / prot).mkdir(parents=True, exist_ok=True)
    (img_dir / "red.png").write_bytes(make_valid_png(8, 8, (255, 0, 0, 255)))
    (img_dir / "green.png").write_bytes(make_valid_png(8, 8, (0, 200, 0, 255)))
    (img_dir / "blue.jpg").write_bytes(make_valid_jpeg())

    stub_bin = base / "stub_bin"
    stub_bin.mkdir()
    png_1360 = make_valid_png(1360, 824, (10, 20, 30, 255))
    png_960 = make_valid_png(960, 660, (40, 50, 60, 255))
    png_bad_size = make_valid_png(800, 600, (10, 20, 30, 255))
    png_corrupt = png_960[:-1] + bytes([png_960[-1] ^ 0xFF])
    stream_960 = zlib.compress((b"\x00" + bytes((40, 50, 60, 255)) * 960) * 660)
    png_trailing_zlib = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", struct.pack(">IIBBBBB", 960, 660, 8, 6, 0, 0, 0))
        + _png_chunk(b"IDAT", stream_960 + b"x")
        + _png_chunk(b"IEND", b"")
    )
    png_parity = make_valid_png(16, 16, (0, 200, 0, 255))

    write_exec(
        stub_bin / "mathot-editor",
        r"""#!/usr/bin/env python3
import os, sys
from pathlib import Path

mode = os.environ.get("FAKE_ZORDER_MODE", "ok")
args = sys.argv[1:]
flag = args[0]

def emit(w, h, data):
    Path(args[5]).write_bytes(data)

if flag == "--test-zorder-align":
    sel_dir = Path(args[1]) / "scenes"
    sel_dir.mkdir(parents=True, exist_ok=True)
    (sel_dir / "main.mtscene.selection").write_text("INIT_NORMAL\n", encoding="utf-8")
    if len(args) >= 6:
        Path(args[5]).write_bytes(Path(os.environ["PNG_1360"]).read_bytes())
    print("ZORDER_ALIGN_OK compact=0 size=1360x824 marquee=1 shift_marquee=1 shift_click=1 group_gizmo=1 snap=1 parent_child=1 undo_redo=1 cancel_play=1 align_6=1 zorder_ui=1 min_splitters=1 clipped=0 overlap=0 order=2,3,4,5,1,6 shot=" + ("1" if len(args) >= 6 else "0"))
    sys.exit(0)
if flag == "--test-zorder-align-compact":
    if mode == "compact_exit_fail":
        sys.exit(1)
    sel_dir = Path(args[1]) / "scenes"
    sel_dir.mkdir(parents=True, exist_ok=True)
    (sel_dir / "main.mtscene.selection").write_text("INIT_COMPACT\n", encoding="utf-8")
    clipped = "1" if mode == "compact_clipped" else "0"
    order_str = "2,,1" if mode == "compact_bad_order" else "2,3,4,5,1,6"
    if len(args) >= 6:
        src_key = (
            "PNG_BAD_SIZE" if mode == "compact_wrong_size"
            else ("PNG_CORRUPT" if mode == "compact_corrupt"
                  else ("PNG_TRAILING_ZLIB" if mode == "compact_trailing_zlib" else "PNG_960"))
        )
        Path(args[5]).write_bytes(Path(os.environ[src_key]).read_bytes())
    print(f"ZORDER_ALIGN_OK compact=1 size=960x660 marquee=1 shift_marquee=1 shift_click=1 group_gizmo=1 snap=1 parent_child=1 undo_redo=1 cancel_play=1 align_6=1 zorder_ui=1 min_splitters=1 clipped={clipped} overlap=0 order={order_str} shot=" + ("1" if len(args) >= 6 else "0"))
    sys.exit(0)
if flag == "--test-zorder-align-reopen":
    proj_file = Path(args[1])
    sel = proj_file.parent / "scenes" / "main.mtscene.selection"
    if not sel.exists():
        print("ZORDER_ALIGN_REOPEN_OK primary=2 group=-")
        sys.exit(0)
    txt = sel.read_text(encoding="utf-8", errors="replace").splitlines()
    if txt == ["INIT_NORMAL"]:
        print("ZORDER_ALIGN_REOPEN_OK primary=1 group=1,2,3")
    elif txt == ["INIT_COMPACT"]:
        print("ZORDER_ALIGN_REOPEN_OK primary=3 group=-")
    elif txt and txt[0] == "mathot-selection-v1":
        if txt[1:3] == ["3", "3"]:
            print("ZORDER_ALIGN_REOPEN_OK primary=3 group=1,2,3")
        elif txt[1:3] == ["0", "0"]:
            print("ZORDER_ALIGN_REOPEN_OK primary=0 group=-")
        elif txt[1:3] == ["99", "5"]:
            print("ZORDER_ALIGN_REOPEN_OK primary=3 group=3,1")
        else:
            print("ZORDER_ALIGN_REOPEN_OK primary=2 group=-")
    else:
        print("ZORDER_ALIGN_REOPEN_OK primary=2 group=-")
    sys.exit(0)
if flag == "--pack-pak":
    pak = Path(args[2])
    if mode == "pak_leak_selection":
        pak.write_bytes(b"MPAK\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00main.mtscene main.mtscene.selection")
    elif mode == "pak_bad_magic":
        pak.write_bytes(b"BADMAG\x01\x00\x00\x00\x00\x00\x00\x00main.mtscene")
    else:
        pak.write_bytes(b"MPAK\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00main.mtscene")
    sys.exit(0)
if flag == "--test-zorder-align-parity":
    order = int(args[4])
    top = "green" if order == 0 else "red"
    print(f"ZORDER_PARITY_SAVED order={order} top={top}")
    sys.exit(0)
sys.exit(1)
""",
    )
    write_exec(
        stub_bin / "mathot-player",
        r"""#!/usr/bin/env python3
import os, sys
from pathlib import Path
if os.environ.get("FAKE_ZORDER_MODE") == "player_fail":
    sys.exit(1)
Path(sys.argv[-1]).write_bytes(Path(os.environ["PNG_PARITY"]).read_bytes())
sys.exit(0)
""",
    )
    write_exec(
        stub_bin / "magick",
        r"""#!/usr/bin/env python3
import os, struct, sys
from pathlib import Path

args = sys.argv[1:]
mode = os.environ.get("FAKE_ZORDER_MODE", "ok")
if Path(sys.argv[0]).name == "identify" or (args and args[0] == "identify"):
    raw = Path(args[-1]).read_bytes()
    w, h = struct.unpack(">II", raw[16:24])
    print(f"{w} {h}")
    sys.exit(0)
if len(args) == 2 and args[1].startswith("PNG24:"):
    out = Path(args[1].removeprefix("PNG24:"))
    out.write_bytes(Path(os.environ["PNG_PARITY"]).read_bytes())
    sys.exit(0)
if "-format" in args:
    p = Path(args[0])
    if mode == "magick_nan" and "parity_" in p.name:
        print("srgba(NaN,0,0,1)")
        sys.exit(0)
    if "parity_0" in p.name:
        print("srgba(255,0,0,1)" if mode == "wrong_color" else "srgba(0,200,0,1)")
    else:
        print("srgba(255,0,0,1)")
    sys.exit(0)
sys.exit(1)
""",
    )
    data_dir = base / "pngs"
    data_dir.mkdir()
    for fname, blob in [
        ("1360.png", png_1360),
        ("960.png", png_960),
        ("bad_size.png", png_bad_size),
        ("corrupt.png", png_corrupt),
        ("trailing_zlib.png", png_trailing_zlib),
        ("parity.png", png_parity),
    ]:
        (data_dir / fname).write_bytes(blob)

    env_base = {
        **os.environ,
        "PATH": f"{stub_bin}:{os.environ.get('PATH', '')}",
        "PNG_1360": str(data_dir / "1360.png"),
        "PNG_960": str(data_dir / "960.png"),
        "PNG_BAD_SIZE": str(data_dir / "bad_size.png"),
        "PNG_CORRUPT": str(data_dir / "corrupt.png"),
        "PNG_TRAILING_ZLIB": str(data_dir / "trailing_zlib.png"),
        "PNG_PARITY": str(data_dir / "parity.png"),
        "FAKE_ZORDER_MODE": "ok",
    }
    ed = stub_bin / "mathot-editor"
    pl = stub_bin / "mathot-player"

    # Pozitif: --shots-dir olmadan ve ile (ilgisiz keep_me.png korunmalı).
    run_expect_ok(
        [sys.executable, str(ZORDER_PY), str(ed), str(pl), "--repo-root", str(syn)],
        "zorder ok no shots",
        env=env_base,
        expect_substr="ZORDER_ALIGN_ALL_OK shots_count=0 player_parity=1",
    )
    if sys.platform.startswith("linux"):
        legacy_bin = base / "imagemagick6"
        legacy_bin.mkdir()
        (legacy_bin / "python3").symlink_to(sys.executable)
        for tool in ("convert", "identify"):
            shutil.copy2(stub_bin / "magick", legacy_bin / tool)
        run_expect_ok(
            [sys.executable, str(ZORDER_PY), str(ed), str(pl), "--repo-root", str(syn)],
            "zorder ImageMagick 6",
            env={**env_base, "PATH": str(legacy_bin)},
            expect_substr="ZORDER_ALIGN_ALL_OK shots_count=0 player_parity=1",
        )
    shots = base / "shots_ok"
    shots.mkdir()
    (shots / "keep_me.png").write_bytes(b"KEEP_ME")
    (shots / "align-zorder-1360x824.png").write_bytes(b"OLD1")
    (shots / "align-zorder-960x660.png").write_bytes(b"OLD2")
    run_expect_ok(
        [sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(shots), "--repo-root", str(syn)],
        "zorder ok with shots",
        env=env_base,
        expect_substr="ZORDER_ALIGN_ALL_OK shots_count=2 player_parity=1",
    )
    assert (shots / "keep_me.png").read_bytes() == b"KEEP_ME"
    assert verify_png(shots / "align-zorder-1360x824.png", 1360, 824) == png_1360
    assert verify_png(shots / "align-zorder-960x660.png", 960, 660) == png_960

    # Hata ve geri alma: mevcut görüntüler korunur, yeni dizin oluşturulmaz.
    rb_shots = base / "shots_rb"
    rb_shots.mkdir()
    (rb_shots / "keep_me.png").write_bytes(b"KEEP_RB")
    (rb_shots / "align-zorder-1360x824.png").write_bytes(b"SENT1")
    (rb_shots / "align-zorder-960x660.png").write_bytes(b"SENT2")
    for mode in (
        "compact_exit_fail",
        "compact_clipped",
        "compact_bad_order",
        "compact_wrong_size",
        "compact_corrupt",
        "compact_trailing_zlib",
        "pak_leak_selection",
        "pak_bad_magic",
        "player_fail",
        "magick_nan",
        "wrong_color",
    ):
        run_expect_fail(
            [sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(rb_shots), "--repo-root", str(syn)],
            f"zorder rollback {mode}",
            env={**env_base, "FAKE_ZORDER_MODE": mode},
        )
        assert (rb_shots / "keep_me.png").read_bytes() == b"KEEP_RB"
        assert (rb_shots / "align-zorder-1360x824.png").read_bytes() == b"SENT1"
        assert (rb_shots / "align-zorder-960x660.png").read_bytes() == b"SENT2"

    uncreated = base / "never_created"
    run_expect_fail(
        [sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(uncreated), "--repo-root", str(syn)],
        "zorder fail leaves no dir",
        env={**env_base, "FAKE_ZORDER_MODE": "player_fail"},
    )
    assert not uncreated.exists()

    # CLI, yürütülebilir, korumalı dizin, sembolik/FIFO ve eksik magick reddi.
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(ed)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"echo hi")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_shots = base / "sym_shots"
    sym_shots.symlink_to(shots)
    file_shots = base / "file_shots"
    file_shots.write_bytes(b"file")
    sym_png_dir = base / "sym_png_dir"
    sym_png_dir.mkdir()
    (sym_png_dir / "align-zorder-1360x824.png").symlink_to(file_shots)
    fifo_png_dir = base / "fifo_png_dir"
    fifo_png_dir.mkdir()
    os.mkfifo(fifo_png_dir / "align-zorder-1360x824.png")

    for cmd, label, env_override in [
        ([sys.executable, str(ZORDER_PY)], "zorder missing args", env_base),
        ([sys.executable, str(ZORDER_PY), "--unknown", str(ed), str(pl)], "zorder unknown flag", env_base),
        ([sys.executable, str(ZORDER_PY), "", str(pl), "--repo-root", str(syn)], "zorder empty editor", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), "   ", "--repo-root", str(syn)], "zorder blank player", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(ed), "--repo-root", str(syn)], "zorder same binary", env_base),
        ([sys.executable, str(ZORDER_PY), str(sym_ed), str(pl), "--repo-root", str(syn)], "zorder sym editor", env_base),
        ([sys.executable, str(ZORDER_PY), str(non_exec), str(pl), "--repo-root", str(syn)], "zorder non-exec editor", env_base),
        ([sys.executable, str(ZORDER_PY), str(empty_exec), str(pl), "--repo-root", str(syn)], "zorder empty exec", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", "", "--repo-root", str(syn)], "zorder empty shots", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", "/dev", "--repo-root", str(syn)], "zorder /dev shots", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(base / "NUL"), "--repo-root", str(syn)], "zorder NUL shots", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(syn / "src"), "--repo-root", str(syn)], "zorder protected src", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(syn / "docs/ui"), "--repo-root", str(syn)], "zorder protected docs/ui", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(syn / "tests/fixtures"), "--repo-root", str(syn)], "zorder protected fixtures", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(syn / "assets/editor"), "--repo-root", str(syn)], "zorder protected assets/editor", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(sym_shots), "--repo-root", str(syn)], "zorder sym shots dir", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(file_shots), "--repo-root", str(syn)], "zorder file shots dir", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(sym_png_dir), "--repo-root", str(syn)], "zorder sym shot png", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--shots-dir", str(fifo_png_dir), "--repo-root", str(syn)], "zorder fifo shot png", env_base),
        ([sys.executable, str(ZORDER_PY), str(ed), str(pl), "--repo-root", str(syn)], "zorder missing magick", {**env_base, "PATH": str(base / "empty_path")}),
    ]:
        run_expect_fail(cmd, label, env=env_override)

    # Bozuk / sembolik / FIFO fixture reddi.
    stream_8 = zlib.compress((b"\x00" + bytes((255, 0, 0, 255)) * 8) * 8)
    bad_red_trailing = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", struct.pack(">IIBBBBB", 8, 8, 8, 6, 0, 0, 0))
        + _png_chunk(b"IDAT", stream_8 + b"x")
        + _png_chunk(b"IEND", b"")
    )
    for tag, fn in [
        ("bad_red_png", lambda r: (r / "tests/fixtures/images/red.png").write_bytes(b"BAD")),
        ("bad_red_trailing_zlib", lambda r: (r / "tests/fixtures/images/red.png").write_bytes(bad_red_trailing)),
        ("sym_red_png", lambda r: ((r / "tests/fixtures/images/red.png").unlink(), (r / "tests/fixtures/images/red.png").symlink_to(file_shots))),
        ("fifo_red_png", lambda r: ((r / "tests/fixtures/images/red.png").unlink(), os.mkfifo(r / "tests/fixtures/images/red.png"))),
        ("bad_blue_jpg", lambda r: (r / "tests/fixtures/images/blue.jpg").write_bytes(b"NOT_JPEG")),
    ]:
        bad_repo = base / f"repo_{tag}"
        shutil.copytree(syn, bad_repo)
        fn(bad_repo)
        run_expect_fail(
            [sys.executable, str(ZORDER_PY), str(ed), str(pl), "--repo-root", str(bad_repo)],
            f"zorder {tag}",
            env=env_base,
        )


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        test_gorev(tmp)
        test_editor_art(tmp)
        test_zorder(tmp)
    print("TASK_ART_ZORDER_OK")


if __name__ == "__main__":
    main()
