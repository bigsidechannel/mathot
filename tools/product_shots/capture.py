#!/usr/bin/env python3
"""D17.10: capture real Studio product screenshots and record their source.

Usage (inside a display + Vulkan session, for example Xvfb + Openbox):

    python3 tools/product_shots/capture.py BUILD_DIR OUT_DIR

BUILD_DIR is a configured and built GPU build tree (`mathot-editor` target).
The script builds `BUILD_DIR/mathot-shots` (a copy of the editor that wraps
`studio_check_hub`, see `studio_flow_capture.c`), runs it at 1360x824 and
960x660 with a fresh data/config directory, and writes
`OUT_DIR/{normal,compact}/*.png` plus `OUT_DIR/product-shots.json`.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SIZES = {"normal": (1360, 824), "compact": (960, 660)}
NAMES = ("hub", "empty", "variables", "hud")
SHOT_RE = re.compile(
    r"shot=(\w+) size=(\d+)x(\d+) ui=([\d.]+) clipped=(\d+) overflow=(\d+) "
    r"nodes=(\d+) vars=(\d+) binds=(\d+) preview=(.*)")


def build_wrapper(build: Path) -> Path:
    cc_db = json.loads((build / "compile_commands.json").read_text())
    entry = next(e for e in cc_db if e["file"].endswith("/apps/studio/editor.c"))
    cmd = shlex.split(entry["command"])
    obj = build / "studio_flow_capture.o"
    cmd[cmd.index("-o") + 1] = str(obj)
    cmd[cmd.index("-c") + 1] = str(ROOT / "tools/product_shots/studio_flow_capture.c")
    subprocess.run(cmd, cwd=build, check=True)
    steps = subprocess.check_output(
        ["ninja", "-C", str(build), "-t", "commands", "mathot-editor"], text=True
    ).splitlines()
    link = next(c for c in reversed(steps) if " -o mathot-editor " in c)
    link = link.replace(
        " -o mathot-editor ",
        f" -Wl,--wrap=studio_check_hub {obj} -o mathot-shots ")
    subprocess.run(link, cwd=build, shell=True, check=True)
    return build / "mathot-shots"


def png_size(path: Path) -> tuple[int, int]:
    head = path.read_bytes()[:24]
    if head[:8] != b"\x89PNG\r\n\x1a\n" or head[12:16] != b"IHDR":
        raise SystemExit(f"{path}: not a PNG")
    return struct.unpack(">II", head[16:24])


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    build = Path(sys.argv[1]).resolve()
    out = Path(sys.argv[2]).resolve()
    tool = build_wrapper(build)
    commit = subprocess.check_output(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    manifest = {
        "schema": "mathot-product-shots-v1",
        "mathot_version": (ROOT / "VERSION").read_text().strip(),
        "source_commit": commit,
        "flow": "Hub -> Empty 2D template -> close project -> Hub -> "
                "built-in sample -> Systems Variables -> HUD Bindings",
        "empty_template": "empty_2d (catalog index 0, 0 nodes)",
        "sample_project": "built-in sample scene loaded from the standalone "
                          "Hub (7 nodes, 1 variable, 1 HUD binding)",
        "renderer": os.environ.get("MATHOT_SHOT_RENDERER", "unspecified"),
        "shots": [],
    }
    for label, (width, height) in SIZES.items():
        folder = out / label
        folder.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as home:
            env = dict(os.environ, XDG_DATA_HOME=home, XDG_CONFIG_HOME=home)
            run = subprocess.run(
                [str(tool), "--test-hub", str(folder), label],
                env=env, capture_output=True, text=True, check=False)
        (folder / "session.log").write_text(run.stdout + run.stderr)
        if run.returncode != 0:
            print(run.stdout[-2000:], run.stderr[-2000:])
            return 1
        found = {}
        for line in run.stdout.splitlines():
            m = SHOT_RE.match(line)
            if m:
                found[m.group(1)] = m
        for name in NAMES:
            m = found.get(name)
            if m is None:
                print(f"missing shot {name} ({label})")
                return 1
            png = folder / f"{name}.png"
            size = png_size(png)
            if size != (width, height) or (int(m.group(2)), int(m.group(3))) != size:
                print(f"{png}: unexpected size {size}")
                return 1
            manifest["shots"].append({
                "name": f"{name}-{width}x{height}.png",
                "window": f"{width}x{height}",
                "ui_scale": float(m.group(4)),
                "clipped": int(m.group(5)),
                "overflow": int(m.group(6)),
                "nodes": int(m.group(7)),
                "variables": int(m.group(8)),
                "hud_bindings": int(m.group(9)),
                "hud_preview": m.group(10).strip(),
                "sha256": hashlib.sha256(png.read_bytes()).hexdigest(),
            })
    (out / "product-shots.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
