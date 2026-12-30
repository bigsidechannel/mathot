#!/usr/bin/env python3
"""Package a Mathot WebAssembly build into an Itch.io-ready HTML5 zip archive.

Usage:
  python3 tools/package_wasm.py --build-dir build-wasm --app star_courier --out dist/wasm
"""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import shutil
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "scripts"
if str(SCRIPTS) not in sys.path:
    sys.path.insert(0, str(SCRIPTS))

INDEX_HTML = """<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>{title} — Mathot {version}</title>
  <style>
    * {{ box-sizing: border-box; }}
    html, body {{
      margin: 0; padding: 0; width: 100%; height: 100%;
      background: #0d1117; color: #e6edf3;
      font-family: system-ui, -apple-system, Segoe UI, Roboto, sans-serif;
      display: flex; flex-direction: column; align-items: center; justify-content: center;
      overflow: hidden;
    }}
    #frame {{
      display: flex; flex-direction: column; align-items: center; gap: 10px;
      max-width: 100vw; max-height: 100vh; padding: 12px;
    }}
    canvas {{
      border: 1px solid #30363d; border-radius: 8px;
      background: #0b1020; image-rendering: pixelated;
      max-width: 96vw; max-height: 82vh; width: 960px; height: 540px;
      box-shadow: 0 12px 32px rgba(0, 0, 0, 0.55);
    }}
    #hud {{ font-size: 13px; color: #8b949e; text-align: center; }}
  </style>
</head>
<body>
  <div id="frame">
    <canvas id="canvas" width="960" height="540" tabindex="0"></canvas>
    <div id="hud">{title} · Arrows/WASD: Move · Space: Jump · P: Pause · L: EN/TR · R: Restart</div>
  </div>
  <script>
    var Module = {{
      canvas: (function() {{ return document.getElementById('canvas'); }})(),
      print: function(t) {{ console.log(t); }},
      printErr: function(t) {{ console.error(t); }}
    }};
  </script>
  <script async src="{app}.js"></script>
</body>
</html>
"""


def read_version(repo_root: Path) -> str:
    ver = (repo_root / "VERSION").read_text(encoding="utf-8").strip()
    if not ver or "/" in ver or "\\" in ver or ".." in ver:
        raise ValueError(f"Invalid VERSION: {ver!r}")
    return ver


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def package_wasm(
    *,
    build_dir: Path,
    app: str,
    out_dir: Path,
    title: str = "Mathot 2D Showcase",
    repo_root: Path = ROOT,
) -> Path:
    ver = read_version(repo_root)
    js_path = build_dir / f"{app}.js"
    wasm_path = build_dir / f"{app}.wasm"
    if not js_path.is_file() or js_path.stat().st_size == 0:
        raise FileNotFoundError(f"Missing or empty JS output: {js_path}")
    if not wasm_path.is_file() or wasm_path.stat().st_size < 8:
        raise FileNotFoundError(f"Missing or invalid WASM output: {wasm_path}")
    if wasm_path.read_bytes()[:4] != b"\x00asm":
        raise ValueError(f"Invalid WebAssembly magic header in {wasm_path}")

    out_dir.mkdir(parents=True, exist_ok=True)
    archive_name = f"{app}-{ver}-wasm-itch.zip"
    archive_path = out_dir / archive_name
    sha_path = out_dir / f"{archive_name}.sha256"

    with tempfile.TemporaryDirectory(prefix="mathot_wasm_pkg_") as stage_str:
        stage = Path(stage_str)
        shutil.copy2(js_path, stage / f"{app}.js")
        shutil.copy2(wasm_path, stage / f"{app}.wasm")
        data_path = build_dir / f"{app}.data"
        if data_path.is_file():
            shutil.copy2(data_path, stage / f"{app}.data")

        (stage / "index.html").write_text(
            INDEX_HTML.format(title=title, version=ver, app=app),
            encoding="utf-8",
        )
        (stage / "VERSION.txt").write_text(
            f"app={app}\nmathot={ver}\ntarget=wasm32-emscripten-itch\n",
            encoding="utf-8",
        )
        (stage / "README.txt").write_text(
            f"{title} (Mathot {ver} WebAssembly / Itch.io HTML5 package)\n"
            f"Upload {archive_name} directly to Itch.io with 'This file will be played in the browser'.\n"
            f"Local test: python3 -m http.server 8000 (inside extracted folder).\n",
            encoding="utf-8",
        )

        # Include third-party notices if available
        third_party = repo_root / "third_party" / "README.md"
        if third_party.is_file():
            lic_dir = stage / "LICENSES"
            lic_dir.mkdir(exist_ok=True)
            shutil.copy2(third_party, lic_dir / "third_party.md")

        tmp_zip = out_dir / f".{archive_name}.tmp"
        with zipfile.ZipFile(tmp_zip, "w", compression=zipfile.ZIP_DEFLATED) as zf:
            for item in sorted(stage.rglob("*")):
                if item.is_file():
                    zf.write(item, item.relative_to(stage).as_posix())
        tmp_zip.replace(archive_path)

    digest = sha256_file(archive_path)
    sha_path.write_text(f"{digest}  {archive_name}\n", encoding="utf-8")
    return archive_path


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Package a Mathot WebAssembly build for Itch.io.")
    parser.add_argument("--build-dir", type=Path, required=True, help="Directory containing <app>.js and <app>.wasm")
    parser.add_argument("--app", default="star_courier", help="Emscripten output stem (default: star_courier)")
    parser.add_argument("--title", default="Star Courier", help="HTML page title")
    parser.add_argument("--out", type=Path, required=True, help="Output directory for the zip archive")
    args = parser.parse_args(argv)
    try:
        archive = package_wasm(
            build_dir=args.build_dir.resolve(),
            app=args.app,
            out_dir=args.out.resolve(),
            title=args.title,
        )
    except Exception as exc:
        sys.stderr.write(f"Error: {exc}\n")
        return 1
    print(f"wasm_package_ok archive={archive.name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
