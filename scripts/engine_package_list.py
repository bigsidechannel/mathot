"""Tek motor paketinin ortak dosya listesi.

Windows ZIP, Linux tar.gz ve macOS DMG aynı Studio, Player ve SDK sözleşmesini kullanır.
GPU test kiti ve örnek oyun ikilileri bu arşivlere girmez.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import sys

SDK_LIBRARIES = (
    "lib/libmathot.a",
    "lib/mathot.lib",
    "lib/libmathot.lib",
)
SDK_PREFIX_FILES = (
    "include/mathot/mathot.h",
    "lib/cmake/mathot/mathotTargets.cmake",
    "lib/cmake/mathot/mathotConfig.cmake",
    "lib/cmake/mathot/mathotConfigVersion.cmake",
    "share/mathot/VERSION",
    "share/mathot/third_party.md",
    "share/mathot/consumer/CMakeLists.txt",
    "share/mathot/consumer/main.c",
)
COMMON_PACKAGE_FILES = (
    "VERSION.txt",
    "README.txt",
    "LICENSES/third_party.md",
    "LICENSES/licenses/tomlc17.txt",
    "LICENSES/licenses/stb_image.txt",
    "LICENSES/licenses/stb_truetype.txt",
    "LICENSES/licenses/miniaudio.txt",
    "sdk/include/mathot/mathot.h",
    "sdk/lib/cmake/mathot/mathotTargets.cmake",
    "sdk/lib/cmake/mathot/mathotConfig.cmake",
    "sdk/lib/cmake/mathot/mathotConfigVersion.cmake",
    "sdk/share/mathot/VERSION",
    "sdk/share/mathot/third_party.md",
    "sdk/share/mathot/consumer/CMakeLists.txt",
    "sdk/share/mathot/consumer/main.c",
)
LINUX_PACKAGE_FILES = COMMON_PACKAGE_FILES + (
    "mathot-editor",
    "mathot-player",
    "editor.sh",
)
WINDOWS_PACKAGE_FILES = COMMON_PACKAGE_FILES + (
    "mathot-editor.exe",
    "mathot-player.exe",
    "SDL3.dll",
    "editor.bat",
    "LICENSES/licenses/SDL3.txt",
)
MACOS_PACKAGE_FILES = COMMON_PACKAGE_FILES + (
    "mathot-editor",
    "mathot-player",
    "editor.command",
)
LINUX_EXECUTABLES = ("mathot-editor", "mathot-player", "editor.sh")
MACOS_EXECUTABLES = ("mathot-editor", "mathot-player", "editor.command")
FORBIDDEN_BASENAMES = frozenset(
    {
        "mathot-arcade",
        "mathot-arcade.exe",
        "gpu-test.cmd",
        "CTestTestfile.cmake",
        "mathot-windows-gpu.zip",
        "mathot_device_test.exe",
    }
)


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _nonempty_file(path: Path) -> bool:
    return path.is_file() and not path.is_symlink() and path.stat().st_size > 0


def _reject_tree(root: Path, label: str) -> None:
    if root.is_symlink() or not root.is_dir():
        raise ValueError(f"{label} klasör değil veya sembolik bağlantı: {root}")
    for dirpath, dirnames, filenames in os.walk(root, followlinks=False):
        for name in (*dirnames, *filenames):
            path = Path(dirpath) / name
            if path.is_symlink():
                raise ValueError(f"{label} içinde sembolik bağlantı kabul edilmez: {path}")
            if name in FORBIDDEN_BASENAMES:
                raise ValueError(f"Motor paketine giremez ({label}): {path}")


def _sdk_libraries(prefix: Path) -> list[str]:
    return [rel for rel in SDK_LIBRARIES if _nonempty_file(prefix / rel)]


def _concrete_directory(path: Path, label: str) -> Path:
    """Üst dizin sembolik bağlantı olabilir; içeridekiler olamaz."""
    if path.is_symlink():
        resolved = path.resolve(strict=True)
        if not resolved.is_dir():
            raise ValueError(f"{label} klasör değil: {path}")
        return resolved
    if not path.exists() or not path.is_dir():
        raise ValueError(f"{label} bulunamadı veya klasör değil: {path}")
    return path


def resolve_sdk_prefix(raw: Path | str | None, default: Path) -> Path:
    """Kurulu SDK ön ekini doğrula. Boş argüman varsayılan dizine düşer."""
    if raw is None or (isinstance(raw, str) and not raw.strip()):
        prefix = default
    else:
        prefix = Path(raw)
    prefix = _concrete_directory(prefix, "SDK ön eki")
    _reject_tree(prefix, "SDK")
    missing = [rel for rel in SDK_PREFIX_FILES if not _nonempty_file(prefix / rel)]
    libs = _sdk_libraries(prefix)
    if missing or len(libs) != 1:
        found = ", ".join(libs) if libs else "yok"
        gap = ", ".join(missing) if missing else "yok"
        raise ValueError(f"SDK ön eki eksik veya birden fazla kitaplık içeriyor: eksik={gap} kitaplık={found}")
    return prefix


def stage_sdk(prefix: Path | str, destination: Path | str) -> None:
    """Doğrulanmış SDK ağacını paket içindeki sdk/ dizinine kopyala."""
    source = resolve_sdk_prefix(prefix, Path())
    dest = Path(destination)
    if dest.exists() or dest.is_symlink():
        raise ValueError(f"SDK hedefi zaten var: {dest}")
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.mkdir()
    for dirpath, dirnames, filenames in os.walk(source, followlinks=False):
        current = Path(dirpath)
        relative = current.relative_to(source)
        for name in dirnames:
            path = current / name
            if path.is_symlink() or name in FORBIDDEN_BASENAMES:
                raise ValueError(f"Motor paketine giremez (SDK): {path}")
            (dest / relative / name).mkdir()
        for name in filenames:
            path = current / name
            if path.is_symlink() or not path.is_file() or name in FORBIDDEN_BASENAMES:
                raise ValueError(f"Motor paketine giremez (SDK): {path}")
            target = dest / relative / name
            shutil.copy2(path, target)
            if target.is_symlink() or target.stat().st_size != path.stat().st_size:
                raise ValueError(f"SDK kopyası doğrulanamadı: {target}")


def assert_staged_package(stage: Path | str, platform: str) -> None:
    """Hazırlanmış paket kökünün ortak sözleşmeyi tuttuğunu denetle."""
    root = Path(stage)
    if platform not in ("linux", "windows", "macos"):
        raise ValueError(f"Bilinmeyen paket platformu: {platform}")
    _reject_tree(root, "Paket")
    required = {
        "linux": LINUX_PACKAGE_FILES,
        "windows": WINDOWS_PACKAGE_FILES,
        "macos": MACOS_PACKAGE_FILES,
    }[platform]
    missing = [rel for rel in required if not _nonempty_file(root / rel)]
    editor_data = root / "editor-data"
    if editor_data.is_symlink() or not editor_data.is_dir():
        missing.append("editor-data/")
    elif not any(path.is_file() and not path.is_symlink() for path in editor_data.rglob("*")):
        missing.append("editor-data/")
    libs = _sdk_libraries(root / "sdk")
    if len(libs) != 1:
        missing.append("sdk/lib/(tek mathot kitaplığı)")
    if missing:
        raise ValueError(f"Motor paketinde eksik öğeler: {', '.join(missing)}")
    if platform in ("linux", "macos"):
        executables = LINUX_EXECUTABLES if platform == "linux" else MACOS_EXECUTABLES
        for rel in executables:
            mode = (root / rel).stat().st_mode
            if mode & 0o111 == 0:
                raise ValueError(f"Çalıştırma izni eksik: {rel}")


def write_sdk_fixture(prefix: Path | str, *, library: str = "lib/libmathot.a") -> None:
    """Testler için sözleşmeyi tutan küçük SDK ağacı yazar."""
    if library not in SDK_LIBRARIES:
        raise ValueError(f"Desteklenmeyen SDK kitaplık yolu: {library}")
    root = Path(prefix)
    if root.exists() or root.is_symlink():
        raise ValueError(f"SDK fikstür dizini zaten var: {root}")
    files = {rel: f"fixture {rel}\n".encode("utf-8") for rel in SDK_PREFIX_FILES}
    files[library] = b"fixture-mathot-lib\n"
    for rel, data in files.items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    stage = sub.add_parser("stage-sdk")
    stage.add_argument("prefix")
    stage.add_argument("dest")

    check = sub.add_parser("assert-staged")
    check.add_argument("stage")
    check.add_argument("platform", choices=("linux", "windows", "macos"))

    fixture = sub.add_parser("write-fixture")
    fixture.add_argument("prefix")
    fixture.add_argument("--library", default="lib/libmathot.a")

    args = parser.parse_args(argv)
    try:
        if args.command == "stage-sdk":
            stage_sdk(args.prefix, args.dest)
        elif args.command == "assert-staged":
            assert_staged_package(args.stage, args.platform)
        else:
            write_sdk_fixture(args.prefix, library=args.library)
    except (ValueError, OSError) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
