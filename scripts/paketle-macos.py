"""macOS arm64 için tek motor paketi: Studio, Player ve SDK.

GPU test kiti bu arşive girmez. DMG yalnız macOS üzerinde hdiutil ile yazılır.
--stage-only paketi dizine bırakır; Linux'ta sözleşme testi için yeterlidir.
"""
from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import plistlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile

from engine_package_list import assert_staged_package, resolve_sdk_prefix, stage_sdk
from package_notices import stage_notices

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
MH_MAGIC_64 = 0xFEEDFACF
CPU_TYPE_ARM64 = 0x0100000C
MH_EXECUTE = 2
SYSTEM_PREFIXES = ("/usr/lib/", "/System/")
EDITOR_COMMAND = """#!/bin/sh
case "${1-}" in
  --new-project|--project)
    case "${2-}" in
      ""|/*) ;;
      *)
        option=$1
        project=$PWD/$2
        shift 2
        set -- "$option" "$project" "$@"
        ;;
    esac
    ;;
  /*) ;;
  *.[mM][tT][pP][rR][oO][jJ]) [ "$#" -ne 1 ] || set -- "$PWD/$1" ;;
esac
CDPATH='' cd "$(dirname "$0")" || exit 1
exec ./mathot-editor "$@"
"""


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _require_dir(raw: Path | str, label: str) -> Path:
    path = Path(raw)
    if path.is_symlink() or not path.is_dir():
        raise ValueError(f"{label} klasör değil veya sembolik bağlantı: {path}")
    return path


def _validate_arm64_executable(path: Path, label: str) -> None:
    if path.is_symlink() or not path.is_file() or path.stat().st_size < 32:
        raise ValueError(f"{label} arm64 Mach-O yürütülebilir dosyası değil: {path}")
    magic, cputype, _subtype, filetype = struct.unpack_from("<IiiI", path.read_bytes()[:16])
    if magic != MH_MAGIC_64 or cputype != CPU_TYPE_ARM64 or filetype != MH_EXECUTE:
        raise ValueError(f"{label} arm64 Mach-O yürütülebilir dosyası değil: {path}")


def _readme(version: str) -> str:
    return (
        f"Mathot {version} engine package (macOS arm64)\n"
        "- editor.command: Studio. Keep editor-data beside the executables.\n"
        "- ./mathot-player --project <project>: play a saved project.\n"
        "- sdk/: C23 SDK. Point CMAKE_PREFIX_PATH at this sdk directory.\n"
        "The GPU test kit is not included.\n"
    )


