"""Animasyon zaman çizelgesi düzenleme, silme, iki pencere boyutu ve #30 eşleşme testi."""
import argparse
from pathlib import Path
import struct
import subprocess
import tempfile

PNG_MAGIC = b"\x89PNG\r\n\x1a\n"


def read_png_size(path: Path) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    if len(data) < 24 or not data.startswith(PNG_MAGIC) or data[12:16] != b"IHDR":
        raise RuntimeError(f"Geçersiz PNG ekran görüntüsü: {path}")
    width, height = struct.unpack(">II", data[16:24])
    if width <= 0 or height <= 0:
        raise RuntimeError(f"Boş PNG boyutu ({width}x{height}): {path}")
    return width, height, data


parser = argparse.ArgumentParser(description="Animasyon sekmesi ve silme kabul testi")
parser.add_argument("editor", help="mathot-editor ikili yolu")
parser.add_argument(
    "--shots-dir",
    default=None,
    help="Silme öncesi/sonrası PNG çıktı dizini (verilmezse geçici dizinde doğrulanır)",
)
args = parser.parse_args()

editor = Path(args.editor).resolve()
shots_dir = Path(args.shots_dir).resolve() if args.shots_dir else None
if shots_dir is not None:
    shots_dir.mkdir(parents=True, exist_ok=True)

cases = (
    ("normal", "--test-anim-save", 1360, 824),
    ("compact", "--test-anim-save-compact", 960, 660),
)

for label, save_flag, expected_w, expected_h in cases:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        out_dir = shots_dir if shots_dir is not None else root
        before_png = out_dir / f"anim-{label}-before.png"
        after_png = out_dir / f"anim-{label}-after.png"
        save_proc = subprocess.run(
            [editor, save_flag, str(before_png), str(after_png)],
            cwd=directory,
            capture_output=True,
            text=True,
            timeout=30,
        )
        if save_proc.returncode != 0:
            raise RuntimeError(
                f"Animasyon kayıt testi başarısız ({save_flag}, rc={save_proc.returncode}):\n"
                f"{save_proc.stdout}{save_proc.stderr}"
            )
        save_lines = save_proc.stdout.splitlines()
        expected_ok = "anim_save_ok frames=3 del=1 play_guard=1 mode=1"
        expected_detail = (
            f"anim_save_detail size={expected_w}x{expected_h} frames=3 del=1 "
            "empty_reset=1 clean_dirty=1 play_guard=1 mode=1"
        )
        if expected_ok not in save_lines or expected_detail not in save_lines:
            raise RuntimeError(
                f"Beklenen kayıt kanıt satırları eksik ({label}):\n{save_proc.stdout}"
            )
        if not (root / "editor_scene.mtscene.anim").exists():
            raise RuntimeError(f"Zaman çizelgesi dosyası yazılmadı ({save_flag})")
        bw, bh, bdata = read_png_size(before_png)
        aw, ah, adata = read_png_size(after_png)
        if (bw, bh) != (aw, ah):
            raise RuntimeError(
                f"Öncesi/sonrası PNG boyutları uyuşmuyor ({label}): {bw}x{bh} != {aw}x{ah}"
            )
        if bw < expected_w or bh < expected_h:
            raise RuntimeError(
                f"PNG boyutu mantıksal pencereden küçük ({label}): "
                f"{bw}x{bh} < {expected_w}x{expected_h}"
            )
        if bdata == adata:
            raise RuntimeError(f"Silme öncesi ve sonrası ekran görüntüsü aynı ({label})")
        reload_proc = subprocess.run(
            [editor, "--test-anim-reload"],
            cwd=directory,
            capture_output=True,
            text=True,
            timeout=30,
        )
        if reload_proc.returncode != 0:
            raise RuntimeError(
                f"Animasyon yeniden açma testi başarısız (rc={reload_proc.returncode}):\n"
                f"{reload_proc.stdout}{reload_proc.stderr}"
            )
        expected_reload = (
            "anim_reload_ok frames=3 order=0,2,1 ms=150,200,100 samples=18"
        )
        if expected_reload not in reload_proc.stdout.splitlines():
            raise RuntimeError(
                f"Beklenen yeniden açma kanıt satırı eksik ({label}):\n{reload_proc.stdout}"
            )
        print(f"anim_shot_ok mode={label} png={bw}x{bh}")

print(
    "Animasyon zaman çizelgesi, iki boyutta silme/ekran görüntüsü, "
    "yeni süreçte açma ve #30 eşleşmesi doğrulandı."
)
