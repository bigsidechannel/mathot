"""Kullanıcı projesini Linux veya Windows için bağımsız çalıştırılabilir paketle."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import stat
import tarfile
import tempfile
import zipfile


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def is_safe_rel_path(rel: str, prefix: str = "") -> bool:
    if not rel or rel.startswith(("/", "\\")) or "\\" in rel or ":" in rel:
        return False
    if any(ord(c) < 32 for c in rel):
        return False
    if prefix and (not rel.startswith(prefix) or len(rel) <= len(prefix)):
        return False
    parts = rel.split("/")
    return all(part not in ("", ".", "..") for part in parts)


def parse_checksummed_lines(path: Path, tag: str) -> list[str]:
    if not path.is_file():
        raise SystemExit(f"Hata: Dosya bulunamadı veya düzenli dosya değil: {path}")
    raw = path.read_bytes()
    if b"\x00" in raw:
        raise SystemExit(f"Hata: Bozuk ikili içerik (NUL baytı): {path}")
    hdr = f"{tag}\nchecksum=".encode("utf-8")
    if not raw.startswith(hdr) or len(raw) < len(hdr) + 17:
        raise SystemExit(f"Hata: Geçersiz dosya başlığı ({tag} bekleniyordu): {path}")
    sum_bytes = raw[len(hdr):len(hdr) + 16]
    if raw[len(hdr) + 16:len(hdr) + 17] != b"\n":
        raise SystemExit(f"Hata: Geçersiz sağlama toplamı satırı: {path}")
    hex_digits = b"0123456789abcdefABCDEF"
    if not all(b in hex_digits for b in sum_bytes):
        raise SystemExit(f"Hata: Geçersiz sağlama toplamı biçimi: {path}")
    body = raw[len(hdr) + 17:]
    if body and not body.endswith(b"\n"):
        raise SystemExit(f"Hata: Eksik satır sonu veya bozuk dosya: {path}")
    if fnv1a_64(body) != sum_bytes.decode("ascii").lower():
        raise SystemExit(f"Hata: Sağlama toplamı uyuşmuyor veya bozuk dosya: {path}")
    try:
        text = body.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise SystemExit(f"Hata: Geçersiz UTF-8 içeriği: {path}") from exc
    return text.splitlines()


def validate_project_for_package(proj_dir: Path) -> None:
    proj_file = proj_dir / "project.mtproj"
    if not proj_dir.is_dir() or not proj_file.is_file():
        raise SystemExit(f"Hata: {proj_dir} içinde project.mtproj bulunamadı.")
    fields: dict[str, str] = {}
    for line in parse_checksummed_lines(proj_file, "mathot-project-v1"):
        if "=" not in line:
            raise SystemExit(f"Hata: Bozuk proje üstveri satırı: {proj_file}")
        key, val = line.split("=", 1)
        fields[key] = val
    for req in ("name", "engine", "main_scene"):
        if not fields.get(req):
            raise SystemExit(f"Hata: Proje üstverisinde eksik alan ({req}): {proj_file}")
    main_scene = fields["main_scene"]
    if not is_safe_rel_path(main_scene) or not (proj_dir / main_scene).is_file():
        raise SystemExit(f"Hata: Ana sahne eksik veya geçersiz: {main_scene}")

    scenes_dir = proj_dir / "scenes"
    if not scenes_dir.is_dir():
        raise SystemExit(f"Hata: Sahne dizini (scenes) bulunamadı: {scenes_dir}")
    assets_dir = proj_dir / "assets"
    disk_assets = (
        {p.relative_to(proj_dir).as_posix() for p in assets_dir.rglob("*") if p.is_file()}
        if assets_dir.is_dir()
        else set()
    )

    for sc in sorted(scenes_dir.glob("*.mtscene")):
        if not sc.is_file():
            raise SystemExit(f"Hata: Sahne yolu düzenli dosya değil: {sc}")
        rel_sc = sc.relative_to(proj_dir).as_posix()
        for line in parse_checksummed_lines(sc, "mathot-scene-v1"):
            parts = line.split("|")
            if len(parts) != 10 or not parts[8].strip() or parts[7] not in ("0", "1"):
                raise SystemExit(f"Hata: Bozuk sahne düğüm satırı: {sc}")
            asset = parts[9].strip()
            if asset:
                if not is_safe_rel_path(asset):
                    raise SystemExit(f"Hata: Geçersiz sahne varlık yolu ({asset}): {sc}")
                if asset.startswith("assets/") and asset not in disk_assets:
                    raise SystemExit(
                        f"Hata: Pakette eksik veya harf uyumsuz varlık: {asset} ({rel_sc})"
                    )
        rules = Path(str(sc) + ".rules")
        if rules.exists():
            if not rules.is_file():
                raise SystemExit(f"Hata: Kural yolu düzenli dosya değil: {rules}")
            for line in parse_checksummed_lines(rules, "mathot-rules-v1"):
                parts = line.split("|", 7)
                if len(parts) < 7 or parts[0] != "rule":
                    raise SystemExit(f"Hata: Bozuk kural satırı: {rules}")
                payload = parts[7].strip() if len(parts) == 8 else ""
                if payload.startswith("assets/"):
                    if not is_safe_rel_path(payload, "assets/"):
                        raise SystemExit(f"Hata: Geçersiz kural varlık yolu ({payload}): {rules}")
                    if payload not in disk_assets:
                        raise SystemExit(
                            f"Hata: Pakette eksik veya harf uyumsuz varlık: {payload} ({rel_sc})"
                        )
                elif payload.startswith(("../", "/")) or "/../" in payload:
                    raise SystemExit(f"Hata: Güvensiz kural yolu ({payload}): {rules}")


def build_package(args: argparse.Namespace) -> Path:
    root = Path(__file__).resolve().parents[1]
    version = (root / "VERSION").read_text(encoding="utf-8").strip()
    if (not args.name or args.name in (".", "..") or
            any(ch in args.name for ch in ("/", "\\", ":")) or
            any(ord(ch) < 32 for ch in args.name)):
        raise SystemExit(f"Hata: Geçersiz paket adı: {args.name}")

    proj_dir = Path(args.project).resolve()
    validate_project_for_package(proj_dir)

    player_bin = Path(args.player).resolve()
    if not player_bin.is_file():
        raise SystemExit(f"Hata: Oyuncu ikilisi bulunamadı: {player_bin}")
    if args.target == "linux" and os.name == "posix" and not os.access(player_bin, os.X_OK):
        raise SystemExit(f"Hata: Oyuncu ikilisi çalıştırılabilir değil: {player_bin}")

    editor_data = Path(args.editor_data).resolve()
    if not editor_data.is_dir():
        raise SystemExit(f"Hata: editor-data dizini bulunamadı: {editor_data}")

    sdl_dll = None
    if args.sdl_dll:
        sdl_dll = Path(args.sdl_dll).resolve()
        if not sdl_dll.is_file():
            raise SystemExit(f"Hata: SDL3.dll bulunamadı: {sdl_dll}")

    out_dir = Path(args.out).resolve()
    if out_dir.exists() and not out_dir.is_dir():
        raise SystemExit(f"Hata: Çıktı yolu bir dizin değil: {out_dir}")

    pkg_name = f"{args.name}-{version}-{args.target}-x86_64"
    archive_name = f"{pkg_name}.tar.gz" if args.target == "linux" else f"{pkg_name}.zip"
    archive = out_dir / archive_name
    sha_path = out_dir / f"{archive_name}.sha256"
    editor_state = (".mtscene.selection", ".mtscene.autosave")

    def skip_editor_state(directory: str, names: list[str]) -> list[str]:
        folder = Path(directory)
        if not folder.is_relative_to(proj_dir / "scenes"):
            return []
        return [name for name in names
                if name.endswith(editor_state) and (folder / name).is_file()]

    out_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out_dir, prefix=f".{pkg_name}.tmp.") as tmp_root_str:
        tmp_root = Path(tmp_root_str)
        stage = tmp_root / pkg_name
        stage.mkdir(parents=True)

        dst_name = "mathot-player" if args.target == "linux" else "mathot-player.exe"
        shutil.copy2(player_bin, stage / dst_name)
        shutil.copytree(editor_data, stage / "editor-data")
        shutil.copytree(proj_dir, stage / "project", ignore=skip_editor_state)

        lic_dir = stage / "LICENSES"
        lic_sub = lic_dir / "licenses"
        lic_sub.mkdir(parents=True)
        if (root / "LICENSE").exists():
            shutil.copy2(root / "LICENSE", lic_dir / "LICENSE")
        shutil.copy2(root / "third_party/README.md", lic_dir / "third_party.md")
        src_lics = root / "third_party/licenses"
        for lf in ("VMA.txt", "tomlc17.txt", "stb_image.txt", "miniaudio.txt"):
            lp = src_lics / lf
            if lp.is_symlink() or not lp.is_file() or lp.stat().st_size <= 0:
                raise SystemExit(f"Hata: Eksik veya geçersiz lisans dosyası: {lp}")
            shutil.copy2(lp, lic_sub / lf)
        if args.target == "windows" and sdl_dll is not None:
            sdl_cand = sdl_dll.parents[2] / "LICENSE.txt" if len(sdl_dll.parents) >= 3 else None
            if (
                sdl_cand is not None
                and not sdl_cand.is_symlink()
                and sdl_cand.is_file()
                and sdl_cand.stat().st_size > 0
            ):
                shutil.copy2(sdl_cand, lic_sub / "SDL3.txt")
            else:
                sdl_fb = src_lics / "SDL3.txt"
                if sdl_fb.is_symlink() or not sdl_fb.is_file() or sdl_fb.stat().st_size <= 0:
                    raise SystemExit(f"Hata: Eksik veya geçersiz SDL3 lisans dosyası: {sdl_fb}")
                shutil.copy2(sdl_fb, lic_sub / "SDL3.txt")
        ofl_src = editor_data / "OFL.txt"
        if ofl_src.exists() or ofl_src.is_symlink():
            if ofl_src.is_symlink() or not ofl_src.is_file() or ofl_src.stat().st_size <= 0:
                raise SystemExit(f"Hata: Geçersiz OFL lisans dosyası: {ofl_src}")
            shutil.copy2(ofl_src, lic_sub / "OFL.txt")

        (stage / "VERSION.txt").write_text(
            f"game={args.name}\nmathot={version}\ntarget={args.target}\n",
            encoding="utf-8",
        )

        tmp_archive = tmp_root / archive_name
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
            with tarfile.open(tmp_archive, "w:gz") as tf:
                tf.add(stage, arcname=pkg_name)
        else:
            if sdl_dll is not None:
                shutil.copy2(sdl_dll, stage / "SDL3.dll")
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
            with zipfile.ZipFile(tmp_archive, "w", zipfile.ZIP_DEFLATED) as zf:
                for item in sorted(stage.rglob("*")):
                    zf.write(item, item.relative_to(tmp_root))

        tmp_sha = tmp_root / f"{archive_name}.sha256"
        tmp_sha.write_text(f"{sha256_file(tmp_archive)}  {archive_name}\n", encoding="utf-8")
        tmp_archive.replace(archive)
        tmp_sha.replace(sha_path)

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
