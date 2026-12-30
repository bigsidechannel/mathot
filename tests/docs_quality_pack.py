"""D7.13: belge-kontrol.py, kalite-kontrol.py ve tools/pack.py regresyonu."""
import importlib.util
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import zlib

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
PACK_PY = REPO / "tools" / "pack.py"
BELGE_PY = REPO / "scripts" / "belge-kontrol.py"
KALITE_PY = REPO / "scripts" / "kalite-kontrol.py"
STUDIO_PNG_PY = REPO / "scripts" / "studio_png.py"

REQUIRED_SKILLS = sorted(
    "architecture c23 conduct documentation editor implement memory "
    "performance review testing ui-design verify vulkan".split()
)
HEADER_ONLY_PNG = (
    b"\x89PNG\r\n\x1a\n"
    + struct.pack(">I", 13)
    + b"IHDR"
    + struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0)
    + b"\x00\x00\x00\x00"
)


def _png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def _make_png(width: int, height: int, rgb: tuple[int, int, int] = (16, 32, 48)) -> bytes:
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    raw = (b"\x00" + bytes(rgb) * width) * height
    return (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(raw, 1))
        + _png_chunk(b"IEND", b"")
    )


VALID_PNG_1360 = _make_png(1360, 824)
VALID_PNG_960 = _make_png(960, 660)
DIFF_PNG_960 = _make_png(960, 660, (200, 40, 40))
GIT_ENV = {
    "GIT_AUTHOR_NAME": "Test",
    "GIT_AUTHOR_EMAIL": "t@example.invalid",
    "GIT_COMMITTER_NAME": "Test",
    "GIT_COMMITTER_EMAIL": "t@example.invalid",
}


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    assert spec is not None and spec.loader is not None
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def write_exec(path: Path, text: str) -> None:
    path.write_text(text, encoding="utf-8")
    path.chmod(0o755)


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    result: dict[str, bytes] = {}
    for item in sorted(root.rglob("*")):
        rel = item.relative_to(root).as_posix()
        st = os.lstat(item)
        if stat.S_ISLNK(st.st_mode):
            result[f"SYM:{rel}"] = os.readlink(item).encode("utf-8", errors="surrogateescape")
        elif stat.S_ISREG(st.st_mode):
            result[f"FILE:{rel}"] = item.read_bytes()
        elif stat.S_ISDIR(st.st_mode):
            result[f"DIR:{rel}"] = b""
        else:
            result[f"SPEC:{rel}"] = str(stat.S_IFMT(st.st_mode)).encode("ascii")
    return result


def run_expect_fail(
    cmd: list[str],
    label: str,
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    expect_substr: str | None = None,
    forbid_substr: str | None = None,
) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(
        cmd,
        env=env,
        cwd=cwd,
        text=True,
        capture_output=True,
        timeout=15,
        check=False,
    )
    if res.returncode == 0:
        raise AssertionError(f"{label} beklenmedik biçimde başarılı oldu.\nstdout={res.stdout}\nstderr={res.stderr}")
    combined = res.stdout + res.stderr
    if expect_substr and expect_substr not in combined:
        raise AssertionError(f"{label} beklenen iletiyi ({expect_substr!r}) içermiyor:\n{combined}")
    if forbid_substr and forbid_substr in combined:
        raise AssertionError(f"{label} yasak iletiyi ({forbid_substr!r}) içeriyor:\n{combined}")
    return res


def run_expect_ok(
    cmd: list[str],
    label: str,
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    expect_substr: str | None = None,
) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(
        cmd,
        env=env,
        cwd=cwd,
        text=True,
        capture_output=True,
        timeout=15,
        check=False,
    )
    if res.returncode != 0:
        raise AssertionError(f"{label} başarısız oldu (kod {res.returncode}):\nstdout={res.stdout}\nstderr={res.stderr}")
    if expect_substr and expect_substr not in (res.stdout + res.stderr):
        raise AssertionError(f"{label} beklenen iletiyi ({expect_substr!r}) içermiyor:\n{res.stdout}\n{res.stderr}")
    return res


def parse_pak(data: bytes) -> list[tuple[bytes, bytes]]:
    assert data[:8] == b"MTHPAK\0\x01", f"Geçersiz sihirli başlık: {data[:8]!r}"
    assert len(data) >= 12
    (count,) = struct.unpack_from("<I", data, 8)
    pos = 12
    items: list[tuple[bytes, bytes]] = []
    prev: bytes | None = None
    for _ in range(count):
        nlen, dlen = struct.unpack_from("<II", data, pos)
        pos += 8
        assert nlen > 0
        name = data[pos : pos + nlen]
        assert data[pos + nlen] == 0
        assert b"\0" not in name
        if prev is not None:
            assert prev < name, f"Sırasız kayıt: {prev!r} >= {name!r}"
        prev = name
        pos += nlen + 1
        payload = data[pos : pos + dlen]
        assert len(payload) == dlen
        pos += dlen
        items.append((name, payload))
    assert pos == len(data), "Paket sonunda fazladan veri var."
    return items


