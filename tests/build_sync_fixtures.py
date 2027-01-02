"""D7.12/D7.33: windows-gpu.sh, senkron-kontrol.sh ve test-verisi.sh regresyonu."""
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile
import zlib

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
SCRIPTS = REPO / "scripts"
if str(SCRIPTS) not in sys.path:
    sys.path.insert(0, str(SCRIPTS))
from studio_png import read_png
WINDOWS_GPU_SH = REPO / "scripts" / "windows-gpu.sh"
SENKRON_SH = REPO / "scripts" / "senkron-kontrol.sh"
TEST_VERISI_SH = REPO / "scripts" / "test-verisi.sh"

LLVM_DIR = "llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64"
HEADERS_DIR = "Vulkan-Headers-vulkan-sdk-1.4.370.0"
PROD_HASHES = {
    "llvm.tar.xz": "7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be",
    "sdl.zip": "8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b",
    "headers.tar.gz": "e5c30210ffe513138552c12f5e3cc98224c9982df6ed93a4b7c76e7a8524ac1e",
    "vulkan-1.def": "9ba339b7f5ee2df28487698a6840ecf095fac58b415c2c89ad9f161e9d316378",
    "cmake.zip": "eb4ebf5155dbb05436d675706b2a08189430df58904257ae5e91bcba4c86933c",
}
EXPECTED_GPU_TESTS = sorted([
    "renderer.device", "renderer.window_config", "renderer.texture",
    "renderer.shader", "renderer.sprites", "renderer.render_target", "renderer.lines", "renderer.curves", "ui.ui_text",
    "renderer.resize", "renderer.present", "example.sprites", "scene.pixels",
    "resources.pixels", "example.media", "example.scenes",
])
NULL_SHA = "0" * 40
GIT_ENV = {
    "GIT_AUTHOR_NAME": "Test",
    "GIT_AUTHOR_EMAIL": "t@example.invalid",
    "GIT_COMMITTER_NAME": "Test",
    "GIT_COMMITTER_EMAIL": "t@example.invalid",
}


def write_exec(path: Path, text: str) -> None:
    path.write_text(text, encoding="utf-8")
    path.chmod(0o755)


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def make_pe_bytes(payload: bytes = b"mathot-pe") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def make_png_bytes(width: int = 16, height: int = 12, rgb: tuple[int, int, int] = (255, 0, 0)) -> bytes:
    def png_chunk(kind: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(kind + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    raw = (b"\x00" + bytes(rgb) * width) * height
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", zlib.compress(raw))
        + png_chunk(b"IEND", b"")
    )


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    result: dict[str, bytes] = {}
    for item in sorted(root.rglob("*")):
        rel = item.relative_to(root).as_posix()
        if item.is_symlink():
            result[f"SYM:{rel}"] = os.readlink(item).encode("utf-8", errors="surrogateescape")
        elif item.is_file():
            result[f"FILE:{rel}"] = item.read_bytes()
        elif item.is_dir():
            result[f"DIR:{rel}"] = b""
    return result


def run_expect_fail(
    cmd: list[str],
    label: str,
    *,
    env: dict[str, str] | None = None,
    cwd: Path | None = None,
    expect_substr: str | None = None,
    expect_rc: int | None = None,
) -> str:
    res = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, timeout=30)
    combined = res.stdout + res.stderr
    if (
        res.returncode == 0
        or "Hata:" not in combined
        or "Traceback" in combined
        or "SyntaxError" in combined
    ):
        raise AssertionError(
            f"{label} beklenen biçimde reddedilmedi (rc={res.returncode}):\n{combined}"
        )
    if expect_rc is not None and res.returncode != expect_rc:
        raise AssertionError(
            f"{label} beklenen çıkış kodunu ({expect_rc}) vermedi (rc={res.returncode}):\n{combined}"
        )
    if expect_substr is not None and expect_substr not in combined:
        raise AssertionError(
            f"{label} beklenen iletiyi ({expect_substr!r}) içermedi:\n{combined}"
        )
    return combined


