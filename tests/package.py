"""Üreticiyi ve C okuyucuyu aynı örneklerde çalıştır."""
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import struct
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
tool = root / "tools/pack.py"
with TemporaryDirectory(dir=Path.cwd()) as tmp:
    directory = Path(tmp)
    assets = directory / "assets"
    shutil.copytree(root / "tests/fixtures", assets)
    (assets / "empty").touch()
    (assets / "utf8").mkdir()
    (assets / "utf8/ç.txt").write_bytes(b"mathot")
    for name in ("a.pak", "b.pak"):
        subprocess.run([sys.executable, tool, assets, directory / name], check=True)
    data = (directory / "a.pak").read_bytes()
    if data != (directory / "b.pak").read_bytes():
        sys.exit("Aynı girdiden iki farklı paket üretildi.")
    for output in (directory / "a.pak", assets / "a.pak"):
        rejected = subprocess.run([sys.executable, tool, assets, output],
                                  stderr=subprocess.PIPE)
        if not rejected.returncode or (directory / "a.pak").read_bytes() != data:
            sys.exit("Paketleyici geçersiz çıktıyı kabul etti.")
    record = struct.pack("<II", 1, 1) + b"x\0z"
    malformed = [
        b"", data[:11], data[:-1], data + b"x", bytes(8) + data[8:],
        data[:8] + struct.pack("<I", 0xFFFFFFFF),
        data[:8] + struct.pack("<III", 1, 0xFFFFFFFF, 0) + b"ab",
        data[:8] + struct.pack("<III", 1, 1, 0xFFFFFFFF) + b"x\0",
        data[:8] + struct.pack("<I", 2) + record * 2,
        data[:8] + struct.pack("<III", 1, 4, 0) + b"../x\0",
    ]
    for invalid in (b"", b"x\0a", b"\xc0\xaf", b"\xed\xa0\x80", b"\xff", b"\xf3\x80"):
        malformed.append(data[:8] + struct.pack("<III", 1, len(invalid), 0) + invalid + b"\0")
    names = []
    for i, content in enumerate(malformed):
        name = f"broken{i}.pak"
        (directory / name).write_bytes(content)
        names.append(name)
    run = subprocess.run([sys.argv[1], "assets", "a.pak", *names],
                         cwd=directory, stderr=subprocess.PIPE)
    if run.returncode or b"missing.pak" not in run.stderr or b"Cannot open file" not in run.stderr:
        sys.stderr.buffer.write(run.stderr)
        sys.exit("Paket okuma veya eksik paket tanısı doğrulanamadı.")
    if len(sys.argv) == 3:
        subprocess.run([sys.argv[2], "assets", "a.pak"], cwd=directory, check=True)
