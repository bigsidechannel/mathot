"""D7.8: hata-tekrar.py onay, kişisel veri ayıklama, sapma tespiti ve güvenli gerileme testi regresyonu."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
TOOL = REPO / "scripts" / "hata-tekrar.py"

spec = importlib.util.spec_from_file_location("hata_tekrar", TOOL)
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    return {
        p.relative_to(root).as_posix(): p.read_bytes()
        for p in sorted(root.rglob("*"))
        if p.is_file() and not p.is_symlink()
    }


def make_bundle(**overrides: object) -> dict:
    base = {
        "format": "mathot-repro-v1",
        "consent": True,
        "engine_version": "1.43.0",
        "assets": {"assets/hero.png": "abc123_def"},
        "inputs": [{"step": i, "dx": 1, "dy": 0} for i in range(6)],
        "frames": [
            {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5, 4), "y": 0.0}]}
            for i in range(6)
        ],
        "log": ["Bilgi: temiz satir"],
    }
    base.update(overrides)
    return base


def run_expect_fail(cmd: list[str], label: str) -> str:
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=20)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined:
        raise AssertionError(f"{label} reddedilmedi (rc={res.returncode}):\n{combined}")
    return combined


def check_consent_and_pii(root: Path) -> None:
    sentinel = b"# sentinel-original\n"
    out_json = root / "clean.json"
    out_json.write_bytes(sentinel)
    before = snapshot(root)

    # Sıkı boolean consent zorunluluğu (truthy değerler dahil reddedilmeli).
    bad_consents = [False, None, "false", "true", 1, 0, []]
    for idx, val in enumerate(bad_consents):
        bundle = make_bundle()
        if val is None:
            bundle.pop("consent", None)
        else:
            bundle["consent"] = val
        try:
            mod.sanitize_bundle(bundle)
            raise AssertionError(f"Geçersiz consent kabul edildi: {val!r}")
        except PermissionError:
            pass
        bpath = root / f"no_consent_{idx}.json"
        bpath.write_text(json.dumps(bundle), encoding="utf-8")
        run_expect_fail(
            [sys.executable, str(TOOL), "--sanitize", str(bpath), "--out", str(out_json)],
            f"CLI consent={val!r}",
        )
        if out_json.read_bytes() != sentinel:
            raise AssertionError(f"Reddedilen consent ({val!r}) çıktıyı değiştirdi")

    # Çok platformlu yol, URL kimliği, e-posta ve yabancı alan temizliği.
    raw = make_bundle(
        user_note="gizli_not",
        local_path="/home/gizli_kisi/oyun",
        hostname="gizli-pc",
        username="gizli_kullanici",
        cwd="/Users/gizli/projeler",
        extra_secret="cok_gizli_anahtar",
        inputs=[{"step": i, "dx": 1, "dy": 0, "secret_key": "sızıntı"} for i in range(6)],
        frames=[
            {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5, 4), "y": 0.0, "tag": "gizli_dugum"}]}
            for i in range(6)
        ],
        log=[
            "Linux: /home/ali/oyun/sahne.mtscene",
            "macOS: /Users/veli/oyun/sahne.mtscene",
            "Root: /root/gizli/dosya.txt",
            "Run: /run/user/1000/mathot.sock",
            "Home: ~/projeler/deneme.png",
            r"Win: C:\Users\ayse\Desktop\oyun.mtproj",
            "WinSlash: C:/Users/fatma/game/a.png",
            r"UNC: \\sunucu01\paylasim\gizli.txt",
            "FileURL: file:///home/mehmet/ozel.mtscene",
            "Auth: https://kullanici:sifre123@ornek.local/api",
            "Mail: iletisim@ornek.com",
        ],
    )
    clean = mod.sanitize_bundle(raw)
    dumped = json.dumps(clean, ensure_ascii=False)
    forbidden = [
        "gizli_not", "gizli_kisi", "gizli-pc", "gizli_kullanici", "cok_gizli_anahtar",
        "sızıntı", "gizli_dugum", "/home/ali", "/Users/veli", "/root/gizli",
        "/run/user/1000", "~/projeler", "Users\\ayse", "Users/fatma", "sunucu01",
        "file:///home/mehmet", "kullanici:sifre123", "iletisim@ornek.com",
    ]
    for token in forbidden:
        if token in dumped:
            raise AssertionError(f"Kişisel veri/yabancı alan sızdı ({token}):\n{dumped}")
    if "<REDACTED_AUTH>@" not in dumped or "<REDACTED_PATH>" not in dumped or "<REDACTED_EMAIL>" not in dumped:
        raise AssertionError(f"Maskeleme belirteçleri eksik:\n{dumped}")
    if set(clean.keys()) != {"format", "consent", "engine_version", "assets", "inputs", "frames", "log"}:
        raise AssertionError(f"Beklenmeyen üst alanlar kaldı: {sorted(clean.keys())}")

    # Bozuk şema / NaN reddi.
    for label, bad in [
        ("liste paket", []),
        ("yanlış format", make_bundle(format="mathot-repro-v9")),
        ("güvensiz asset", make_bundle(assets={"../secret.png": "aaa111"})),
        ("bozuk asset özeti", make_bundle(assets={"assets/hero.png": "bad digest!"})),
        ("negatif input step", make_bundle(inputs=[{"step": -1, "dx": 1, "dy": 0}])),
        ("bool dx", make_bundle(inputs=[{"step": 0, "dx": True, "dy": 0}])),
        ("NaN koordinat", make_bundle(frames=[{"step": 0, "nodes": [{"id": 1, "x": float("nan"), "y": 0.0}]}])),
        ("Inf dx", make_bundle(inputs=[{"step": 0, "dx": float("inf"), "dy": 0}])),
        ("yinelenen düğüm", make_bundle(frames=[{"step": 0, "nodes": [{"id": 1, "x": 0.0, "y": 0.0}, {"id": 1, "x": 1.0, "y": 0.0}]}])),
        ("log metin dışı", make_bundle(log=[123])),
    ]:
        try:
            mod.sanitize_bundle(bad)
            raise AssertionError(f"Bozuk paket kabul edildi: {label}")
        except ValueError:
            pass
    if before["clean.json"] != out_json.read_bytes():
        raise AssertionError("Temizleme testleri sentinel dosyasını değiştirdi")


def check_compat_and_divergence() -> None:
    bundle = make_bundle()
    issues = mod.check_compatibility(
        bundle,
        "1.42.0",
        {},
    )
    if issues != ["version_mismatch:1.43.0!=1.42.0", "asset_missing:assets/hero.png"]:
        raise AssertionError(f"Eksik varlık/sürüm raporu hatalı: {issues}")
    changed = mod.check_compatibility(bundle, "1.43.0", {"assets/hero.png": "zzz999"})
    if changed != ["asset_changed:assets/hero.png"]:
        raise AssertionError(f"Değişmiş varlık raporu hatalı: {changed}")

    # zip kırpma tuzağı: actual_frames erken biterse eksik kare sapma olarak yakalanır.
    exp = bundle["frames"]
    d_short = mod.find_first_divergence(exp, exp[:4])
    if not d_short or d_short["step"] != 4 or d_short["node_id"] != 1 or d_short["actual"] is not None:
        raise AssertionError(f"Eksik kare yakalanmadı: {d_short}")

    # Fazladan kare ve fazladan düğüm sapmaları yakalanır.
    d_long = mod.find_first_divergence(exp[:4], exp)
    if not d_long or d_long["step"] != 4 or d_long["node_id"] != 1 or d_long["expected"] is not None:
        raise AssertionError(f"Fazladan kare yakalanmadı: {d_long}")
    extra_node = [
        {"step": f["step"], "nodes": list(f["nodes"]) + ([{"id": 9, "x": 1.0, "y": 2.0}] if f["step"] == 2 else [])}
        for f in exp
    ]
    d_node = mod.find_first_divergence(exp, extra_node)
    if not d_node or d_node["step"] != 2 or d_node["node_id"] != 9 or d_node["expected"] is not None:
        raise AssertionError(f"Fazladan düğüm yakalanmadı: {d_node}")

    # NaN koordinat, negatif eps ve uyuşmayan step reddedilir.
    nan_frames = [{"step": 0, "nodes": [{"id": 1, "x": float("nan"), "y": 0.0}]}]
    mismatch_step = [{"step": 1, "nodes": [{"id": 1, "x": 0.5, "y": 0.0}]}]
    for label, fn in [
        ("NaN actual", lambda: mod.find_first_divergence(exp[:1], nan_frames)),
        ("negatif eps", lambda: mod.find_first_divergence(exp[:1], exp[:1], eps=-0.1)),
        ("uyuşmayan step", lambda: mod.find_first_divergence(exp[:1], mismatch_step)),
    ]:
        try:
            fn()
            raise AssertionError(f"Hatalı sapma girdisi kabul edildi: {label}")
        except ValueError:
            pass


def check_export_and_cli(root: Path) -> None:
    work = root / "export"
    work.mkdir()
    reg = work / "repro_reg.py"
    sentinel = b"# existing-regression\n"
    reg.write_bytes(sentinel)
    before = snapshot(work)

    bundle = make_bundle()
    # Kod enjeksiyonu, eksik step aralığı ve onaysız paket hedef dosyayı korumalı.
    for label, b_arg, d_arg, exc_type in [
        ("onaysız export", make_bundle(consent=False), {"step": 2, "node_id": 1, "expected": [1.5, 0.0]}, PermissionError),
        ("string node_id enjeksiyonu", bundle, {"step": 2, "node_id": "1\nimport os", "expected": [1.5, 0.0]}, ValueError),
        ("string step enjeksiyonu", bundle, {"step": "2\nraise SystemExit(1)", "node_id": 1, "expected": [1.5, 0.0]}, ValueError),
        ("NaN expected", bundle, {"step": 2, "node_id": 1, "expected": [float("nan"), 0.0]}, ValueError),
        ("eksik input adımı", make_bundle(inputs=[{"step": 0, "dx": 1, "dy": 0}, {"step": 2, "dx": 1, "dy": 0}]), {"step": 2, "node_id": 1, "expected": [1.5, 0.0]}, ValueError),
    ]:
        try:
            mod.export_minimal_regression(b_arg, d_arg, reg)
            raise AssertionError(f"Geçersiz export kabul edildi: {label}")
        except exc_type:
            pass
        if snapshot(work) != before:
            raise AssertionError(f"Reddedilen export ({label}) dosyaları değiştirdi")

    # Dizin ve symlink hedefleri reddedilir.
    dir_target = work / "target_dir"
    dir_target.mkdir()
    link_target = work / "link.py"
    os.symlink(reg, link_target)
    for bad_target in (dir_target, link_target):
        try:
            mod.export_minimal_regression(bundle, {"step": 2, "node_id": 1, "expected": [1.5, 0.0]}, bad_target)
            raise AssertionError(f"Güvensiz hedef kabul edildi: {bad_target}")
        except ValueError:
            pass
    if reg.read_bytes() != sentinel:
        raise AssertionError("Güvensiz hedef denemesi mevcut dosyayı bozdu")

    # CLI --export-regression ve eylemsiz/çelişen bayrak kontrolleri.
    bundle_file = work / "bundle.json"
    actual_same = work / "actual_same.json"
    actual_bug = work / "actual_bug.json"
    bundle_file.write_text(json.dumps(bundle), encoding="utf-8")
    actual_same.write_text(json.dumps(bundle["frames"]), encoding="utf-8")
    buggy = [
        {"step": i, "nodes": [{"id": 1, "x": round((i + 1) * 0.5 + (0.25 if i >= 3 else 0.0), 4), "y": 0.0}]}
        for i in range(6)
    ]
    actual_bug.write_text(json.dumps(buggy), encoding="utf-8")

    run_expect_fail([sys.executable, str(TOOL)], "eylemsiz CLI")
    run_expect_fail(
        [sys.executable, str(TOOL), "--sanitize", str(bundle_file), "--diff", str(actual_same), "--actual", str(actual_same)],
        "çelişen CLI bayrakları",
    )
    run_expect_fail(
        [sys.executable, str(TOOL), "--export-regression", str(bundle_file),
         "--actual", str(actual_same), "--out", str(reg)],
        "sapmasız export",
    )
    if reg.read_bytes() != sentinel:
        raise AssertionError("Sapmasız export mevcut dosyayı değiştirdi")

    res = subprocess.run(
        [sys.executable, str(TOOL), "--export-regression", str(bundle_file),
         "--actual", str(actual_bug), "--out", str(reg)],
        capture_output=True, text=True, check=True, timeout=20,
    )
    payload = json.loads(res.stdout)
    if payload["divergence"]["step"] != 3 or payload["divergence"]["node_id"] != 1:
        raise AssertionError(f"CLI sapma sonucu hatalı: {res.stdout}")

    run_reg = subprocess.run([sys.executable, str(reg)], capture_output=True, text=True, check=True, timeout=15)
    if "REGRESSION_MIN_OK steps=4 node=1 x=2.00" not in run_reg.stdout:
        raise AssertionError(run_reg.stdout + run_reg.stderr)


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        check_consent_and_pii(root)
        check_compat_and_divergence()
        check_export_and_cli(root)
    print("CRASH_REPRO_CTEST_OK consent=strict pii=redacted diff=full export=atomic")


if __name__ == "__main__":
    main()
