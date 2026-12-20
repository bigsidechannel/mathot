"""Genel API için Türkçe HTML üret ve her işlevin sayfada olduğunu doğrula."""
from pathlib import Path
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
version = (root / "VERSION").read_text().strip()
output = Path(sys.argv[1] if len(sys.argv) > 1 else "build-api").resolve()
output.mkdir(parents=True, exist_ok=True)
config = (root / "Doxyfile").read_text()
config += f'\nPROJECT_NUMBER = {version}\nOUTPUT_DIRECTORY = "{output.as_posix()}"\n'
subprocess.run(["doxygen", "-"], cwd=root, input=config, text=True, check=True)
html = output / "html"
if version not in (html / "index.html").read_text(encoding="utf-8"):
    sys.exit("HTML sürümü uyuşmuyor.")
total = 0
for header in (root / "include/mathot").glob("*.h"):
    escaped = header.stem.replace("_", "__")
    page = (html / f"{escaped}_8h.html").read_text(encoding="utf-8")
    code = re.sub(r"/\*.*?\*/", "", header.read_text(encoding="utf-8"), flags=re.S)
    names = set(re.findall(r"^(?:const\s+)?\w+\s+\**(mt_\w+)\(", code, re.M))
    for name in names:
        if f">{name}<" not in page:
            sys.exit(f"Eksik API belgesi {name}")
    total += len(names)
print(f"mathot {version} · {total} işlev · {html / 'index.html'}")
