"""Unit tests for tools/package_wasm.py (Itch.io WebAssembly packager)."""
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
PACK = ROOT / "tools" / "package_wasm.py"


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="mathot_wasm_test_") as tmp_str:
        tmp = Path(tmp_str)
        build_dir = tmp / "build"
        out_dir = tmp / "dist"
        build_dir.mkdir()

        # 1. Reject missing wasm
        r_miss = subprocess.run(
            [sys.executable, str(PACK), "--build-dir", str(build_dir), "--app", "demo", "--out", str(out_dir)],
            capture_output=True,
            text=True,
        )
        assert r_miss.returncode != 0, "expected failure on missing files"

        # 2. Reject invalid wasm magic header
        (build_dir / "demo.js").write_text("console.log('demo');\n", encoding="utf-8")
        (build_dir / "demo.wasm").write_bytes(b"NOT_WASM_HEADER")
        r_bad = subprocess.run(
            [sys.executable, str(PACK), "--build-dir", str(build_dir), "--app", "demo", "--out", str(out_dir)],
            capture_output=True,
            text=True,
        )
        assert r_bad.returncode != 0 and "magic" in r_bad.stderr.lower(), r_bad.stderr

        # 3. Valid WebAssembly module header (\0asm\x01\0\0\0)
        (build_dir / "demo.wasm").write_bytes(b"\x00asm\x01\x00\x00\x00")
        r_ok = subprocess.run(
            [sys.executable, str(PACK), "--build-dir", str(build_dir), "--app", "demo", "--title", "Demo 2D", "--out", str(out_dir)],
            capture_output=True,
            text=True,
        )
        assert r_ok.returncode == 0 and "wasm_package_ok" in r_ok.stdout, r_ok.stdout + r_ok.stderr

        ver = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
        archive = out_dir / f"demo-{ver}-wasm-itch.zip"
        sha = out_dir / f"demo-{ver}-wasm-itch.zip.sha256"
        assert archive.is_file() and sha.is_file()
        with zipfile.ZipFile(archive, "r") as zf:
            names = set(zf.namelist())
            for req in ("index.html", "demo.js", "demo.wasm", "VERSION.txt", "README.txt"):
                assert req in names, f"missing {req} in {names}"
            html = zf.read("index.html").decode("utf-8")
            assert 'src="demo.js"' in html and "Demo 2D" in html

    print("wasm_package_test_ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
