"""Windows x64 için tek motor paketi: Studio, Player ve SDK.

GPU test kiti bu arşive girmez. SDK, çapraz derleme dizinindeki sdk/
kurulumundan veya --sdk-prefix ile verilen ön ekten alınır.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile
import zipfile

from engine_package_list import (
    SDK_LIBRARIES,
    assert_staged_package,
    resolve_sdk_prefix,
    stage_sdk,
)
from package_notices import stage_notices

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
REQUIRED_ENTRIES = (
    "editor.bat",
    "mathot-editor.exe",
    "mathot-player.exe",
    "SDL3.dll",
    "VERSION.txt",
    "LICENSES/third_party.md",
    "LICENSES/licenses/tomlc17.txt",
    "LICENSES/licenses/stb_image.txt",
    "LICENSES/licenses/stb_truetype.txt",
    "LICENSES/licenses/miniaudio.txt",
    "LICENSES/licenses/SDL3.txt",
    "README.txt",
    "sdk/include/mathot/mathot.h",
    "sdk/lib/cmake/mathot/mathotTargets.cmake",
    "sdk/lib/cmake/mathot/mathotConfig.cmake",
    "sdk/lib/cmake/mathot/mathotConfigVersion.cmake",
    "sdk/share/mathot/VERSION",
    "sdk/share/mathot/third_party.md",
    "sdk/share/mathot/consumer/CMakeLists.txt",
    "sdk/share/mathot/consumer/main.c",
)
EDITOR_BAT = (
    "@echo off\r\n"
    "setlocal\r\n"
    'set "DIR=%~dp0"\r\n'
    'if not exist "%DIR%SDL3.dll" (\r\n'
    "  echo Hata: SDL3.dll eksik. Arsivi eksiksiz acin.\r\n"
    "  exit /b 3\r\n"
    ")\r\n"
    'if not exist "%DIR%editor-data" (\r\n'
    "  echo Hata: editor-data klasoru eksik. Arsivi eksiksiz acin.\r\n"
    "  exit /b 4\r\n"
    ")\r\n"
    'cd /d "%DIR%"\r\n'
    '"%DIR%mathot-editor.exe" %*\r\n'
)


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _require_nonempty_path(raw: Path | str, label: str) -> Path:
    text = os.fspath(raw)
    if not isinstance(text, str) or "\x00" in text or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    return Path(text)


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def validate_pe_binary(path: Path, label: str) -> None:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists() or not path.is_file():
        raise ValueError(f"{label} bulunamadı veya normal dosya değil: {path}")
    size = path.stat().st_size
    if size < 68:
        raise ValueError(f"{label} geçerli bir PE ikilisi değil (çok küçük): {path}")
    with path.open("rb") as fp:
        header = fp.read(64)
        if len(header) < 64 or header[:2] != b"MZ":
            raise ValueError(f"{label} geçerli bir PE ikilisi değil (MZ imzası yok): {path}")
        (pe_offset,) = struct.unpack_from("<I", header, 0x3C)
        if pe_offset < 64 or pe_offset > size - 6:
            raise ValueError(f"{label} geçerli bir PE ikilisi değil (bozuk PE ofseti): {path}")
        fp.seek(pe_offset)
        if fp.read(4) != b"PE\x00\x00":
            raise ValueError(f"{label} geçerli bir PE ikilisi değil (PE imzası yok): {path}")


def _validate_regular_nonempty_file(path: Path, label: str) -> None:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists() or not path.is_file() or path.stat().st_size <= 0:
        raise ValueError(f"{label} eksik, boş veya normal dosya değil: {path}")


def _readme(version: str) -> str:
    return (
        f"Mathot {version} engine package (Windows x64)\n"
        "- editor.bat: Studio. Keep editor-data beside the executables.\n"
        "- mathot-player.exe --project <project>: play a saved project.\n"
        "- sdk/: C23 SDK. Point CMAKE_PREFIX_PATH at this sdk directory.\n"
        "The GPU test kit is not included.\n"
    )


def package_windows_editor(
    cross_dir: Path | str,
    sdl_dll: Path | str,
    out_dir: Path | str,
    *,
    root: Path | str | None = None,
    sdk_prefix: Path | str | None = None,
) -> Path:
    if root is None:
        root_path = Path(__file__).resolve().parents[1]
    else:
        root_path = _require_nonempty_path(root, "Kök dizin")
    if not root_path.exists() or not root_path.is_dir():
        raise ValueError(f"Kök dizin bulunamadı veya klasör değil: {root_path}")

    version_file = root_path / "VERSION"
    _validate_regular_nonempty_file(version_file, "VERSION")
    version = version_file.read_text(encoding="utf-8").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    assets_dir = root_path / "assets" / "editor"
    if assets_dir.is_symlink() or not assets_dir.exists() or not assets_dir.is_dir():
        raise ValueError(f"assets/editor eksik, klasör değil veya sembolik bağlantı: {assets_dir}")
    has_asset_file = False
    for entry in assets_dir.rglob("*"):
        if entry.is_symlink():
            raise ValueError(f"assets/editor içinde sembolik bağlantı kabul edilmez: {entry}")
        if entry.is_file():
            has_asset_file = True
    if not has_asset_file:
        raise ValueError(f"assets/editor içinde dosya yok: {assets_dir}")

    cross_path = _require_nonempty_path(cross_dir, "Çapraz derleme dizini")
    if not cross_path.exists() or not cross_path.is_dir():
        raise ValueError(f"Çapraz derleme dizini bulunamadı veya klasör değil: {cross_path}")

    editor_exe = cross_path / "mathot-editor.exe"
    player_exe = cross_path / "mathot-player.exe"
    sdl_path = _require_nonempty_path(sdl_dll, "SDL3.dll")
    validate_pe_binary(editor_exe, "mathot-editor.exe")
    validate_pe_binary(player_exe, "mathot-player.exe")
    validate_pe_binary(sdl_path, "SDL3.dll")
    sdk_root = resolve_sdk_prefix(sdk_prefix, cross_path / "sdk")
    input_paths = {editor_exe.resolve(), player_exe.resolve(), sdl_path.resolve()}
    if len(input_paths) != 3:
        raise ValueError("mathot-editor.exe, mathot-player.exe ve SDL3.dll birbirinden farklı dosyalar olmalı.")

    out_raw = _require_nonempty_path(out_dir, "Çıktı dizini")
    if out_raw.is_symlink() or (out_raw.exists() and not out_raw.is_dir()):
        raise ValueError(f"Çıktı yolu bir klasör değil veya sembolik bağlantı: {out_raw}")

    out_resolved = out_raw.resolve()
    assets_resolved = assets_dir.resolve()
    if out_resolved == assets_resolved or out_resolved.is_relative_to(assets_resolved):
        raise ValueError(f"Çıktı dizini assets/editor içinde olamaz: {out_resolved}")

    pkg_name = f"mathot-{version}-Apps-Windows-x86_64"
    archive = out_resolved / f"{pkg_name}.zip"
    sha_path = out_resolved / f"{archive.name}.sha256"
    for target, label in ((archive, "Hedef arşiv"), (sha_path, "Hedef SHA-256 dosyası")):
        if target.is_symlink() or target.is_dir():
            raise ValueError(f"{label} yolu geçersiz (klasör veya sembolik bağlantı): {target}")
        if target.resolve() in input_paths:
            raise ValueError(f"{label} girdi ikilisi üzerine yazamaz: {target}")

    out_resolved.mkdir(parents=True, exist_ok=True)
    tmp_zip: Path | None = None
    tmp_sha: Path | None = None
    try:
        with tempfile.TemporaryDirectory(prefix=f".{pkg_name}-stage-", dir=out_resolved) as tmp_dir:
            tmp_root = Path(tmp_dir)
            stage = tmp_root / pkg_name
            stage.mkdir(parents=True)

            shutil.copy2(editor_exe, stage / "mathot-editor.exe")
            shutil.copy2(player_exe, stage / "mathot-player.exe")
            shutil.copy2(sdl_path, stage / "SDL3.dll")
            shutil.copytree(assets_dir, stage / "editor-data")
            stage_sdk(sdk_root, stage / "sdk")

            stage_notices(root_path, stage)

            (stage / "VERSION.txt").write_text(
                f"app=mathot-editor\nmathot={version}\ntarget=windows-x86_64\n",
                encoding="utf-8",
                newline="\n",
            )
            with (stage / "editor.bat").open("w", encoding="utf-8", newline="") as fp:
                fp.write(EDITOR_BAT)
            (stage / "README.txt").write_text(_readme(version), encoding="utf-8", newline="\n")
            assert_staged_package(stage, "windows")

            with tempfile.NamedTemporaryFile(
                prefix=f".{archive.name}.tmp.", dir=out_resolved, delete=False
            ) as zf_tmp:
                tmp_zip = Path(zf_tmp.name)

            with zipfile.ZipFile(tmp_zip, "w", zipfile.ZIP_DEFLATED) as zf:
                for item in sorted(stage.rglob("*")):
                    zf.write(item, item.relative_to(tmp_root).as_posix())

            with tmp_zip.open("r+b") as fp:
                os.fsync(fp.fileno())

            with zipfile.ZipFile(tmp_zip, "r") as zf:
                bad_entry = zf.testzip()
                if bad_entry is not None:
                    raise ValueError(f"Üretilen ZIP arşivi bozuk: {bad_entry}")
                names = set(zf.namelist())
                missing = [rel for rel in REQUIRED_ENTRIES if f"{pkg_name}/{rel}" not in names]
                libs = [rel for rel in SDK_LIBRARIES if f"{pkg_name}/sdk/{rel}" in names]
                if len(libs) != 1:
                    missing.append("sdk/lib/(tek mathot kitaplığı)")
                leaked = [
                    name
                    for name in names
                    if name.rsplit("/", 1)[-1]
                    in {
                        "mathot-arcade",
                        "mathot-arcade.exe",
                        "gpu-test.cmd",
                        "CTestTestfile.cmake",
                        "mathot-windows-gpu.zip",
                        "mathot_device_test.exe",
                    }
                ]
                if missing or leaked:
                    raise ValueError(
                        "Üretilen ZIP arşivinde eksik veya yasak öğeler: "
                        f"eksik={', '.join(missing) or 'yok'} yasak={', '.join(leaked) or 'yok'}"
                    )

            digest = sha256_file(tmp_zip)
            with tempfile.NamedTemporaryFile(
                prefix=f".{sha_path.name}.tmp.",
                dir=out_resolved,
                delete=False,
                mode="w",
                encoding="utf-8",
                newline="\n",
            ) as sha_tmp:
                tmp_sha = Path(sha_tmp.name)
                sha_tmp.write(f"{digest}  {archive.name}\n")
                sha_tmp.flush()
                os.fsync(sha_tmp.fileno())

            os.replace(tmp_zip, archive)
            tmp_zip = None
            os.replace(tmp_sha, sha_path)
            tmp_sha = None
    finally:
        for leftover in (tmp_zip, tmp_sha):
            if leftover is not None:
                try:
                    leftover.unlink(missing_ok=True)
                except OSError:
                    pass

    print(f"WIN_EDITOR_APP_OK {archive}")
    return archive


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("--cross-dir", required=True)
    parser.add_argument("--sdl-dll", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--root", default=None)
    parser.add_argument("--sdk-prefix", default=None)
    args = parser.parse_args(argv)
    try:
        package_windows_editor(
            args.cross_dir,
            args.sdl_dll,
            args.out,
            root=args.root,
            sdk_prefix=args.sdk_prefix,
        )
    except (ValueError, OSError) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
