"""GPU istemeyen iki boyutlu stüdyo araçları regresyonu."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from unittest import mock

sys.dont_write_bytecode = True

from studio_persist_rules_repro import (
    ROOT, make_chunk, build_elf_wrapper, load_module, make_elf32_file, make_png_rgba,
    make_synthetic_repo, populate_editor_dir,
)

TOOLS = {"gizmo": "gizmo", "ergonomy": "ergonomi", "drawer": "cekmece"}


def checked(path, tag, body):
    value = 14695981039346656037
    for byte in body.encode():
        value = ((value ^ byte) * 1099511628211) % (1 << 64)
    path.write_text(f"{tag}\nchecksum={value:016x}\n{body}")


def driver(flag, directory, *args):
    mode = flag.split("-")[3]
    fault = os.getenv("UI_FAULT")
    if flag.endswith("-reopen"):
        if fault != "reopen":
            print("gizmo_reopen_ok count=3 parent_ok=1 child_ok=1" if mode == "gizmo" else
                  "ergonomy_reopen_ok count=4 parent_ok=1 dup_parity=1 assets_ok=1")
        return
    project = Path(directory)
    (project / "scenes").mkdir(parents=True)
    checked(project / "project.mtproj", "mathot-project-v1", "main_scene=scenes/main.mtscene\n")
    scene = project / "scenes/main.mtscene"
    checked(scene, "mathot-scene-v1", "node\n")
    compact = int(flag.endswith("-compact"))
    w, h = (960, 660) if compact else (1360, 824)
    if compact and fault == "checksum":
        scene.write_bytes(scene.read_bytes() + b"extra\n")
    if mode == "drawer":
        png, wav, *args = args
        for name in ("chars/hero.png", "props/crate_alt.png", "audio/tone.wav"):
            target = project / "assets" / name
            target.parent.mkdir(parents=True)
            shutil.copyfile(wav if name.endswith(".wav") else png, target)
        if fault == "copy":
            target.write_bytes(b"bad")
    for name in args:
        data = make_png_rgba(w, h, (42, 1, 3, 255))
        if compact and fault == "extra_stream":
            data = data[:-12] + make_chunk(b"IDAT", zlib.compress(b"extra")) + data[-12:]
        if compact and fault == "second_header":
            data = data[:33] + data[8:]
        if compact and fault == "split_idat":
            data = data[:33] + make_chunk(b"IDAT", b"") + make_chunk(b"tEXt", b"key\0value") + data[33:]
        if compact and fault == "bad_filter":
            ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
            idat = zlib.compress((b"\x05" + bytes((42, 1, 3, 255)) * w) * h)
            data = b"\x89PNG\r\n\x1a\n" + make_chunk(b"IHDR", ihdr) + make_chunk(b"IDAT", idat) + make_chunk(b"IEND", b"")
        Path(name).write_bytes(data[:-1] + b"!" if compact and fault == "crc" else data)
    lines = {
        "gizmo": f"width={w} height={h} clipped=0 bounds_ratio=1.778",
        "ergonomy": (f"size={w}x{h} count=4 outliner=1 viewport=1 ctrl_d=1 menu=1 inspector=1 "
                     "del_key=1 guards=1 snap=1 multi_rel=1 parent_child=1 redo_cancel=1 assets_ok=1"),
        "drawer": f"size={w}x{h} folders=4 grid_rows=2 drag_added=1 anim_btns=8 console_ok=1 clipped=0",
    }
    line = f"{mode.upper()}_TEST_OK compact={compact} " + lines[mode]
    print(line)
    if fault == "duplicate":
        print(line)


def regression(root):
    repo = make_synthetic_repo(root)
    png = repo / "tests/fixtures/images/red.png"
    png.parent.mkdir()
    shutil.copyfile(ROOT / "tests/fixtures/images/red.png", png)
    wav = repo / "tests/fixtures/audio/tone.wav"
    editor = populate_editor_dir(root / "bin", build_elf_wrapper(root / "wrapper", Path(__file__).resolve()))
    link = root / "link"
    link.symlink_to(editor)
    fifo = root / "fifo"
    os.mkfifo(fifo)
    bad = make_elf32_file(root / "bad")
    shots = root / "shots"
    shots.mkdir()
    report = root / "summary.json"
    other = shots / "other.png"
    other.write_bytes(b"keep")

    def snapshot():
        return {p: p.read_bytes() for p in [*shots.iterdir(), report] if p.is_file()}

    def call(*options, binary=editor, fault="", fail=False):
        before = snapshot()
        result = subprocess.run(
            [sys.executable, "-B", script, binary, "--repo-root", repo, *options],
            env={**os.environ, "UI_FAULT": fault}, capture_output=True, text=True, timeout=12,
        )
        if result.returncode != int(fail) or (fail and not result.stderr.startswith("Hata:")):
            raise AssertionError((script, options, fault, result.stdout, result.stderr))
        if fail and before != snapshot():
            raise AssertionError("Başarısız çalıştırma çıktıları değiştirdi")

    options = ("--shots-dir", shots, "--json-out", report)
    for mode, name in TOOLS.items():
        script = ROOT / f"scripts/studyo-{name}.py"
        call()
        call(*options)
        data = json.loads(report.read_bytes())
        assert data["tool"] == mode and len(data["shots"]) == (6 if mode == "drawer" else 2)
        assert set(data["modes"]) == {"1360x824", "960x660"}
        for info in data["modes"].values():
            for filename, digest in info["png_sha256"].items():
                assert hashlib.sha256((shots / filename).read_bytes()).hexdigest() == digest
        assert other.read_bytes() == b"keep"
        (shots / data["shots"][0]).write_bytes(b"previous")
        report.write_bytes(b"previous")
        for fault in ("checksum", "crc", "extra_stream", "second_header", "split_idat", "bad_filter",
                      "duplicate", "copy" if mode == "drawer" else "reopen"):
            call(*options, fault=fault, fail=True)
        for binary in (link, fifo, bad, "/dev/null"):
            call(binary=binary, fail=True)
        for target in (fifo, link, editor, repo / "docs/o.json", shots / "out.png", repo / "missing/../docs/o.json"):
            call("--shots-dir", shots, "--json-out", target, fail=True)
    for asset in (png, wav):
        old = asset.read_bytes()
        asset.write_bytes(b"corrupt")
        call(*options, fail=True)
        asset.write_bytes(old)
    old_png = png.read_bytes()
    idx_ihdr = struct.pack(">IIBBBBB", 3, 1, 2, 3, 0, 0, 0)
    idx_plte = bytes((255, 0, 0, 0, 255, 0))
    valid_idx = (b"\x89PNG\r\n\x1a\n" + make_chunk(b"IHDR", idx_ihdr) + make_chunk(b"PLTE", idx_plte)
                 + make_chunk(b"IDAT", zlib.compress(b"\x00\x13")) + make_chunk(b"IEND", b""))
    oob_idx = (b"\x89PNG\r\n\x1a\n" + make_chunk(b"IHDR", idx_ihdr) + make_chunk(b"PLTE", idx_plte)
               + make_chunk(b"IDAT", zlib.compress(b"\x00\x18")) + make_chunk(b"IEND", b""))
    try:
        png.write_bytes(valid_idx)
        call(*options)
        png.write_bytes(oob_idx)
        call(*options, fail=True)
    finally:
        png.write_bytes(old_png)
    shutil.move(repo / "tests/fixtures", editor.parent / "fixtures")
    call(*options)

    ui = load_module("studio_ui_check", ROOT / "scripts/studio_ui_check.py")
    original = ui.checks._write_bytes_atomic

    def fail_after_replace(path, data):
        original(path, data)
        if path == report and data == b"new":
            raise OSError("JSON eşitleme hatası")

    before = snapshot()
    with mock.patch.object(ui.checks, "_write_bytes_atomic", fail_after_replace):
        try:
            ui.publish({other: b"changed", shots / "new.png": b"new", report: b"new"})
        except OSError:
            assert snapshot() == before
        else:
            raise AssertionError("Yazım hatası bekleniyordu")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        driver(*sys.argv[2:])
    else:
        with tempfile.TemporaryDirectory() as tmp:
            regression(Path(tmp))
