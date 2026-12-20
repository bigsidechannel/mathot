"""#68: Panel boyutlandırma, daraltmada odak koruma, yeniden başlatma ve tek işlemle sıfırlama testi."""
from pathlib import Path
import subprocess
import sys
import tempfile

editor = Path(sys.argv[1]).resolve()

with tempfile.TemporaryDirectory() as root_str:
    cfg = Path(root_str) / "editor-layout.cfg"
    r1 = subprocess.run([editor, "--test-layout-save", cfg], capture_output=True, text=True, check=True, timeout=30)
    if "layout_save_ok" not in r1.stdout or "sel=2 focus=1" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)

    # Küçültülmüş ekranda (960x660) yeniden başlat, taşmayı algıla ve F8 ile sıfırla
    r2 = subprocess.run([editor, "--test-layout-reload", cfg], capture_output=True, text=True, check=True, timeout=30)
    if "layout_reload_reset_ok" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)

    # Bozuk düzen dosyasını reddet ve tek işlemle (F8) erişilebilir varsayılana dön
    cfg.write_text("bozuk-duzen-v99\nleft_w=NaN\n", encoding="utf-8")
    r3 = subprocess.run([editor, "--test-layout-corrupt", cfg], capture_output=True, text=True, check=True, timeout=30)
    if "layout_corrupt_reset_ok" not in r3.stdout:
        raise RuntimeError(r3.stdout + r3.stderr)

    print(f"layout_ok {r1.stdout.strip()} | {r2.stdout.strip()} | {r3.stdout.strip()}")