def test_pack(tmp: Path) -> None:
    base = tmp / "pack"
    base.mkdir()
    src = base / "src"
    src.mkdir()
    (src / "b.txt").write_bytes(b"beta")
    (src / ".hidden").write_bytes(b"hid")
    (src / "empty").write_bytes(b"")
    (src / "sub").mkdir()
    (src / "sub" / "ç.txt").write_bytes(b"utf8-data")
    out_dir = base / "out"
    out_dir.mkdir()
    sentinel = out_dir / "existing.pak"
    sentinel.write_bytes(b"SENTINEL_PAK")
    other_file = base / "outside.txt"
    other_file.write_bytes(b"OUTSIDE")

    # Boş klasör -> 12 baytlık geçerli boş v1 paket.
    empty_dir = base / "empty_src"
    empty_dir.mkdir()
    empty_pak = out_dir / "empty.pak"
    run_expect_ok([sys.executable, str(PACK_PY), str(empty_dir), str(empty_pak)], "pack empty dir")
    assert empty_pak.read_bytes() == b"MTHPAK\0\x01\0\0\0\0"

    # Determinizm ve ikili düzen doğrulaması.
    pak_a = out_dir / "a.pak"
    pak_b = out_dir / "b.pak"
    run_expect_ok([sys.executable, str(PACK_PY), str(src), str(pak_a)], "pack a")
    run_expect_ok([sys.executable, str(PACK_PY), str(src), str(pak_b)], "pack b")
    data_a = pak_a.read_bytes()
    assert data_a == pak_b.read_bytes()
    parsed = parse_pak(data_a)
    assert parsed == [
        (b".hidden", b"hid"),
        (b"b.txt", b"beta"),
        (b"empty", b""),
        ("sub/ç.txt".encode("utf-8"), b"utf8-data"),
    ], parsed

    # CLI / yol / aygıt / sembolik bağlantı reddi.
    sym_root = base / "sym_root"
    sym_root.symlink_to(src)
    live_sym_out = out_dir / "live.pak"
    live_sym_out.symlink_to(sentinel)
    dangling_sym_out = out_dir / "dangling.pak"
    dangling_sym_out.symlink_to(out_dir / "nonexistent.pak")
    sym_parent = base / "sym_out"
    sym_parent.symlink_to(out_dir)
    regular_parent = base / "reg_parent"
    regular_parent.write_bytes(b"not-a-dir")

    bad_cases = [
        ([sys.executable, str(PACK_PY)], "pack missing args"),
        ([sys.executable, str(PACK_PY), "--unknown", str(src), str(out_dir / "u.pak")], "pack unknown flag"),
        ([sys.executable, str(PACK_PY), "", str(out_dir / "e1.pak")], "pack empty root"),
        ([sys.executable, str(PACK_PY), "   ", str(out_dir / "e2.pak")], "pack blank root"),
        ([sys.executable, str(PACK_PY), str(src), ""], "pack empty output"),
        ([sys.executable, str(PACK_PY), str(src), "   "], "pack blank output"),
        ([sys.executable, str(PACK_PY), str(src), str(out_dir / "bad\n.pak")], "pack newline output"),
        ([sys.executable, str(PACK_PY), str(src), str(out_dir / "NUL.pak")], "pack windows NUL.pak"),
        ([sys.executable, str(PACK_PY), str(src), str(out_dir / "CON")], "pack windows CON"),
        ([sys.executable, str(PACK_PY), str(src), "/dev/null"], "pack /dev/null"),
        ([sys.executable, str(PACK_PY), str(src), "/proc/self/mem"], "pack /proc"),
        ([sys.executable, str(PACK_PY), "/sys", str(out_dir / "sys.pak")], "pack /sys root"),
        ([sys.executable, str(PACK_PY), str(base / "missing"), str(out_dir / "m.pak")], "pack missing root"),
        ([sys.executable, str(PACK_PY), str(other_file), str(out_dir / "f.pak")], "pack file root"),
        ([sys.executable, str(PACK_PY), str(sym_root), str(out_dir / "sr.pak")], "pack symlink root"),
        ([sys.executable, str(PACK_PY), str(src), str(out_dir) + "/"], "pack trailing slash output"),
        ([sys.executable, str(PACK_PY), str(src), str(sentinel)], "pack existing output"),
        ([sys.executable, str(PACK_PY), str(src), str(live_sym_out)], "pack live symlink output"),
        ([sys.executable, str(PACK_PY), str(src), str(dangling_sym_out)], "pack dangling symlink output"),
        ([sys.executable, str(PACK_PY), str(src), str(sym_parent / "p.pak")], "pack symlink parent"),
        ([sys.executable, str(PACK_PY), str(src), str(base / "no_parent" / "p.pak")], "pack missing parent"),
        ([sys.executable, str(PACK_PY), str(src), str(regular_parent / "p.pak")], "pack file parent"),
        ([sys.executable, str(PACK_PY), str(src), str(src)], "pack output == root"),
        ([sys.executable, str(PACK_PY), str(src), str(src / "inside.pak")], "pack output inside root"),
        ([sys.executable, str(PACK_PY), str(src), str(base)], "pack root inside output"),
    ]
    before_out = snapshot(out_dir)
    for cmd, label in bad_cases:
        run_expect_fail(cmd, label)
    assert snapshot(out_dir) == before_out, "Başarısız çağrı out_dir içeriğini değiştirdi."
    assert sentinel.read_bytes() == b"SENTINEL_PAK"
    assert not list(out_dir.glob(".pak-stage-*"))

    # Kaynak ağacında sembolik dosya, sembolik dizin, FIFO, geçersiz karakter ve geçersiz UTF-8.
    def make_bad_tree(name: str):
        d = base / name
        d.mkdir()
        (d / "ok.txt").write_bytes(b"ok")
        return d

    d_sym_file = make_bad_tree("bad_sym_file")
    (d_sym_file / "link.txt").symlink_to(other_file)
    run_expect_fail([sys.executable, str(PACK_PY), str(d_sym_file), str(out_dir / "bsf.pak")], "pack symlink file")

    d_sym_dir = make_bad_tree("bad_sym_dir")
    (d_sym_dir / "ldir").symlink_to(empty_dir)
    run_expect_fail([sys.executable, str(PACK_PY), str(d_sym_dir), str(out_dir / "bsd.pak")], "pack symlink dir")

    d_fifo = make_bad_tree("bad_fifo")
    os.mkfifo(d_fifo / "pipe")
    run_expect_fail([sys.executable, str(PACK_PY), str(d_fifo), str(out_dir / "bfifo.pak")], "pack fifo")

    for tag, fname in [("colon", "a:b.txt"), ("bslash", "a\\b.txt"), ("ctrl", "a\x01b.txt"), ("del", "a\x7fb.txt")]:
        d_ch = make_bad_tree(f"bad_{tag}")
        (d_ch / fname).write_bytes(b"x")
        run_expect_fail([sys.executable, str(PACK_PY), str(d_ch), str(out_dir / f"b_{tag}.pak")], f"pack {tag} name")

    d_utf8 = make_bad_tree("bad_utf8")
    raw_bad = os.path.join(os.fsencode(d_utf8), b"\xff.bin")
    with open(raw_bad, "wb") as fp:
        fp.write(b"x")
    run_expect_fail([sys.executable, str(PACK_PY), str(d_utf8), str(out_dir / "butf8.pak")], "pack invalid utf8")

    # Modül içi: fsync doğrulaması ve akış ortası geri alma (LIMIT taşması).
    pack_mod = load_module("mathot_pack_test_mod", PACK_PY)
    fsync_calls: list[int] = []
    real_fsync = os.fsync

    def tracking_fsync(fd: int) -> None:
        fsync_calls.append(fd)
        real_fsync(fd)

    os.fsync = tracking_fsync
    try:
        fsync_out = out_dir / "fsync.pak"
        pack_mod.pack(src, fsync_out)
        assert fsync_out.read_bytes() == data_a
        assert len(fsync_calls) >= 2, f"Hem dosya hem üst dizin fsync bekleniyordu: {fsync_calls}"
    finally:
        os.fsync = real_fsync

    # Akış ortasında boyut/sınır hatası: hedef oluşturulmaz ve geçici sahne temizlenir.
    mid_out = out_dir / "mid_fail.pak"
    orig_limit = pack_mod.LIMIT
    pack_mod.LIMIT = 40
    try:
        try:
            pack_mod.pack(src, mid_out)
            raise AssertionError("LIMIT=40 iken pack() hata vermeliydi.")
        except ValueError:
            pass
    finally:
        pack_mod.LIMIT = orig_limit
    assert not os.path.lexists(mid_out)
    assert not list(out_dir.glob(".pak-stage-*"))
    assert sentinel.read_bytes() == b"SENTINEL_PAK"