def test_senkron_kontrol(tmp: Path) -> None:
    env = {**os.environ, **GIT_ENV}
    origin = tmp / "origin.git"
    subprocess.run(["git", "init", "--bare", "-q", "-b", "main", str(origin)], env=env, check=True)

    seed = tmp / "seed_repo"
    subprocess.run(["git", "init", "-q", "-b", "main", str(seed)], env=env, check=True)
    (seed / "README.md").write_text("seed\n", encoding="utf-8")
    subprocess.run(["git", "add", "."], cwd=seed, env=env, check=True)
    subprocess.run(["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "init"], cwd=seed, env=env, check=True)
    subprocess.run(["git", "remote", "add", "origin", str(origin)], cwd=seed, env=env, check=True)
    subprocess.run(["git", "push", "-q", "origin", "main"], cwd=seed, env=env, check=True)

    work = tmp / "work_repo"
    subprocess.run(["git", "clone", "-q", str(origin), str(work)], env=env, check=True)

    ok = subprocess.run(
        ["bash", str(SENKRON_SH), "--repo", str(work)],
        env=env, capture_output=True, text=True, check=True, timeout=20,
    )
    if "Dal uçları aynı ve çalışma ağacı temiz." not in ok.stdout:
        raise AssertionError(f"Beklenmeyen senkron-kontrol çıktısı:\n{ok.stdout}")

    sym_repo = tmp / "sym_repo"
    sym_repo.symlink_to(work)
    non_git = tmp / "non_git"
    non_git.mkdir()

    for label, cli_args, substr in (
        ("extra arg", ["extra"], "Kullanım"),
        ("unknown flag", ["--bad"], "Kullanım"),
        ("empty repo", ["--repo", ""], "Kullanım"),
        ("newline repo", ["--repo", "a\nb"], "geçersiz karakter"),
        ("dev null repo", ["--repo", "/dev/null"], "klasör değil"),
        ("traversal dev null", ["--repo", "/tmp/../dev/null"], "klasör değil"),
        ("proc self repo", ["--repo", "/proc/self"], "sembolik bağlantı"),
        ("proc root repo", ["--repo", "/proc"], "Sistem veya aygıt yolu"),
        ("symlink repo", ["--repo", str(sym_repo)], "sembolik bağlantı"),
        ("non git dir", ["--repo", str(non_git)], "Git çalışma ağacı değil"),
        ("bare git dir", ["--repo", str(origin)], "Git çalışma ağacı değil"),
        ("empty remote", ["--repo", str(work), "--remote", ""], "Kullanım"),
        ("flag remote", ["--repo", str(work), "--remote", "-upload-pack=x"], "Geçersiz uzak depo adı"),
        ("slash remote", ["--repo", str(work), "--remote", "bad/name"], "Geçersiz uzak depo adı"),
        ("missing remote", ["--repo", str(work), "--remote", "nonexistent_remote"], "Uzak dal doğrulanamadı"),
    ):
        run_expect_fail(["bash", str(SENKRON_SH), *cli_args], f"senkron {label}", env=env, expect_substr=substr)

    # Kilit ve yarım kalmış Git işlemi reddi
    for marker in ("index.lock", "MERGE_HEAD"):
        mpath = work / ".git" / marker
        mpath.write_text("lock\n", encoding="utf-8")
        try:
            run_expect_fail(
                ["bash", str(SENKRON_SH), "--repo", str(work)],
                f"senkron {marker}",
                env=env,
                expect_substr="Yarım kalmış Git işlemi veya kilit",
            )
        finally:
            mpath.unlink()

    # İç içe izlenmeyen dosya ve değiştirilmiş dosya
    nested = work / "sub"
    nested.mkdir()
    untracked = nested / "untracked.txt"
    untracked.write_text("dirty\n", encoding="utf-8")
    run_expect_fail(
        ["bash", str(SENKRON_SH), "--repo", str(work)],
        "senkron nested untracked",
        env=env,
        expect_substr="Commit dışında kalan değişiklikler",
    )
    untracked.unlink()
    nested.rmdir()

    (work / "README.md").write_text("modified\n", encoding="utf-8")
    run_expect_fail(
        ["bash", str(SENKRON_SH), "--repo", str(work)],
        "senkron modified tracked",
        env=env,
        expect_substr="Commit dışında kalan değişiklikler",
    )
    subprocess.run(["git", "checkout", "--", "README.md"], cwd=work, env=env, check=True)

    # Detached HEAD (rc=2)
    subprocess.run(["git", "checkout", "-q", "--detach", "HEAD"], cwd=work, env=env, check=True)
    run_expect_fail(
        ["bash", str(SENKRON_SH), "--repo", str(work)],
        "senkron detached head",
        env=env,
        expect_rc=2,
        expect_substr="HEAD bir dala bağlı değil",
    )
    subprocess.run(["git", "checkout", "-q", "main"], cwd=work, env=env, check=True)

    # Yerel gönderilmemiş commit
    (work / "local.txt").write_text("local\n", encoding="utf-8")
    subprocess.run(["git", "add", "local.txt"], cwd=work, env=env, check=True)
    subprocess.run(["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "local"], cwd=work, env=env, check=True)
    run_expect_fail(
        ["bash", str(SENKRON_SH), "--repo", str(work)],
        "senkron unpushed commit",
        env=env,
        expect_substr="Dal uçları farklı",
    )
    subprocess.run(["git", "reset", "-q", "--hard", "origin/main"], cwd=work, env=env, check=True)

    # Uzakta yeni commit (çekilmemiş)
    (seed / "remote.txt").write_text("remote\n", encoding="utf-8")
    subprocess.run(["git", "add", "remote.txt"], cwd=seed, env=env, check=True)
    subprocess.run(["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "remote"], cwd=seed, env=env, check=True)
    subprocess.run(["git", "push", "-q", "origin", "main"], cwd=seed, env=env, check=True)
    run_expect_fail(
        ["bash", str(SENKRON_SH), "--repo", str(work)],
        "senkron unpulled commit",
        env=env,
        expect_substr="Dal uçları farklı",
    )

    # Bozuk, sıfır ve çok satırlı git ls-remote çıktıları
    real_git = shutil.which("git")
    assert real_git is not None
    shim_dir = tmp / "senkron_git_shim"
    shim_dir.mkdir()
    write_exec(
        shim_dir / "git",
        r"""#!/usr/bin/env bash
if [[ "$1" == "ls-remote" ]]; then
  printf '%b' "$MOCK_LS_REMOTE"
  exit 0
fi
exec "$REAL_GIT" "$@"
""",
    )
    for label, mock_out in (
        ("malformed", r"not-a-sha\trefs/heads/main\n"),
        ("null sha", f"{NULL_SHA}\\trefs/heads/main\\n"),
        ("multiline", f"{'a'*40}\\trefs/heads/main\\n{'b'*40}\\trefs/heads/main\\n"),
    ):
        run_expect_fail(
            ["bash", str(SENKRON_SH), "--repo", str(work)],
            f"senkron ls-remote {label}",
            env={
                **env,
                "REAL_GIT": real_git,
                "MOCK_LS_REMOTE": mock_out,
                "PATH": f"{shim_dir}{os.pathsep}{env['PATH']}",
            },
            expect_substr="geçersiz commit",
        )


def test_test_verisi(tmp: Path) -> None:
    fix_dir = tmp / "fixtures"
    (fix_dir / "images").mkdir(parents=True)
    (fix_dir / "audio").mkdir(parents=True)
    (fix_dir / "config").mkdir(parents=True)
    (fix_dir / "README.md").write_text("KEEP_README\n", encoding="utf-8")
    (fix_dir / "config" / "settings.toml").write_text("keep = true\n", encoding="utf-8")
    rels = (
        "images/red.png", "images/green.png", "images/blue.jpg",
        "audio/tone.wav", "audio/tone.flac", "audio/tone.mp3",
    )
    for rel in rels:
        (fix_dir / rel).write_bytes(f"SENTINEL_{rel}".encode("utf-8"))
    saved_fix = snapshot(fix_dir)

    stub_bin = tmp / "fixture_stub_bin"
    stub_bin.mkdir()
    write_exec(
        stub_bin / "ffmpeg",
        r"""#!/usr/bin/env python3
import os, struct, sys, zlib
from pathlib import Path


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(kind + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", crc)


def make_rgb_png(width: int, height: int, rgb: tuple[int, int, int], *, interlace: int = 0) -> bytes:
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, interlace)
    raw = (b"\x00" + bytes(rgb) * width) * height
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", zlib.compress(raw))
        + png_chunk(b"IEND", b"")
    )


out = Path(sys.argv[-1])
out.parent.mkdir(parents=True, exist_ok=True)
mode = os.environ.get("FAKE_FFMPEG_MODE", "ok")
name = out.name
if mode == "fail_on_mp3" and name.endswith(".mp3"):
    sys.stderr.write("ffmpeg mp3 boom\n")
    sys.exit(1)
if mode == "empty_file" and name.endswith(".png"):
    out.write_bytes(b"")
    sys.exit(0)
if mode == "bad_png_dim" and name.endswith(".png"):
    out.write_bytes(make_rgb_png(8, 8, (255, 0, 0)))
    sys.exit(0)
if name == "red.png" and mode.startswith("bad_png_"):
    ihdr_ok = struct.pack(">IIBBBBB", 16, 12, 8, 2, 0, 0, 0)
    raw_ok = (b"\x00" + bytes((255, 0, 0)) * 16) * 12
    stream_ok = zlib.compress(raw_ok)
    valid = make_rgb_png(16, 12, (255, 0, 0))
    if mode == "bad_png_header_only":
        out.write_bytes(b"\x89PNG\r\n\x1a\n" + struct.pack(">I", len(ihdr_ok)) + b"IHDR" + ihdr_ok + b"\x00\x00\x00\x00")
        sys.exit(0)
    if mode == "bad_png_crc":
        out.write_bytes(valid[:-13] + bytes([valid[-13] ^ 0xFF]) + valid[-12:])
        sys.exit(0)
    if mode == "bad_png_extra_stream":
        out.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr_ok) + png_chunk(b"IDAT", stream_ok + b"x") + png_chunk(b"IEND", b""))
        sys.exit(0)
    if mode == "bad_png_truncated_stream":
        out.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr_ok) + png_chunk(b"IDAT", zlib.compress(raw_ok[:-1])) + png_chunk(b"IEND", b""))
        sys.exit(0)
    if mode == "bad_png_split_idat":
        out.write_bytes(
            b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", ihdr_ok)
            + png_chunk(b"IDAT", stream_ok[:4])
            + png_chunk(b"tEXt", b"k\x00v")
            + png_chunk(b"IDAT", stream_ok[4:])
            + png_chunk(b"IEND", b"")
        )
        sys.exit(0)
    if mode == "bad_png_second_ihdr":
        out.write_bytes(
            b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", ihdr_ok)
            + png_chunk(b"IHDR", ihdr_ok)
            + png_chunk(b"IDAT", stream_ok)
            + png_chunk(b"IEND", b"")
        )
        sys.exit(0)
    if mode == "bad_png_trailing_iend":
        out.write_bytes(valid + png_chunk(b"IEND", b""))
        sys.exit(0)
    if mode == "bad_png_bad_filter":
        out.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr_ok) + png_chunk(b"IDAT", zlib.compress(b"\x05" + raw_ok[1:])) + png_chunk(b"IEND", b""))
        sys.exit(0)
    if mode == "bad_png_indexed":
        ihdr_idx = struct.pack(">IIBBBBB", 16, 12, 8, 3, 0, 0, 0)
        raw_idx = (b"\x00" + bytes(16)) * 12
        out.write_bytes(
            b"\x89PNG\r\n\x1a\n"
            + png_chunk(b"IHDR", ihdr_idx)
            + png_chunk(b"PLTE", bytes(3))
            + png_chunk(b"IDAT", zlib.compress(raw_idx))
            + png_chunk(b"IEND", b"")
        )
        sys.exit(0)
    if mode == "bad_png_interlaced":
        out.write_bytes(make_rgb_png(16, 12, (255, 0, 0), interlace=1))
        sys.exit(0)
if mode == "bad_png_double_stream" and name == "green.png":
    ihdr_ok = struct.pack(">IIBBBBB", 16, 12, 8, 2, 0, 0, 0)
    raw_ok = (b"\x00" + bytes((0, 255, 0)) * 16) * 12
    stream_ok = zlib.compress(raw_ok)
    out.write_bytes(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr_ok) + png_chunk(b"IDAT", stream_ok + stream_ok) + png_chunk(b"IEND", b""))
    sys.exit(0)
if mode == "bad_wav_magic" and name.endswith(".wav"):
    out.write_bytes(b"BAD!" + b"\x00" * 64)
    sys.exit(0)

if name == "red.png":
    out.write_bytes(make_rgb_png(16, 12, (255, 0, 0)))
elif name == "green.png":
    out.write_bytes(make_rgb_png(16, 12, (0, 255, 0)))
elif name.endswith(".jpg"):
    out.write_bytes(b"\xff\xd8\xff\xe0" + b"\x00" * 16 + b"\xff\xd9")
elif name.endswith(".wav"):
    out.write_bytes(b"RIFF" + struct.pack("<I", 60) + b"WAVE" + b"\x00" * 56)
elif name.endswith(".flac"):
    out.write_bytes(b"fLaC" + b"\x00" * 32)
elif name.endswith(".mp3"):
    out.write_bytes(b"ID3\x03\x00" + b"\x00" * 32)
else:
    sys.exit(2)
""",
    )
    base_env = {**os.environ, "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}"}

    sym_out = tmp / "sym_fix"
    sym_out.symlink_to(fix_dir)
    reg_out = tmp / "reg_fix"
    reg_out.write_bytes(b"KEEP_FILE")

    for label, cli_args, env, substr in (
        ("extra arg", ["extra"], base_env, "Kullanım"),
        ("unknown flag", ["--bad"], base_env, "Kullanım"),
        ("empty out", ["--out", ""], base_env, "Kullanım"),
        ("newline out", ["--out", "a\nb"], base_env, "geçersiz karakter"),
        ("dev null", ["--out", "/dev/null"], base_env, "klasör değil"),
        ("traversal dev null", ["--out", "/tmp/../dev/null"], base_env, "klasör değil"),
        ("proc self", ["--out", "/proc/self"], base_env, "sembolik bağlantı"),
        ("proc root", ["--out", "/proc"], base_env, "Sistem veya aygıt yolu"),
        ("repo root", ["--out", str(REPO)], base_env, "depo kaynağıyla çakışıyor"),
        ("repo src", ["--out", str(REPO / "src")], base_env, "depo kaynağıyla çakışıyor"),
        ("repo scripts", ["--out", str(REPO / "scripts")], base_env, "depo kaynağıyla çakışıyor"),
        ("repo tests", ["--out", str(REPO / "tests")], base_env, "depo kaynağıyla çakışıyor"),
        ("repo fixtures config", ["--out", str(REPO / "tests" / "fixtures" / "config")], base_env, "depo kaynağıyla çakışıyor"),
        ("symlink out", ["--out", str(sym_out)], base_env, "sembolik bağlantı"),
        ("file out", ["--out", str(reg_out)], base_env, "klasör değil"),
        ("fail on mp3", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "fail_on_mp3"}, "audio/tone.mp3"),
        ("empty file", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "empty_file"}, "boş"),
        ("bad png dim", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_dim"}, "8x8"),
        ("bad png header only", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_header_only"}, "CRC32"),
        ("bad png crc", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_crc"}, "CRC32"),
        ("bad png extra stream", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_extra_stream"}, "IDAT eksik, fazla veya boyutla uyuşmuyor"),
        ("bad png double stream", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_double_stream"}, "IDAT eksik, fazla veya boyutla uyuşmuyor"),
        ("bad png truncated stream", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_truncated_stream"}, "IDAT eksik, fazla veya boyutla uyuşmuyor"),
        ("bad png split idat", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_split_idat"}, "Geçersiz PNG IDAT sırası"),
        ("bad png second ihdr", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_second_ihdr"}, "Yinelenen PNG IHDR"),
        ("bad png trailing iend", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_trailing_iend"}, "Geçersiz PNG sonu"),
        ("bad png bad filter", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_bad_filter"}, "Geçersiz PNG satır filtresi"),
        ("bad png indexed", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_indexed"}, "Desteklenmeyen PNG biçimi"),
        ("bad png interlaced", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_png_interlaced"}, "Desteklenmeyen PNG biçimi"),
        ("bad wav magic", ["--out", str(fix_dir)], {**base_env, "FAKE_FFMPEG_MODE": "bad_wav_magic"}, "WAV"),
    ):
        run_expect_fail(["bash", str(TEST_VERISI_SH), *cli_args], f"test-verisi {label}", env=env, expect_substr=substr)

    # Eksik ve sembolik bağlantılı studio_png.py reddi
    iso_missing = tmp / "iso_missing_png" / "scripts"
    iso_missing.mkdir(parents=True)
    iso_missing_sh = iso_missing / "test-verisi.sh"
    shutil.copy2(TEST_VERISI_SH, iso_missing_sh)
    iso_missing_sh.chmod(0o755)
    run_expect_fail(
        ["bash", str(iso_missing_sh), "--out", str(fix_dir)],
        "test-verisi missing studio_png.py",
        env=base_env,
        expect_substr="studio_png.py",
    )

    iso_sym = tmp / "iso_sym_png" / "scripts"
    iso_sym.mkdir(parents=True)
    iso_sym_sh = iso_sym / "test-verisi.sh"
    shutil.copy2(TEST_VERISI_SH, iso_sym_sh)
    iso_sym_sh.chmod(0o755)
    (iso_sym / "studio_png.py").symlink_to(REPO / "scripts" / "studio_png.py")
    run_expect_fail(
        ["bash", str(iso_sym_sh), "--out", str(fix_dir)],
        "test-verisi symlink studio_png.py",
        env=base_env,
        expect_substr="sembolik bağlantı",
    )

    if reg_out.read_bytes() != b"KEEP_FILE":
        raise AssertionError("test-verisi.sh normal dosyayı değiştirdi.")

    # ffmpeg eksik (kısıtlı PATH)
    no_ff_bin = tmp / "no_ffmpeg_bin"
    no_ff_bin.mkdir()
    for tool in ("bash", "python3", "realpath", "dirname"):
        found = shutil.which(tool)
        if found:
            (no_ff_bin / tool).symlink_to(found)
    run_expect_fail(
        ["bash", str(TEST_VERISI_SH), "--out", str(fix_dir)],
        "test-verisi missing ffmpeg",
        env={**os.environ, "PATH": str(no_ff_bin)},
        expect_substr="ffmpeg",
    )

    # Hedef alt dizin / dosya sembolik bağlantı ve klasör çakışmaları
    bad_sub = tmp / "bad_sub_fix"
    bad_sub.mkdir()
    (bad_sub / "images").symlink_to(fix_dir / "images")
    run_expect_fail(["bash", str(TEST_VERISI_SH), "--out", str(bad_sub)], "test-verisi symlink images", env=base_env, expect_substr="sembolik bağlantı")

    bad_mp3 = tmp / "bad_mp3_fix"
    (bad_mp3 / "audio").mkdir(parents=True)
    (bad_mp3 / "audio" / "tone.mp3").symlink_to(fix_dir / "audio" / "tone.mp3")
    run_expect_fail(["bash", str(TEST_VERISI_SH), "--out", str(bad_mp3)], "test-verisi symlink mp3", env=base_env, expect_substr="sembolik bağlantı")

    bad_png_dir = tmp / "bad_png_dir_fix"
    (bad_png_dir / "images" / "red.png").mkdir(parents=True)
    run_expect_fail(["bash", str(TEST_VERISI_SH), "--out", str(bad_png_dir)], "test-verisi dir png", env=base_env, expect_substr="klasör")

    if snapshot(fix_dir) != saved_fix:
        raise AssertionError("Başarısız test-verisi.sh sonrasında önceki dosyalar korunmadı!")

    # Başarılı atomik yenileme: 6 medya güncellenmeli, README.md ve config korunmalı
    subprocess.run(
        ["bash", str(TEST_VERISI_SH), "--out", str(fix_dir)],
        env=base_env, capture_output=True, text=True, check=True, timeout=20,
    )
    if (fix_dir / "README.md").read_text(encoding="utf-8") != "KEEP_README\n":
        raise AssertionError("README.md değişti.")
    if (fix_dir / "config" / "settings.toml").read_text(encoding="utf-8") != "keep = true\n":
        raise AssertionError("config/settings.toml değişti.")
    for rel in rels:
        data = (fix_dir / rel).read_bytes()
        if data.startswith(b"SENTINEL_"):
            raise AssertionError(f"{rel} güncellenmedi.")
    for img_name in ("red.png", "green.png"):
        img_path = fix_dir / "images" / img_name
        w, h, bits, _ = read_png(img_path.read_bytes(), img_path, expected_size=(16, 12))
        if (w, h, bits) != (16, 12, 24):
            raise AssertionError(f"{img_name} biçimi beklenenden farklı: {w}x{h} ({bits} bit)")


def _add_tar_bytes(tf: tarfile.TarFile, name: str, data: bytes, mode: int = 0o644) -> None:
    info = tarfile.TarInfo(name=name)
    info.size = len(data)
    info.mode = mode
    info.mtime = 1700000000
    tf.addfile(info, io.BytesIO(data))


def _build_windows_gpu_artifacts(art_dir: Path, *, mode: str = "ok") -> dict[str, Path]:
    art_dir.mkdir(parents=True, exist_ok=True)
    llvm_tar = art_dir / "llvm.tar.xz"
    with tarfile.open(llvm_tar, "w:xz") as tf:
        if mode == "tar_slip":
            _add_tar_bytes(tf, "../evil.txt", b"boom")
        elif mode == "bad_top":
            _add_tar_bytes(tf, "wrong-top/LICENSE.TXT", b"x")
        else:
            _add_tar_bytes(tf, f"{LLVM_DIR}/LICENSE.TXT", b"LLVM\n")
            wrapper = (
                b"#!/bin/sh\n"
                b"echo 21.1.0\n"
            )
            dlltool = (
                b"#!/bin/sh\n"
                b'if [ -n "${FAKE_DLLTOOL_FAIL:-}" ]; then echo "dlltool err" >&2; exit 1; fi\n'
                b'out=""\n'
                b'while [ $# -gt 0 ]; do\n'
                b'  if [ "$1" = "-l" ]; then out="$2"; shift 2; else shift; fi\n'
                b'done\n'
                b'printf "IMPLIB" > "$out"\n'
            )
            _add_tar_bytes(tf, f"{LLVM_DIR}/bin/clang-wrapper", wrapper, 0o755)
            _add_tar_bytes(tf, f"{LLVM_DIR}/bin/x86_64-w64-mingw32-dlltool", dlltool, 0o755)
            for tool in (
                "x86_64-w64-mingw32-clang",
                "x86_64-w64-mingw32-clang++",
                "x86_64-w64-mingw32-windres",
            ):
                sym = tarfile.TarInfo(name=f"{LLVM_DIR}/bin/{tool}")
                sym.type = tarfile.SYMTYPE
                sym.linkname = "clang-wrapper"
                tf.addfile(sym)
            if mode == "escape_symlink":
                evil = tarfile.TarInfo(name=f"{LLVM_DIR}/bin/evil")
                evil.type = tarfile.SYMTYPE
                evil.linkname = "/etc/hosts"
                tf.addfile(evil)

    sdl_zip = art_dir / "sdl.zip"
    with zipfile.ZipFile(sdl_zip, "w", zipfile.ZIP_DEFLATED) as zf:
        if mode == "zip_slip":
            zf.writestr("../evil.dll", b"boom")
        else:
            zf.writestr("SDL3-3.4.22/LICENSE.txt", b"SDL3\n")
            zf.writestr("SDL3-3.4.22/lib/x64/SDL3.dll", make_pe_bytes(b"sdl"))
            zf.writestr("SDL3-3.4.22/cmake/SDL3Config.cmake", b"# stub\n")

    headers_tar = art_dir / "headers.tar.gz"
    with tarfile.open(headers_tar, "w:gz") as tf:
        _add_tar_bytes(tf, f"{HEADERS_DIR}/LICENSE.md", b"Vulkan\n")
        _add_tar_bytes(tf, f"{HEADERS_DIR}/LICENSES/Apache-2.0.txt", b"Apache\n")
        _add_tar_bytes(tf, f"{HEADERS_DIR}/include/vulkan/vulkan.h", b"/* stub */\n")

    vulkan_def = art_dir / "vulkan-1.def"
    vulkan_def.write_text("EXPORTS\nvkCreateInstance\n", encoding="utf-8")

    cmake_zip = art_dir / "cmake.zip"
    with zipfile.ZipFile(cmake_zip, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("cmake-4.2.3/bin/ctest.exe", make_pe_bytes(b"ctest"))
        zf.writestr("cmake-4.2.3/doc/cmake/LICENSE.rst", b"CMake License\n")

    return {
        "llvm.tar.xz": llvm_tar,
        "sdl.zip": sdl_zip,
        "headers.tar.gz": headers_tar,
        "vulkan-1.def": vulkan_def,
        "cmake.zip": cmake_zip,
    }


def _write_patched_windows_gpu_script(dest: Path, artifacts: dict[str, Path]) -> None:
    text = WINDOWS_GPU_SH.read_text(encoding="utf-8")
    for name, prod_hash in PROD_HASHES.items():
        if prod_hash not in text:
            raise AssertionError(f"Gerçek windows-gpu.sh içinde beklenen özet yok: {name} ({prod_hash})")
        text = text.replace(prod_hash, sha256_file(artifacts[name]), 1)
    dest.write_text(text, encoding="utf-8")
    dest.chmod(0o755)


def test_windows_gpu(tmp: Path) -> None:
    syn_root = tmp / "wg_root"
    (syn_root / "scripts").mkdir(parents=True)
    (syn_root / "docs").mkdir(parents=True)
    (syn_root / "src").mkdir(parents=True)
    (syn_root / "tools").mkdir(parents=True)
    (syn_root / "tests" / "fixtures").mkdir(parents=True)
    (syn_root / "third_party" / "licenses").mkdir(parents=True)
    (syn_root / "CMakeLists.txt").write_text("# stub\n", encoding="utf-8")
    (syn_root / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (syn_root / "docs" / "WINDOWS_GPU.md").write_text("# GPU\n", encoding="utf-8")
    (syn_root / "scripts" / "gpu-test.cmd").write_text("@echo off\necho ok\n", encoding="ascii")
    shutil.copy2(REPO / "scripts" / "gpu-paketi.py", syn_root / "scripts" / "gpu-paketi.py")
    shutil.copy2(REPO / "tools" / "pack.py", syn_root / "tools" / "pack.py")
    (syn_root / "third_party" / "licenses" / "stb.txt").write_text("MIT\n", encoding="utf-8")
    (syn_root / "tests" / "fixtures" / "sample.bin").write_bytes(b"FIX")

    good_arts = _build_windows_gpu_artifacts(tmp / "wg_artifacts_good")
    script = syn_root / "scripts" / "windows-gpu.sh"
    _write_patched_windows_gpu_script(script, good_arts)

    env_git = {**os.environ, **GIT_ENV}
    subprocess.run(["git", "init", "-q"], cwd=syn_root, env=env_git, check=True)
    subprocess.run(["git", "add", "."], cwd=syn_root, env=env_git, check=True)
    subprocess.run(["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "init"], cwd=syn_root, env=env_git, check=True)

    stub_bin = tmp / "wg_stub_bin"
    stub_bin.mkdir()
    write_exec(stub_bin / "glslc", r"#!/bin/sh" "\necho glslc-stub\n")
    write_exec(stub_bin / "ninja", r"#!/bin/sh" "\nexit 0\n")
    write_exec(
        stub_bin / "curl",
        r"""#!/usr/bin/env python3
import os, shutil, sys
from pathlib import Path

if os.environ.get("FAKE_CURL_FORBID") == "1":
    sys.stderr.write("curl should not be called on cache hit\n")
    sys.exit(99)
if os.environ.get("FAKE_CURL_FAIL") == "1":
    sys.stderr.write("curl failed\n")
    sys.exit(1)

args = sys.argv[1:]
url = next(a for a in args if a.startswith("https://"))
out = Path(args[args.index("-o") + 1])
if os.environ.get("FAKE_CURL_CORRUPT") == "1" and "llvm-mingw" in url:
    out.write_bytes(b"CORRUPTED_LLVM")
    sys.exit(0)

art_dir = Path(os.environ["FAKE_ART_DIR"])
if "llvm-mingw" in url:
    src = art_dir / "llvm.tar.xz"
elif "SDL3-devel" in url:
    src = art_dir / "sdl.zip"
elif "Vulkan-Headers" in url:
    src = art_dir / "headers.tar.gz"
elif "vulkan-1.def" in url:
    src = art_dir / "vulkan-1.def"
elif "cmake-" in url:
    src = art_dir / "cmake.zip"
else:
    sys.stderr.write(f"unexpected url: {url}\n")
    sys.exit(2)
shutil.copy2(src, out)
""",
    )
    write_exec(
        stub_bin / "cmake",
        r"""#!/usr/bin/env python3
import json, os, struct, sys
from pathlib import Path

def make_pe(payload):
    hdr = bytearray(0x40)
    hdr[0:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, 0x40)
    return bytes(hdr) + b"PE\x00\x00" + struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 0, 0) + payload

args = sys.argv[1:]
if "--build" in args:
    if os.environ.get("FAKE_CMAKE_BUILD_FAIL") == "1":
        sys.stderr.write("cmake build failed\n")
        sys.exit(1)
    cross = Path(args[args.index("--build") + 1]).resolve()
    cross.mkdir(parents=True, exist_ok=True)
    (cross / "CTestTestfile.cmake").write_text("# stub\n", encoding="utf-8")
    tests = json.loads(os.environ["FAKE_CTEST_JSON"])
    for item in tests:
        for tok in item["command"]:
            if tok.endswith(".exe") and "/" in tok:
                p = Path(tok)
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(make_pe(p.name.encode("utf-8")))
    sys.exit(0)
bdir = Path(args[args.index("-B") + 1])
bdir.mkdir(parents=True, exist_ok=True)
""",
    )
    write_exec(
        stub_bin / "ctest",
        r"""#!/usr/bin/env python3
import json, os
print(json.dumps({"tests": json.loads(os.environ["FAKE_CTEST_JSON"])}))
""",
    )

    work_dir = tmp / "wg_work"
    work_dir.mkdir()
    cross_resolved = (work_dir / "cross").resolve()
    fixtures_resolved = (syn_root / "tests" / "fixtures").resolve()
    manifest_tests = []
    for name in EXPECTED_GPU_TESTS:
        exe_name = "window_test.exe" if name in ("renderer.resize", "renderer.present") else f"{name.replace('.', '_')}.exe"
        exe_path = cross_resolved / exe_name
        if name == "example.media":
            cmd = ["python3", "tests/package.py", str(cross_resolved / "pkg.exe"), str(exe_path)]
        elif name == "renderer.device":
            cmd = [str(exe_path)]
        else:
            cmd = [str(exe_path), str(fixtures_resolved), "--gpu"]
        manifest_tests.append({
            "name": name,
            "command": cmd,
            "properties": [
                {"name": "TIMEOUT", "value": 30.0},
                {"name": "FAIL_REGULAR_EXPRESSION", "value": ["VUID-|Validation Error|SYNC-HAZARD"]},
            ],
        })

    base_env = {
        **os.environ,
        "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}",
        "FAKE_ART_DIR": str(tmp / "wg_artifacts_good"),
        "FAKE_CTEST_JSON": json.dumps(manifest_tests),
    }

    (work_dir / "mathot-windows-gpu.zip").write_bytes(b"PREV_GPU_ZIP")
    (work_dir / "SHA256SUMS").write_text("PREV_SHA256SUMS\n", encoding="utf-8")
    (work_dir / "libvulkan-1.dll.a").write_bytes(b"PREV_IMPLIB")
    saved_work = snapshot(work_dir)

    sym_work = tmp / "sym_wg_work"
    sym_work.symlink_to(work_dir)
    sym_root = tmp / "sym_wg_root"
    sym_root.symlink_to(syn_root)
    reg_work = tmp / "reg_wg_work"
    reg_work.write_bytes(b"KEEP_WORK_FILE")

    for label, cli_args, env, substr in (
        ("extra arg", ["extra"], base_env, "Kullanım"),
        ("unknown flag", ["--bad"], base_env, "Kullanım"),
        ("empty work", ["--work-dir", ""], base_env, "Kullanım"),
        ("dev null work", ["--work-dir", "/dev/null", "--root", str(syn_root)], base_env, "klasör değil"),
        ("traversal dev null", ["--work-dir", "/tmp/../dev/null", "--root", str(syn_root)], base_env, "klasör değil"),
        ("proc self work", ["--work-dir", "/proc/self", "--root", str(syn_root)], base_env, "sembolik bağlantı"),
        ("proc root work", ["--work-dir", "/proc", "--root", str(syn_root)], base_env, "Sistem veya aygıt yolu"),
        ("repo root overlap", ["--work-dir", str(syn_root), "--root", str(syn_root)], base_env, "depo kaynağıyla çakışıyor"),
        ("repo src overlap", ["--work-dir", str(syn_root / "src"), "--root", str(syn_root)], base_env, "depo kaynağıyla çakışıyor"),
        ("symlink work", ["--work-dir", str(sym_work), "--root", str(syn_root)], base_env, "sembolik bağlantı"),
        ("file work", ["--work-dir", str(reg_work), "--root", str(syn_root)], base_env, "klasör değil"),
        ("symlink root", ["--work-dir", str(work_dir), "--root", str(sym_root)], base_env, "sembolik bağlantı"),
        ("curl fail", ["--work-dir", str(work_dir), "--root", str(syn_root)], {**base_env, "FAKE_CURL_FAIL": "1"}, "indirilemedi"),
        ("curl bad hash", ["--work-dir", str(work_dir), "--root", str(syn_root)], {**base_env, "FAKE_CURL_CORRUPT": "1"}, "SHA-256 özeti eşleşmedi"),
    ):
        run_expect_fail(["bash", str(script), *cli_args], f"windows-gpu {label}", env=env, expect_substr=substr)

    # İndirme/CLI hatalarından sonra work_dir tamamen değişmemiş olmalı
    if snapshot(work_dir) != saved_work:
        raise AssertionError("İndirme/CLI hatası sonrasında work_dir değişti!")

    run_expect_fail(
        ["bash", str(script), "--work-dir", str(work_dir), "--root", str(syn_root)],
        "windows-gpu dlltool fail",
        env={**base_env, "FAKE_DLLTOOL_FAIL": "1"},
        expect_substr="libvulkan-1.dll.a",
    )
    for kept in ("libvulkan-1.dll.a", "mathot-windows-gpu.zip", "SHA256SUMS"):
        if (work_dir / kept).read_bytes() != saved_work[f"FILE:{kept}"]:
            raise AssertionError(f"dlltool hatası sonrasında önceki {kept} korunmadı!")

    run_expect_fail(
        ["bash", str(script), "--work-dir", str(work_dir), "--root", str(syn_root)],
        "windows-gpu cmake build fail",
        env={**base_env, "FAKE_CMAKE_BUILD_FAIL": "1"},
        expect_substr="çapraz derlemesi başarısız",
    )

    if reg_work.read_bytes() != b"KEEP_WORK_FILE":
        raise AssertionError("windows-gpu.sh normal dosyayı değiştirdi.")

    # glslc eksik
    no_glslc = tmp / "wg_no_glslc"
    no_glslc.mkdir()
    for tool in ("bash", "curl", "sha256sum", "tar", "unzip", "cmake", "ninja", "python3", "realpath", "dirname", "mktemp", "mv", "rm"):
        found = shutil.which(tool, path=base_env["PATH"])
        if found:
            (no_glslc / tool).symlink_to(found)
    run_expect_fail(
        ["bash", str(script), "--work-dir", str(work_dir), "--root", str(syn_root)],
        "windows-gpu missing glslc",
        env={**base_env, "PATH": str(no_glslc)},
        expect_substr="glslc",
    )

    # Bozuk önbellek ve sembolik bağlantı kontrolleri (work_dir temiz kalarak ayrı dizinde)
    corrupt_work = tmp / "wg_corrupt_work"
    corrupt_work.mkdir()
    (corrupt_work / "llvm.tar.xz").write_bytes(b"BAD_CACHE")
    run_expect_fail(
        ["bash", str(script), "--work-dir", str(corrupt_work), "--root", str(syn_root)],
        "windows-gpu bad cached hash",
        env=base_env,
        expect_substr="Önbellekteki llvm.tar.xz",
    )

    for rel in ("SHA256SUMS", "mathot-windows-gpu.zip", "llvm.tar.xz", "cross"):
        sw = tmp / f"wg_sym_{rel.replace('.', '_')}"
        sw.mkdir()
        (sw / rel).symlink_to(work_dir / "SHA256SUMS")
        run_expect_fail(
            ["bash", str(script), "--work-dir", str(sw), "--root", str(syn_root)],
            f"windows-gpu symlink {rel}",
            env=base_env,
            expect_substr="sembolik bağlantı",
        )

    # Zararlı arşiv üyeleri (özetler uyumlu olacak biçimde üretilmiş)
    for bad_mode, expect_msg in (
        ("tar_slip", "üst dizin kaçışı"),
        ("bad_top", "beklenmeyen üst dizin"),
        ("escape_symlink", "güvensiz sembolik bağlantı"),
        ("zip_slip", "üst dizin kaçışı"),
    ):
        bad_arts = _build_windows_gpu_artifacts(tmp / f"wg_art_{bad_mode}", mode=bad_mode)
        bad_script = syn_root / "scripts" / f"windows-gpu-{bad_mode}.sh"
        _write_patched_windows_gpu_script(bad_script, bad_arts)
        bad_work = tmp / f"wg_work_{bad_mode}"
        bad_work.mkdir()
        run_expect_fail(
            ["bash", str(bad_script), "--work-dir", str(bad_work), "--root", str(syn_root)],
            f"windows-gpu archive {bad_mode}",
            env={**base_env, "FAKE_ART_DIR": str(tmp / f"wg_art_{bad_mode}")},
            expect_substr=expect_msg,
        )

    # Derleme hatalarından sonra önceki çıktı ve özet dosyaları bayt bayt korunmalı ve .part/.tmp artığı olmamalı
    for kept in ("mathot-windows-gpu.zip", "SHA256SUMS"):
        if (work_dir / kept).read_bytes() != saved_work[f"FILE:{kept}"]:
            raise AssertionError(f"Başarısız windows-gpu.sh sonrasında önceki {kept} korunmadı!")
    leftovers = [p.name for p in work_dir.iterdir() if ".part." in p.name or ".tmp." in p.name]
    if leftovers:
        raise AssertionError(f"Geçici artık dosyalar kaldı: {leftovers}")

    # Soğuk indirme senaryosu için yalnız önbellek ve açılan dizinleri temizle (sentinel .zip ve SHA256SUMS kalsın)
    for item in ("llvm.tar.xz", "sdl.zip", "headers.tar.gz", "vulkan-1.def", "cmake.zip", "libvulkan-1.dll.a"):
        (work_dir / item).unlink(missing_ok=True)
    for dname in (LLVM_DIR, HEADERS_DIR, "SDL3-3.4.22", "cross"):
        shutil.rmtree(work_dir / dname, ignore_errors=True)

    # Başarılı soğuk indirme + gerçek sha256sum/tar/unzip/gpu-paketi.py doğrulaması
    cold = subprocess.run(
        ["bash", str(script), "--work-dir", str(work_dir), "--root", str(syn_root)],
        env=base_env, capture_output=True, text=True, check=True, timeout=30,
    )
    out_zip = work_dir / "mathot-windows-gpu.zip"
    with zipfile.ZipFile(out_zip, "r") as zf:
        if zf.testzip() is not None:
            raise AssertionError("Üretilen mathot-windows-gpu.zip bozuk.")
    expected_sha = sha256_file(out_zip)
    sha_text = (work_dir / "SHA256SUMS").read_text(encoding="utf-8").strip()
    if sha_text != f"{expected_sha}  mathot-windows-gpu.zip" or sha_text not in cold.stdout:
        raise AssertionError(f"SHA256SUMS uyuşmadı: {sha_text!r} / stdout={cold.stdout!r}")

    # Başarılı sıcak önbellek koşusu (2 s DOS ZIP zaman sınırını geçerek, curl yasak)
    time.sleep(2.1)
    warm = subprocess.run(
        ["bash", str(script), "--work-dir", str(work_dir), "--root", str(syn_root)],
        env={**base_env, "FAKE_CURL_FORBID": "1"},
        capture_output=True, text=True, check=True, timeout=30,
    )
    if expected_sha not in warm.stdout:
        raise AssertionError("Sıcak önbellek koşusu beklenen SHA-256 çıktısını vermedi.")


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str)
        test_senkron_kontrol(tmp)
        test_test_verisi(tmp)
        test_windows_gpu(tmp)
    print("BUILD_SYNC_FIXTURES_D712_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
