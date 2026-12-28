"""Kullanıcı projesini Linux veya Windows için bağımsız çalıştırılabilir paketle."""
import argparse
import hashlib
from pathlib import Path
import shutil
import stat
import tarfile
import zipfile


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def build_package(args: argparse.Namespace) -> Path:
    root = Path(__file__).resolve().parents[1]
    version = (root / "VERSION").read_text(encoding="utf-8").strip()
    proj_dir = Path(args.project).resolve()
    if not (proj_dir / "project.mtproj").exists():
        raise SystemExit(f"Hata: {proj_dir} içinde project.mtproj bulunamadı.")

    out_dir = Path(args.out).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    pkg_name = f"{args.name}-{version}-{args.target}-x86_64"
    stage = out_dir / pkg_name
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)

    player_bin = Path(args.player).resolve()
    if not player_bin.exists():
        raise SystemExit(f"Hata: Oyuncu ikilisi bulunamadı: {player_bin}")
    dst_bin = stage / player_bin.name
    shutil.copy2(player_bin, dst_bin)

    editor_data = Path(args.editor_data).resolve()
    if not editor_data.is_dir():
        raise SystemExit(f"Hata: editor-data dizini bulunamadı: {editor_data}")
    shutil.copytree(editor_data, stage / "editor-data")

    editor_state = (".mtscene.selection", ".mtscene.autosave")

    def skip_editor_state(directory: str, names: list[str]) -> list[str]:
        folder = Path(directory)
        if not folder.is_relative_to(proj_dir / "scenes"):
            return []
        return [name for name in names
                if name.endswith(editor_state) and (folder / name).is_file()]

    shutil.copytree(proj_dir, stage / "project", ignore=skip_editor_state)

    lic_dir = stage / "LICENSES"
    lic_dir.mkdir()
    if (root / "LICENSE").exists():
        shutil.copy2(root / "LICENSE", lic_dir / "LICENSE")
    shutil.copy2(root / "third_party/README.md", lic_dir / "third_party.md")

    (stage / "VERSION.txt").write_text(
        f"game={args.name}\nmathot={version}\ntarget={args.target}\n",
        encoding="utf-8",
    )

    if args.target == "linux":
        launcher = stage / "oyna.sh"
        launcher.write_text(
            "#!/usr/bin/env sh\n"
            "set -eu\n"
            'DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"\n'
            'if [ ! -x "$DIR/mathot-player" ]; then\n'
            '  echo "Hata: mathot-player eksik. Paketi eksiksiz açın." >&2\n'
            "  exit 2\n"
            "fi\n"
            'if [ ! -d "$DIR/editor-data" ] || [ ! -f "$DIR/project/project.mtproj" ]; then\n'
            '  echo "Hata: editor-data veya project/project.mtproj eksik. Arşivi eksiksiz açın." >&2\n'
            "  exit 3\n"
            "fi\n"
            'if command -v ldd >/dev/null 2>&1; then\n'
            '  MISSING="$(ldd "$DIR/mathot-player" 2>/dev/null | grep "not found" || true)"\n'
            '  if [ -n "$MISSING" ]; then\n'
            '    echo "Hata: Eksik sistem kitaplıkları:" >&2\n'
            '    echo "$MISSING" >&2\n'
            '    echo "Çözüm: SDL3 ve Vulkan yükleyicisini (vulkan-loader) kurun." >&2\n'
            "    exit 4\n"
            "  fi\n"
            "fi\n"
            'cd "$DIR"\n'
            'exec ./mathot-player --project "$DIR/project" "$@"\n',
            encoding="utf-8",
        )
        launcher.chmod(launcher.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        archive = out_dir / f"{pkg_name}.tar.gz"
        with tarfile.open(archive, "w:gz") as tf:
            tf.add(stage, arcname=pkg_name)
    else:
        if args.sdl_dll:
            shutil.copy2(Path(args.sdl_dll).resolve(), stage / "SDL3.dll")
        launcher = stage / "oyna.bat"
        launcher.write_text(
            "@echo off\r\n"
            "setlocal\r\n"
            'set "DIR=%~dp0"\r\n'
            'if not exist "%DIR%mathot-player.exe" (\r\n'
            "  echo Hata: mathot-player.exe eksik. Paketi eksiksiz acin.\r\n"
            "  exit /b 2\r\n"
            ")\r\n"
            'if not exist "%DIR%SDL3.dll" (\r\n'
            "  echo Hata: SDL3.dll eksik. Paketi eksiksiz acin.\r\n"
            "  exit /b 3\r\n"
            ")\r\n"
            'if not exist "%DIR%editor-data" (\r\n'
            "  echo Hata: editor-data klasoru eksik. Paketi eksiksiz acin.\r\n"
            "  exit /b 4\r\n"
            ")\r\n"
            'cd /d "%DIR%"\r\n'
            '"%DIR%mathot-player.exe" --project "%DIR%project" %*\r\n',
            encoding="utf-8",
        )
        archive = out_dir / f"{pkg_name}.zip"
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as zf:
            for item in sorted(stage.rglob("*")):
                zf.write(item, item.relative_to(out_dir))

    (out_dir / f"{archive.name}.sha256").write_text(
        f"{sha256_file(archive)}  {archive.name}\n", encoding="utf-8"
    )
    shutil.rmtree(stage)
    print(f"PAKET_OK {archive}")
    return archive


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--target", choices=["linux", "windows"], required=True)
    p.add_argument("--project", required=True)
    p.add_argument("--player", required=True)
    p.add_argument("--editor-data", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--name", default="mathot-oyun")
    p.add_argument("--sdl-dll", default="")
    build_package(p.parse_args())


if __name__ == "__main__":
    main()