def _otool_deps(path: Path) -> list[str]:
    if shutil.which("otool") is None:
        return []
    proc = subprocess.run(
        ["otool", "-L", os.fspath(path)],
        check=False,
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        return []
    deps = []
    for line in proc.stdout.splitlines()[1:]:
        token = line.strip().split(" (", 1)[0].strip()
        if not token.startswith("/") or token.startswith(SYSTEM_PREFIXES):
            continue
        deps.append(token)
    return deps


def _bundle_dylibs(stage: Path, binaries: list[Path]) -> None:
    if shutil.which("otool") is None or shutil.which("install_name_tool") is None:
        return
    found: list[str] = []
    seen: set[str] = set()
    pending = list(binaries)
    while pending:
        current = pending.pop()
        for dep in _otool_deps(current):
            if dep in seen or not Path(dep).is_file():
                continue
            seen.add(dep)
            found.append(dep)
            pending.append(Path(dep))
    if not found:
        return
    lib_dir = stage / "lib"
    lib_dir.mkdir()
    copied: dict[str, str] = {}
    for dep in found:
        name = Path(dep).name
        if name in copied:
            raise ValueError(f"Aynı ada sahip iki dinamik kitaplık: {name}")
        target = lib_dir / name
        shutil.copy2(dep, target)
        copied[dep] = f"@rpath/{name}"
        subprocess.run(
            ["install_name_tool", "-id", f"@rpath/{name}", os.fspath(target)],
            check=True,
        )
    for path in (*binaries, *(lib_dir / Path(dep).name for dep in found)):
        for old, new in copied.items():
            subprocess.run(
                ["install_name_tool", "-change", old, new, os.fspath(path)],
                check=False,
            )
        rpath = "@executable_path/lib" if path.parent == stage else "@loader_path"
        subprocess.run(["install_name_tool", "-add_rpath", rpath, os.fspath(path)], check=True)


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(65536), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _mount_points(dmg: Path) -> list[str]:
    proc = subprocess.run(
        ["hdiutil", "attach", "-nobrowse", "-readonly", "-plist", os.fspath(dmg)],
        check=True,
        capture_output=True,
    )
    payload = plistlib.loads(proc.stdout)
    points = []
    for entity in payload.get("system-entities", []):
        point = entity.get("mount-point")
        if isinstance(point, str) and point:
            points.append(point)
    if not points:
        raise ValueError(f"DMG bağlandı ama bağlama noktası yok: {dmg}")
    return points


def _verify_dmg(dmg: Path, package_name: str) -> None:
    points = _mount_points(dmg)
    try:
        root = Path(points[0]) / package_name
        assert_staged_package(root, "macos")
        for binary in ("mathot-editor", "mathot-player"):
            _validate_arm64_executable(root / binary, binary)
    finally:
        for point in points:
            subprocess.run(["hdiutil", "detach", point], check=False)


def package_macos(
    build_dir: Path | str,
    out_dir: Path | str,
    *,
    root: Path | str | None = None,
    sdk_prefix: Path | str | None = None,
    stage_only: bool = False,
) -> Path:
    if root is None:
        root_path = Path(__file__).resolve().parents[1]
    else:
        root_path = _require_dir(root, "Kök dizin")
    version = (root_path / "VERSION").read_text(encoding="utf-8").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")
    build = _require_dir(build_dir, "Derleme dizini")
    editor = build / "mathot-editor"
    player = build / "mathot-player"
    _validate_arm64_executable(editor, "mathot-editor")
    _validate_arm64_executable(player, "mathot-player")
    assets = build / "editor-data"
    if assets.is_symlink() or not assets.is_dir():
        raise ValueError(f"editor-data eksik: {assets}")
    if not any(path.is_file() and not path.is_symlink() for path in assets.rglob("*")):
        raise ValueError(f"editor-data içinde dosya yok: {assets}")
    sdk = resolve_sdk_prefix(sdk_prefix, build / "sdk")
    out = Path(out_dir)
    if out.is_symlink() or (out.exists() and not out.is_dir()):
        raise ValueError(f"Çıktı yolu bir klasör değil veya sembolik bağlantı: {out}")
    out.mkdir(parents=True, exist_ok=True)

    package_name = f"mathot-{version}-Apps-macOS-arm64"
    archive = out / f"{package_name}.dmg"
    sha_path = out / f"{package_name}.dmg.sha256"
    if stage_only:
        stage_root = out / package_name
        if stage_root.exists() or stage_root.is_symlink():
            raise ValueError(f"Hazır paket dizini zaten var: {stage_root}")
        _fill_stage(stage_root, root_path, version, editor, player, assets, sdk)
        print(f"MACOS_ENGINE_STAGE_OK {stage_root}")
        return stage_root

    if shutil.which("hdiutil") is None:
        raise ValueError("hdiutil yok. DMG yalnız macOS üzerinde üretilir.")
    tmp_dmg = out / f".{archive.name}.partial"
    try:
        with tempfile.TemporaryDirectory(prefix=f".{package_name}-", dir=out) as tmp:
            parent = Path(tmp)
            stage_root = parent / package_name
            _fill_stage(stage_root, root_path, version, editor, player, assets, sdk)
            subprocess.run(
                [
                    "hdiutil", "create",
                    "-volname", f"Mathot {version}",
                    "-srcfolder", os.fspath(parent),
                    "-ov", "-format", "UDZO",
                    os.fspath(tmp_dmg),
                ],
                check=True,
            )
        _verify_dmg(tmp_dmg, package_name)
        os.replace(tmp_dmg, archive)
        tmp_dmg = None
    finally:
        if tmp_dmg is not None:
            tmp_dmg.unlink(missing_ok=True)
    digest = _sha256(archive)
    sha_path.write_text(f"{digest}  {archive.name}\n", encoding="utf-8")
    print(f"MACOS_ENGINE_PACKAGE_OK {archive}")
    print(f"MACOS_ENGINE_SHA256 {digest}")
    return archive


def _fill_stage(
    stage: Path,
    root: Path,
    version: str,
    editor: Path,
    player: Path,
    assets: Path,
    sdk: Path,
) -> None:
    stage.mkdir()
    shutil.copy2(editor, stage / "mathot-editor")
    shutil.copy2(player, stage / "mathot-player")
    for name in ("mathot-editor", "mathot-player"):
        (stage / name).chmod(0o755)
    shutil.copytree(assets, stage / "editor-data")
    stage_sdk(sdk, stage / "sdk")
    _bundle_dylibs(stage, [stage / "mathot-editor", stage / "mathot-player"])
    (stage / "VERSION.txt").write_text(
        f"app=mathot-editor\nmathot={version}\ntarget=macos-arm64\n",
        encoding="utf-8",
    )
    command = stage / "editor.command"
    command.write_text(EDITOR_COMMAND, encoding="utf-8")
    command.chmod(0o755)
    (stage / "README.txt").write_text(_readme(version), encoding="utf-8")
    stage_notices(root, stage)
    assert_staged_package(stage, "macos")
    audit = subprocess.run(
        [
            sys.executable,
            str(root / "scripts" / "lisans-kontrol.py"),
            "--package", os.fspath(stage),
            "--kind", "macos-apps",
            "--root", os.fspath(root),
        ],
        check=False,
        capture_output=True,
        text=True,
    )
    if audit.returncode != 0:
        detail = (audit.stderr or audit.stdout).strip()
        raise ValueError(f"macOS paket lisansı geçmedi: {detail}")
    print(audit.stdout.strip())


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--root", default=None)
    parser.add_argument("--sdk-prefix", default=None)
    parser.add_argument("--stage-only", action="store_true")
    args = parser.parse_args(argv)
    try:
        package_macos(
            args.build_dir,
            args.out,
            root=args.root,
            sdk_prefix=args.sdk_prefix,
            stage_only=args.stage_only,
        )
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
