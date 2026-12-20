"""Windows için SDK ve GPU testlerinden ayrı hazır editör uygulaması arşivi üret."""
import argparse
import hashlib
from pathlib import Path
import shutil
import zipfile


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--cross-dir", required=True)
    p.add_argument("--sdl-dll", required=True)
    p.add_argument("--out", required=True)
    args = p.parse_args()

    root = Path(__file__).resolve().parents[1]
    version = (root / "VERSION").read_text(encoding="utf-8").strip()
    cross = Path(args.cross_dir).resolve()
    out_dir = Path(args.out).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    pkg_name = f"mathot-{version}-Apps-Windows-x86_64"
    stage = out_dir / pkg_name
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)

    for exe in ("mathot-editor.exe", "mathot-player.exe"):
        src = cross / exe
        if not src.exists():
            raise SystemExit(f"Hata: {src} bulunamadı.")
        shutil.copy2(src, stage / exe)

    shutil.copy2(Path(args.sdl_dll).resolve(), stage / "SDL3.dll")
    shutil.copytree(root / "assets/editor", stage / "editor-data")

    lic = stage / "LICENSES"
    lic.mkdir()
    shutil.copy2(root / "third_party/README.md", lic / "third_party.md")
    if (root / "LICENSE").exists():
        shutil.copy2(root / "LICENSE", lic / "LICENSE")

    (stage / "VERSION.txt").write_text(
        f"app=mathot-editor\nmathot={version}\ntarget=windows-x86_64\n",
        encoding="utf-8",
    )
    (stage / "editor.bat").write_text(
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
        '"%DIR%mathot-editor.exe" %*\r\n',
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
    print(f"WIN_EDITOR_APP_OK {archive}")


if __name__ == "__main__":
    main()
