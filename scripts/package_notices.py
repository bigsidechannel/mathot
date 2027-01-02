"""Uygulama ve oyun paketleri için dağıtılan dosyalara bağlı bildirimler."""

from __future__ import annotations

from pathlib import Path
import sys
from typing import BinaryIO, Iterable

RUNTIME = ("tomlc17.txt", "stb_image.txt", "stb_truetype.txt", "miniaudio.txt")
TRACY_MARKERS = (b"___tracy_emit", b"TracyClient")
CHUNK = 64 * 1024
MAX_NOTICE = 1024 * 1024


def notice_index(names: Iterable[str]) -> bytes:
    rows = "".join(f"- [{name}](licenses/{name})\n" for name in names)
    return ("# Mathot · Üçüncü taraf bildirimleri\n\n" + rows).encode("utf-8")


def contains_tracy(stream: BinaryIO) -> bool:
    """Arabellek sınırında bölünen işaretleri de tara."""
    keep = max(map(len, TRACY_MARKERS)) - 1
    tail = b""
    while chunk := stream.read(CHUNK):
        block = tail + chunk
        if any(marker in block for marker in TRACY_MARKERS):
            return True
        tail = block[-keep:]
    return False


def notice_bytes(path: Path) -> bytes:
    if path.is_symlink() or not path.is_file() or not 0 < path.stat().st_size <= MAX_NOTICE:
        raise ValueError(f"Eksik veya geçersiz bildirim dosyası: {path}")
    return path.read_bytes()


def stage_notices(root: Path, stage: Path) -> None:
    """Yalnız geçici pakete yaz. SDL bildirimini sabit sürümün depo kopyasından al."""
    source = root / "third_party"
    licenses = source / "licenses"
    if source.is_symlink() or licenses.is_symlink():
        raise ValueError(f"Bildirim klasörü sembolik bağlantı olamaz: {licenses}")
    notice_bytes(source / "README.md")
    texts = {name: notice_bytes(licenses / name) for name in RUNTIME}
    sdl_dylib = False
    bundled = stage / "lib"
    if bundled.is_dir() and not bundled.is_symlink():
        sdl_dylib = any(
            path.is_file() and not path.is_symlink()
            and path.name.startswith("libSDL3") and path.suffix == ".dylib"
            for path in bundled.iterdir()
        )
    if (stage / "SDL3.dll").is_file() or sdl_dylib:
        texts["SDL3.txt"] = notice_bytes(licenses / "SDL3.txt")

    editor_data = stage / "editor-data"
    ofl = editor_data / "OFL.txt"
    if ofl.exists() or ofl.is_symlink() or (editor_data / "type.png").exists():
        texts["OFL.txt"] = notice_bytes(ofl)
        canonical = root / "assets/editor/OFL.txt"
        if not canonical.exists():
            canonical = root / "LICENSES/licenses/OFL.txt"
        if canonical.exists() and texts["OFL.txt"] != notice_bytes(canonical):
            raise ValueError("editor-data/OFL.txt ile kaynak bildirimi eşleşmiyor.")

    for name in ("mathot-player", "mathot-player.exe", "mathot-editor", "mathot-editor.exe"):
        binary = stage / name
        if binary.is_file():
            with binary.open("rb") as stream:
                if contains_tracy(stream):
                    texts["Tracy.txt"] = notice_bytes(licenses / "Tracy.txt")
                    break

    destination = stage / "LICENSES"
    destination.mkdir()
    (destination / "licenses").mkdir()
    for name, data in texts.items():
        (destination / "licenses" / name).write_bytes(data)
    (destination / "third_party.md").write_bytes(notice_index(texts))
    license_file = root / "LICENSE"
    if license_file.exists() or license_file.is_symlink():
        (destination / "LICENSE").write_bytes(notice_bytes(license_file))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Kullanım: package_notices.py GEÇİCİ_PAKET")
    try:
        stage_notices(Path(__file__).resolve().parents[1], Path(sys.argv[1]))
    except (ValueError, OSError) as exc:
        raise SystemExit(f"Hata: {exc}") from None
