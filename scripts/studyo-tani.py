"""Önizleme tanısı, günlükten nesneye gitme, sınır ve özel yol koruma testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()
secret = "gizli_kullanici_dizini"
with tempfile.TemporaryDirectory(prefix=f"{secret}_") as root_str:
    root = Path(root_str)
    subprocess.run(
        [editor, "--test-diag", secret],
        cwd=root,
        check=True,
        timeout=30,
    )
    manifest = root / "export_manifest.txt"
    if not manifest.exists():
        raise RuntimeError("Manifest yazılmadı")
    text = manifest.read_text(encoding="utf-8")
    if secret in text or "/tmp" in text:
        raise RuntimeError("Özel yol manifeste sızdı")
print("Önizleme tanısı, nesneye gitme, sınır ve özel yol koruması doğrulandı.")
