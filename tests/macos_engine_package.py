"""macOS motor paketinin dizin sözleşmesi. DMG yalnız macOS koşucusundadır."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from engine_package_list import write_sdk_fixture  # noqa: E402

PACK = ROOT / "scripts" / "paketle-macos.py"


def arm64_macho() -> bytes:
    return struct.pack("<IiiIIIII", 0xFEEDFACF, 0x0100000C, 0, 2, 0, 0, 0, 0)


def fill_build(build: Path) -> None:
    build.mkdir()
    (build / "mathot-editor").write_bytes(arm64_macho())
    (build / "mathot-player").write_bytes(arm64_macho())
    (build / "mathot-editor").chmod(0o755)
    (build / "mathot-player").chmod(0o755)
    (build / "editor-data").mkdir()
    (build / "editor-data" / "sample.dat").write_bytes(b"ed")
    write_sdk_fixture(build / "sdk")


def run(args: list[str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(PACK), *args],
        check=False,
        capture_output=True,
        text=True,
        timeout=30,
    )


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp_name:
        tmp = Path(tmp_name)
        build = tmp / "build"
        fill_build(build)
        out = tmp / "out"
        done = run([
            "--build-dir", str(build),
            "--sdk-prefix", str(build / "sdk"),
            "--out", str(out),
            "--root", str(ROOT),
            "--stage-only",
        ])
        if done.returncode != 0 or "MACOS_ENGINE_STAGE_OK" not in done.stdout:
            raise SystemExit(done.stderr or done.stdout)
        if "LICENSE_AUDIT_OK kind=macos-apps" not in done.stdout:
            raise SystemExit(done.stdout)
        stage = next(out.glob("mathot-*-Apps-macOS-arm64"))
        for rel in (
            "mathot-editor",
            "mathot-player",
            "editor.command",
            "editor-data/sample.dat",
            "sdk/include/mathot/mathot.h",
            "sdk/lib/libmathot.a",
            "README.txt",
            "VERSION.txt",
        ):
            if not (stage / rel).is_file():
                raise SystemExit(f"eksik: {rel}")
        version = (stage / "VERSION.txt").read_text(encoding="utf-8")
        if "target=macos-arm64" not in version:
            raise SystemExit(version)
        elf = tmp / "elf-build"
        fill_build(elf)
        (elf / "mathot-editor").write_bytes(b"\x7fELF" + b"\x00" * 64)
        (elf / "mathot-editor").chmod(0o755)
        rejected = run([
            "--build-dir", str(elf),
            "--out", str(tmp / "elf-out"),
            "--root", str(ROOT),
            "--stage-only",
        ])
        if rejected.returncode == 0:
            raise SystemExit("ELF ikilisi macOS paketine girdi")
    print("MACOS_ENGINE_PACKAGE_TEST_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
