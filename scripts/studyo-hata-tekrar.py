"""#83: Onaylı kayıt, kişisel veri ayıklama, uyuşmazlık bildirimi, ilk farklı kare/nesne ve gerileme testi üretimi."""
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
repo = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("hata_tekrar", repo / "scripts/hata-tekrar.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

# 1. Onaysız kayıt reddedilmeli
no_consent = {"consent": False, "engine_version": "1.36.0", "inputs": []}
try:
    mod.sanitize_bundle(no_consent)
    raise RuntimeError("Onaysız kayıt kabul edildi")
except PermissionError:
    pass

# 2. Onaylı kısa girdi kaydı + kişisel yol/metin ayıklama
raw_bundle = {
    "format": "mathot-repro-v1",
    "consent": True,
    "engine_version": "1.36.0",
    "assets": {"assets/red.png": "aaa111"},
    "user_note": "Gizli kullanici notu",
    "local_path": "/home/gizli_kullanici/projeler/oyun",
    "log": [
        "Hata: /home/gizli_kullanici/oyun/sahne.mtscene yuklendi",
        "Iletisim: test@ornek.com",
    ],
    "inputs": [{"step": i, "dx": 1, "dy": 0} for i in range(10)],
    "frames": [
        {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5, 4), "y": 0.0}]}
        for i in range(10)
    ],
}
clean = mod.sanitize_bundle(raw_bundle)
dumped = str(clean)
if "gizli_kullanici" in dumped or "test@ornek.com" in dumped or "Gizli kullanici" in dumped:
    raise RuntimeError(f"Kişisel veri sızdı: {dumped}")

# 3. Sürüm ve varlık uyuşmazlığını oynatmadan bildir
mismatches = mod.check_compatibility(clean, "1.35.0", {"assets/red.png": "bbb222"})
if "version_mismatch:1.36.0!=1.35.0" not in mismatches or "asset_changed:assets/red.png" not in mismatches:
    raise RuntimeError(f"Uyuşmazlık bildirimi eksik: {mismatches}")

# 4. İlk farklı kareyi (step=4) ve nesneyi (id=1) bul
buggy_frames = [
    {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5 + (0.25 if i >= 4 else 0.0), 4), "y": 0.0}]}
    for i in range(10)
]
div = mod.find_first_divergence(clean["frames"], buggy_frames)
if not div or div["step"] != 4 or div["node_id"] != 1:
    raise RuntimeError(f"İlk fark yanlış: {div}")

# 5. En küçük tekrarı (5 adım: 0..4) otomatik gerileme testine dönüştür ve çalıştır
with tempfile.TemporaryDirectory() as tmp:
    reg_py = mod.export_minimal_regression(clean, div, Path(tmp) / "repro_reg.py")
    run = subprocess.run([sys.executable, reg_py], capture_output=True, text=True, check=True, timeout=15)
    if "REGRESSION_MIN_OK steps=5 node=1 x=2.50" not in run.stdout:
        raise RuntimeError(run.stdout + run.stderr)

print("repro_ok consent=enforced pii=redacted mismatch=2 div=(step=4,node=1) minimal_steps=5")
