"""Bir klasörü sıralı ve sıkıştırmasız mathot .pak v1 dosyasına dönüştür."""
import argparse
from pathlib import Path
import shutil
import struct
import tempfile

MAGIC = b"MTHPAK\0\x01"
LIMIT = 2**31 - 1


def pack(root: Path, output: Path) -> None:
    root = root.resolve(strict=True)
    if not root.is_dir() or output.resolve().is_relative_to(root):
        raise ValueError("Kaynak bir klasör olmalı ve çıktı dışında kalmalı.")
    if output.exists() or output.is_symlink():
        raise ValueError(f"Çıktı zaten var: {output}")
    entries = []
    for path in root.rglob("*"):
        if path.is_symlink():
            raise ValueError(f"Sembolik bağlantı desteklenmiyor: {path}")
        if path.is_dir():
            continue
        name = path.relative_to(root).as_posix().encode("utf-8")
        if not path.is_file() or any(c < 32 or c in b"\\:\x7f" for c in name):
            raise ValueError(f"Geçersiz dosya: {path}")
        entries.append((name, path))
    with tempfile.TemporaryDirectory(dir=output.parent) as scratch:
        target = Path(scratch) / "output.pak"
        with target.open("wb") as stream:
            stream.write(MAGIC)
            stream.write(struct.pack("<I", len(entries)))
            for name, path in sorted(entries):
                size = path.stat().st_size
                if stream.tell() + 9 + len(name) + size > LIMIT:
                    raise ValueError("Paket 2 GiB sınırını aşıyor.")
                stream.write(struct.pack("<II", len(name), size))
                stream.write(name + b"\0")
                start = stream.tell()
                with path.open("rb") as source:
                    shutil.copyfileobj(source, stream)
                if stream.tell() - start != size:
                    raise ValueError(f"Paketleme sırasında boyut değişti: {path}")
        target.rename(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        pack(args.root, args.output)
    except (ValueError, OSError) as error:
        parser.error(str(error))