def build_synthetic_repo(root: Path, *, with_git: bool = False) -> None:
    (root / "docs" / "ui").mkdir(parents=True)
    (root / "examples" / "consumer").mkdir(parents=True)
    (root / "apps" / "studio").mkdir(parents=True)
    (root / "apps" / "player").mkdir(parents=True)
    (root / "include" / "mathot").mkdir(parents=True)
    (root / "src" / "core").mkdir(parents=True)
    (root / "scripts").mkdir(parents=True)
    (root / "komutlar").mkdir(parents=True)
    (root / ".agents" / "skills").mkdir(parents=True)

    (root / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (root / "CHANGELOG.md").write_text(
        "# Değişiklikler\n\n## Yayımlanmamış\n- Not\n\n## 1.43.0 — 2026-12-27\n- İlk\n",
        encoding="utf-8",
    )
    (root / "examples" / "consumer" / "CMakeLists.txt").write_text(
        "set(required_version 1.43.0)\n",
        encoding="utf-8",
    )
    (root / "README.md").write_text(
        "# Örnek\n\nBakınız [Durum](docs/DURUM.md) ve [Başlık](docs/REHBER.md#gerçek-başlık).\n"
        "Eski çapa [Uyum](docs/REHBER.md#uyum) ve iş [#96](https://github.com/bigsidechannel/mathot/issues/96).\n",
        encoding="utf-8",
    )
    (root / "AGENTS.md").write_text("# Çalışma kuralları\n\nYerel kurallar burada.\n", encoding="utf-8")
    (root / "komutlar" / "ornek.txt").write_text("Yalnız göreli yollar docs/DURUM.md kullanılır.\n", encoding="utf-8")
    (root / "docs" / "REHBER.md").write_text(
        "# Rehber\n\n## Gerçek Başlık\n\nMetin.\n\n<a id=\"uyum\"></a>\n### Alt başlık\n",
        encoding="utf-8",
    )
    (root / "docs" / "DURUM.md").write_text(
        "# Durum\n\n## Sıradaki iş\n"
        "[#96 İlk kullanıcı](https://github.com/bigsidechannel/mathot/issues/96)\n",
        encoding="utf-8",
    )
    (root / "docs" / "ui" / "align-zorder-1360x824.png").write_bytes(VALID_PNG_1360)
    (root / "docs" / "ui" / "align-zorder-960x660.png").write_bytes(VALID_PNG_960)

    map_lines = ["# Modül haritası\n"]
    for key in REQUIRED_SKILLS:
        sdir = root / ".agents" / "skills" / f"mathot-{key}"
        sdir.mkdir()
        (sdir / "SKILL.md").write_text(
            f"---\nname: mathot-{key}\ndescription: {key} rehberi\n---\n\n"
            "Bakınız [Rehber](../../../docs/REHBER.md#gerçek-başlık).\n",
            encoding="utf-8",
        )
        map_lines.append(f"- .agents/skills/mathot-{key}/SKILL.md\n")
    (root / "docs" / "MODUL_HARITASI.md").write_text("".join(map_lines), encoding="utf-8")

    (root / "CMakeLists.txt").write_text(
        "add_library(mathot_studio_runtime OBJECT apps/studio/theme.c)\n"
        "add_executable(mathot_player apps/player/player.c)\n"
        "target_link_libraries(mathot_player PRIVATE mathot_studio_runtime)\n",
        encoding="utf-8",
    )
    (root / "src" / "core" / "README.md").write_text("# Core\n", encoding="utf-8")
    (root / "src" / "core" / "a.c").write_text('#include "mathot/a.h"\nint a(void){return 0;}\n', encoding="utf-8")
    (root / "include" / "mathot" / "a.h").write_text("#pragma once\nint a(void);\n", encoding="utf-8")
    (root / "examples" / "studio" / "theme.c").write_text("int theme_c = 0x112233;\n", encoding="utf-8")
    (root / "examples" / "studio" / "view.c").write_text("int view_ok = 0;\n", encoding="utf-8")

    shutil.copy2(BELGE_PY, root / "scripts" / "belge-kontrol.py")
    shutil.copy2(KALITE_PY, root / "scripts" / "kalite-kontrol.py")
    shutil.copy2(STUDIO_PNG_PY, root / "scripts" / "studio_png.py")
    (root / "scripts" / "studyo-zorder-hizala.py").write_text(
        "import argparse, struct, zlib\nfrom pathlib import Path\n"
        "def chunk(k, p): return struct.pack('>I', len(p)) + k + p + struct.pack('>I', zlib.crc32(k + p) & 0xFFFFFFFF)\n"
        "def png(w, h):\n"
        "    raw = (b'\\x00' + bytes((16, 32, 48)) * w) * h\n"
        "    return b'\\x89PNG\\r\\n\\x1a\\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 1)) + chunk(b'IEND', b'')\n"
        "p = argparse.ArgumentParser()\n"
        "p.add_argument('editor'); p.add_argument('player'); p.add_argument('--shots-dir', required=True)\n"
        "a = p.parse_args()\n"
        "d = Path(a.shots_dir)\n"
        "(d / 'align-zorder-1360x824.png').write_bytes(png(1360, 824))\n"
        "(d / 'align-zorder-960x660.png').write_bytes(png(960, 660))\n",
        encoding="utf-8",
    )
    if with_git:
        env = {**os.environ, **GIT_ENV}
        subprocess.run(["git", "init", "-q"], cwd=root, env=env, check=True)
        subprocess.run(["git", "add", "."], cwd=root, env=env, check=True)
        subprocess.run(
            ["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "init"],
            cwd=root,
            env=env,
            check=True,
        )


def test_belge_kontrol(tmp: Path) -> None:
    base = tmp / "belge"
    base.mkdir()
    outside_md = base / "outside.md"
    outside_md.write_text("# Dışarı\n", encoding="utf-8")
    syn = base / "repo"
    build_synthetic_repo(syn)

    # Geçerli sentetik depo ve sürüm etiketi.
    run_expect_ok(
        [sys.executable, str(BELGE_PY), "--root", str(syn)],
        "belge valid",
        expect_substr="Belge bağlantıları ve sürüm kaydı geçerli: 1.43.0",
    )
    run_expect_ok(
        [sys.executable, str(BELGE_PY), "v1.43.0", "--root", str(syn)],
        "belge valid tag",
    )

    # Geçersiz CLI ve kök dizin.
    sym_root = base / "sym_repo"
    sym_root.symlink_to(syn)
    for cmd, label in [
        ([sys.executable, str(BELGE_PY), "--unknown"], "belge unknown flag"),
        ([sys.executable, str(BELGE_PY), "--root", ""], "belge empty root"),
        ([sys.executable, str(BELGE_PY), "--root", "   "], "belge blank root"),
        ([sys.executable, str(BELGE_PY), "--root", str(sym_root)], "belge symlink root"),
        ([sys.executable, str(BELGE_PY), "--root", "/dev"], "belge /dev root"),
        ([sys.executable, str(BELGE_PY), "", "--root", str(syn)], "belge empty tag"),
        ([sys.executable, str(BELGE_PY), "   ", "--root", str(syn)], "belge blank tag"),
        ([sys.executable, str(BELGE_PY), "1.43.0", "--root", str(syn)], "belge tag without v"),
        ([sys.executable, str(BELGE_PY), "v1.42.0", "--root", str(syn)], "belge wrong tag"),
    ]:
        run_expect_fail(cmd, label)

    def mutate(name: str, fn, expect: str | None = None) -> None:
        copy = base / f"case_{name}"
        shutil.copytree(syn, copy)
        fn(copy)
        run_expect_fail([sys.executable, str(BELGE_PY), "--root", str(copy)], f"belge {name}", expect_substr=expect)

    mutate("bad_ver", lambda r: (r / "VERSION").write_text("1.43.0\nextra\n", encoding="utf-8"), "Geçersiz VERSION")
    mutate("empty_ver", lambda r: (r / "VERSION").write_text("", encoding="utf-8"), "VERSION boş")
    mutate("sym_ver", lambda r: ((r / "VERSION").unlink(), (r / "VERSION").symlink_to(syn / "VERSION")), "sembolik")
    mutate("fifo_ver", lambda r: ((r / "VERSION").unlink(), os.mkfifo(r / "VERSION")), "normal dosya")
    mutate(
        "dup_changelog",
        lambda r: (r / "CHANGELOG.md").write_text(
            "## 1.43.0 — a\n## 1.43.0 — b\n", encoding="utf-8"
        ),
        "yinelenen sürüm",
    )
    mutate(
        "mismatch_changelog",
        lambda r: (r / "CHANGELOG.md").write_text("## 1.42.0 — old\n", encoding="utf-8"),
        "uyuşmuyor",
    )
    mutate(
        "consumer_mismatch",
        lambda r: (r / "examples/consumer/CMakeLists.txt").write_text("set(required_version 1.42.0)\n", encoding="utf-8"),
        "required_version",
    )
    mutate("sym_md", lambda r: (r / "docs/link.md").symlink_to(outside_md), "sembolik")
    mutate("sym_subdir", lambda r: (r / "docs/sub").symlink_to(base), "sembolik")
    mutate("fifo_md", lambda r: os.mkfifo(r / "docs/pipe.md"), "normal olmayan")
    mutate("nul_md", lambda r: (r / "docs/REHBER.md").write_bytes(b"# A\x00B"), "NUL")
    mutate("utf8_md", lambda r: (r / "docs/REHBER.md").write_bytes(b"# \xff\xfe"), "UTF-8")
    mutate(
        "issue_mismatch",
        lambda r: (r / "README.md").write_text("[#10](https://github.com/bigsidechannel/mathot/issues/11)\n", encoding="utf-8"),
        "#10 bağlantısı #11",
    )
    for tag, body in [
        ("empty_link", "[x]()"),
        ("http_link", "[x](http://example.com)"),
        ("file_link", "[x](file:///etc/passwd)"),
        ("js_link", "[x](javascript:void(0))"),
        ("bslash_link", r"[x](docs\DURUM.md)"),
        ("escape_link", "[x](../outside.md)"),
        ("dir_link", "[x](docs)"),
        ("empty_anchor", "[x](#)"),
        ("empty_target_anchor", "[x](docs/REHBER.md#)"),
        ("missing_anchor", "[x](docs/REHBER.md#olmayan-baslik)"),
    ]:
        mutate(tag, lambda r, b=body: (r / "README.md").write_text(b + "\n", encoding="utf-8"))

    mutate(
        "link_to_symlink",
        lambda r: (
            (r / "docs/ext.bin").symlink_to(outside_md),
            (r / "README.md").write_text("[x](docs/ext.bin)\n", encoding="utf-8"),
        ),
    )
    mutate("no_next_section", lambda r: (r / "docs/DURUM.md").write_text("# Durum\n", encoding="utf-8"), "DURUM.md")
    mutate(
        "dup_next_section",
        lambda r: (r / "docs/DURUM.md").write_text("## Sıradaki iş\nBeklemede — a\n## Sıradaki iş\nBeklemede — b\n", encoding="utf-8"),
        "DURUM.md",
    )
    mutate(
        "bare_waiting",
        lambda r: (r / "docs/DURUM.md").write_text("## Sıradaki iş\nBeklemede —   \n", encoding="utf-8"),
        "DURUM.md",
    )

    # --canli sınamaları (sahte gh ile).
    stub_dir = base / "stub_bin"
    stub_dir.mkdir()
    write_exec(
        stub_dir / "gh",
        r"""#!/usr/bin/env python3
import json, os, sys
mode = os.environ.get("FAKE_GH_MODE", "ok")
num = sys.argv[-1].rsplit("/", 1)[-1]
if mode == "fail":
    sys.stderr.write("api fail\n")
    sys.exit(1)
if mode == "bad_json":
    print("[]")
    sys.exit(0)
if num == "96":
    obj = {"number": 96, "state": "open", "body": "## Önkoşul #95.\n"}
    if mode == "closed": obj["state"] = "closed"
    if mode == "pr": obj["pull_request"] = {}
    print(json.dumps(obj))
    sys.exit(0)
if num == "95":
    obj = {"number": 95, "state": "closed", "state_reason": "completed", "body": ""}
    if mode == "dep_open": obj["state"] = "open"; obj["state_reason"] = None
    if mode == "dep_not_planned": obj["state_reason"] = "not_planned"
    print(json.dumps(obj))
    sys.exit(0)
sys.exit(1)
""",
    )
    base_env = {**os.environ, "PATH": f"{stub_dir}:{os.environ.get('PATH', '')}"}
    run_expect_ok(
        [sys.executable, str(BELGE_PY), "--canli", "--root", str(syn)],
        "belge live ok",
        env={**base_env, "FAKE_GH_MODE": "ok"},
        expect_substr="#96 açık.",
    )
    for mode in ("fail", "bad_json", "closed", "pr", "dep_open", "dep_not_planned"):
        run_expect_fail(
            [sys.executable, str(BELGE_PY), "--canli", "--root", str(syn)],
            f"belge live {mode}",
            env={**base_env, "FAKE_GH_MODE": mode},
        )
    run_expect_fail(
        [sys.executable, str(BELGE_PY), "--canli", "--root", str(syn)],
        "belge live missing gh",
        env={**os.environ, "PATH": str(base / "empty_path")},
        expect_substr="gh bulunamadı",
    )


def test_kalite_kontrol(tmp: Path) -> None:
    base = tmp / "kalite"
    base.mkdir()
    syn = base / "repo"
    build_synthetic_repo(syn, with_git=True)

    stub_build = base / "stub_build"
    stub_build.mkdir()
    write_exec(stub_build / "mathot-editor", "#!/bin/sh\nexit 0\n")
    write_exec(stub_build / "mathot-player", "#!/bin/sh\nexit 0\n")

    # Geçerli sentetik depo: normal, --durum ve --gorsel.
    run_expect_ok(
        [sys.executable, str(KALITE_PY), "--root", str(syn)],
        "kalite valid",
        expect_substr="Beceri, bağımlılık ve panel rengi kontrolleri geçti.",
    )
    run_expect_ok(
        [sys.executable, str(syn / "scripts" / "kalite-kontrol.py"), "--root", str(syn)],
        "kalite copied script valid",
        expect_substr="Beceri, bağımlılık ve panel rengi kontrolleri geçti.",
    )
    run_expect_ok(
        [sys.executable, str(KALITE_PY), "--durum", "--root", str(syn)],
        "kalite durum",
        expect_substr="#96",
    )
    run_expect_ok(
        [sys.executable, str(KALITE_PY), "--gorsel", str(stub_build), "--root", str(syn)],
        "kalite gorsel ok",
        expect_substr="align-zorder-960x660.png referansla aynı",
    )

    sym_root = base / "sym_repo"
    sym_root.symlink_to(syn)
    sym_build = base / "sym_build"
    sym_build.symlink_to(stub_build)
    for cmd, label in [
        ([sys.executable, str(KALITE_PY), "--unknown"], "kalite unknown flag"),
        ([sys.executable, str(KALITE_PY), "--durum", "--gorsel", str(stub_build), "--root", str(syn)], "kalite durum+gorsel"),
        ([sys.executable, str(KALITE_PY), "--root", ""], "kalite empty root"),
        ([sys.executable, str(KALITE_PY), "--root", "   "], "kalite blank root"),
        ([sys.executable, str(KALITE_PY), "--root", str(sym_root)], "kalite sym root"),
        ([sys.executable, str(KALITE_PY), "--root", "/dev"], "kalite /dev root"),
        ([sys.executable, str(KALITE_PY), "--gorsel", "", "--root", str(syn)], "kalite empty gorsel"),
        ([sys.executable, str(KALITE_PY), "--gorsel", str(sym_build), "--root", str(syn)], "kalite sym gorsel"),
    ]:
        run_expect_fail(cmd, label)

    def mutate(name: str, fn, *, extra_args: list[str] | None = None, expect: str | None = None, forbid: str | None = None) -> None:
        copy = base / f"case_{name}"
        shutil.copytree(syn, copy)
        fn(copy)
        run_expect_fail(
            [sys.executable, str(KALITE_PY), *(extra_args or []), "--root", str(copy)],
            f"kalite {name}",
            expect_substr=expect,
            forbid_substr=forbid,
        )

    mutate(
        "sym_skill_dir",
        lambda r: (
            shutil.rmtree(r / ".agents/skills/mathot-editor"),
            (r / ".agents/skills/mathot-editor").symlink_to(syn / ".agents/skills/mathot-editor"),
        ),
        expect="depodan bağımsız",
    )
    mutate(
        "sym_skill_file",
        lambda r: (
            (r / ".agents/skills/mathot-editor/SKILL.md").unlink(),
            (r / ".agents/skills/mathot-editor/SKILL.md").symlink_to(syn / ".agents/skills/mathot-editor/SKILL.md"),
        ),
        expect="depodan bağımsız",
    )
    mutate(
        "missing_skill",
        lambda r: shutil.rmtree(r / ".agents/skills/mathot-editor"),
        expect="Eksik beceri mathot-editor",
    )
    mutate(
        "bad_frontmatter",
        lambda r: (r / ".agents/skills/mathot-editor/SKILL.md").write_text("---\nname: wrong\ndescription: x\n---\n", encoding="utf-8"),
        expect="başlık veya dizin adı hatalı",
    )
    mutate(
        "unmapped_skill",
        lambda r: (r / "docs/MODUL_HARITASI.md").write_text("# Boş\n", encoding="utf-8"),
        expect="haritada yok",
    )
    mutate(
        "skill_bad_anchor",
        lambda r: (r / ".agents/skills/mathot-editor/SKILL.md").write_text(
            "---\nname: mathot-editor\ndescription: ok\n---\n[X](../../../docs/REHBER.md#yok)\n",
            encoding="utf-8",
        ),
        expect="geçersiz kaynak",
    )
    for tag, leaked in [
        ("home_unix", "/home/alice/x"),
        ("tilde", "~/proj"),
        ("win_bslash", r"C:\Users\alice\x"),
        ("win_slash", "C:/Users/alice/x"),
        ("codex_skill", ".codex/skills/x"),
    ]:
        mutate(
            f"personal_{tag}",
            lambda r, txt=leaked: (r / "komutlar/ornek.txt").write_text(txt + "\n", encoding="utf-8"),
            expect="kişisel yola bağlı",
        )
    mutate(
        "bad_include",
        lambda r: (r / "src/core/a.c").write_text('#include <SDL3/SDL.h>\n', encoding="utf-8"),
        expect="yasak doğrudan bağımlılık",
    )
    mutate(
        "panel_color",
        lambda r: (r / "apps/studio/view.c").write_text("int c = 0xABCDEF;\n", encoding="utf-8"),
        expect="theme.c",
    )
    mutate(
        "target_missing_player",
        lambda r: (r / "CMakeLists.txt").write_text("add_library(mathot_studio_runtime OBJECT apps/studio/theme.c)\n", encoding="utf-8"),
        expect="mathot_player hedefi eksik",
    )
    mutate(
        "target_bad_source",
        lambda r: (r / "CMakeLists.txt").write_text(
            "add_library(mathot_studio_runtime OBJECT apps/studio/panels.c)\n"
            "add_executable(mathot_player apps/player/player.c)\n"
            "target_link_libraries(mathot_player PRIVATE mathot_studio_runtime)\n",
            encoding="utf-8",
        ),
        expect="beklenmeyen kaynak",
    )
    mutate("missing_mod_readme", lambda r: (r / "src/core/README.md").unlink(), expect="modül rehberi yok")
    mutate("src_fifo", lambda r: os.mkfifo(r / "src/core/pipe"), expect="normal dosya değil")
    mutate(
        "durum_missing_section",
        lambda r: (r / "docs/DURUM.md").write_text("# Durum\n", encoding="utf-8"),
        extra_args=["--durum"],
        expect="Sıradaki iş",
        forbid="IndexError",
    )

    # --gorsel negatif senaryolar.
    non_exec_build = base / "non_exec_build"
    non_exec_build.mkdir()
    (non_exec_build / "mathot-editor").write_text("x", encoding="utf-8")
    (non_exec_build / "mathot-player").write_text("x", encoding="utf-8")
    sym_exe_build = base / "sym_exe_build"
    sym_exe_build.mkdir()
    (sym_exe_build / "mathot-editor").symlink_to(stub_build / "mathot-editor")
    (sym_exe_build / "mathot-player").write_bytes(b"x")
    (sym_exe_build / "mathot-player").chmod(0o755)
    run_expect_fail([sys.executable, str(KALITE_PY), "--gorsel", str(non_exec_build), "--root", str(syn)], "kalite non-exec gorsel")
    run_expect_fail([sys.executable, str(KALITE_PY), "--gorsel", str(sym_exe_build), "--root", str(syn)], "kalite sym-exe gorsel")
    mutate(
        "bad_ref_png",
        lambda r: (r / "docs/ui/align-zorder-1360x824.png").write_bytes(b"not-a-png-at-all-01234567890"),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG",
    )
    mutate(
        "diff_png",
        lambda r: (r / "docs/ui/align-zorder-960x660.png").write_bytes(DIFF_PNG_960),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG verisi değişti",
    )
    raw_960 = (b"\x00" + bytes((16, 32, 48)) * 960) * 660
    stream_960 = zlib.compress(raw_960, 1)
    ihdr_960 = struct.pack(">IIBBBBB", 960, 660, 8, 2, 0, 0, 0)
    extra_stream_960 = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr_960)
        + _png_chunk(b"IDAT", stream_960 + b"x")
        + _png_chunk(b"IEND", b"")
    )
    split_idat_960 = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr_960)
        + _png_chunk(b"IDAT", stream_960[:16])
        + _png_chunk(b"tEXt", b"Comment\x00gap")
        + _png_chunk(b"IDAT", stream_960[16:])
        + _png_chunk(b"IEND", b"")
    )
    mutate(
        "header_only_ref_png",
        lambda r: (r / "docs/ui/align-zorder-960x660.png").write_bytes(HEADER_ONLY_PNG),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG",
    )
    mutate(
        "trailing_ref_png",
        lambda r: (r / "docs/ui/align-zorder-960x660.png").write_bytes(VALID_PNG_960 + b"DIFF"),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG",
    )
    mutate(
        "extra_stream_ref_png",
        lambda r: (r / "docs/ui/align-zorder-960x660.png").write_bytes(extra_stream_960),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG",
    )
    mutate(
        "split_idat_ref_png",
        lambda r: (r / "docs/ui/align-zorder-960x660.png").write_bytes(split_idat_960),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG",
    )
    mutate(
        "wrong_size_ref_png",
        lambda r: (r / "docs/ui/align-zorder-960x660.png").write_bytes(_make_png(16, 16)),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG boyutu",
    )
    mutate(
        "bad_actual_extra_stream",
        lambda r: (r / "scripts" / "studyo-zorder-hizala.py").write_text(
            "import argparse, struct, zlib\nfrom pathlib import Path\n"
            "def chunk(k, p): return struct.pack('>I', len(p)) + k + p + struct.pack('>I', zlib.crc32(k + p) & 0xFFFFFFFF)\n"
            "def png(w, h, tail=b''):\n"
            "    raw = (b'\\x00' + bytes((16, 32, 48)) * w) * h\n"
            "    return b'\\x89PNG\\r\\n\\x1a\\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 1) + tail) + chunk(b'IEND', b'')\n"
            "p = argparse.ArgumentParser()\n"
            "p.add_argument('editor'); p.add_argument('player'); p.add_argument('--shots-dir', required=True)\n"
            "a = p.parse_args()\n"
            "d = Path(a.shots_dir)\n"
            "(d / 'align-zorder-1360x824.png').write_bytes(png(1360, 824))\n"
            "(d / 'align-zorder-960x660.png').write_bytes(png(960, 660, b'x'))\n",
            encoding="utf-8",
        ),
        extra_args=["--gorsel", str(stub_build)],
        expect="PNG",
    )


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        test_pack(tmp)
        test_belge_kontrol(tmp)
        test_kalite_kontrol(tmp)
    # Gerçek depo üzerinde birlik ve kalite kontrolleri.
    run_expect_ok([sys.executable, str(REPO / "tests" / "kalite_kontrol.py")], "real kalite_kontrol unit")
    run_expect_ok([sys.executable, str(KALITE_PY)], "real kalite-kontrol")
    print("DOCS_QUALITY_PACK_OK")


if __name__ == "__main__":
    main()
