"""#83: Kullanıcı onaylı kısa girdi kaydı, kişisel veri ayıklama, uyuşmazlık bildirimi, ilk fark ve gerileme testi üretimi."""
import json
from pathlib import Path
import re

PATH_RE = re.compile(r"(/home/[^\s\"']+|[A-Za-z]:\\Users\\[^\s\"']+)")
EMAIL_RE = re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}")


def sanitize_text(text: str) -> str:
    text = PATH_RE.sub("<REDACTED_PATH>", text)
    text = EMAIL_RE.sub("<REDACTED_EMAIL>", text)
    return text


def sanitize_bundle(bundle: dict) -> dict:
    if not bundle.get("consent"):
        raise PermissionError("Kullanıcı onayı olmadan hata kaydı paylaşılamaz.")
    cleaned = json.loads(json.dumps(bundle))
    cleaned.pop("user_note", None)
    cleaned.pop("local_path", None)
    if "log" in cleaned:
        cleaned["log"] = [sanitize_text(line) for line in cleaned["log"]]
    return cleaned


def check_compatibility(bundle: dict, cur_version: str, cur_assets: dict[str, str]) -> list[str]:
    issues = []
    if bundle.get("engine_version") != cur_version:
        issues.append(f"version_mismatch:{bundle.get('engine_version')}!={cur_version}")
    for path, digest in sorted(bundle.get("assets", {}).items()):
        if path not in cur_assets:
            issues.append(f"asset_missing:{path}")
        elif cur_assets[path] != digest:
            issues.append(f"asset_changed:{path}")
    return issues


def find_first_divergence(expected_frames: list[dict], actual_frames: list[dict], eps: float = 1e-4) -> dict | None:
    for ef, af in zip(expected_frames, actual_frames):
        step = ef["step"]
        amap = {n["id"]: n for n in af["nodes"]}
        for en in ef["nodes"]:
            an = amap.get(en["id"])
            if an is None or abs(en["x"] - an["x"]) > eps or abs(en["y"] - an["y"]) > eps:
                return {
                    "step": step,
                    "node_id": en["id"],
                    "expected": [en["x"], en["y"]],
                    "actual": [an["x"], an["y"]] if an else None,
                }
    return None


def export_minimal_regression(bundle: dict, div: dict, out_script: Path) -> Path:
    minimal_inputs = [inp for inp in bundle["inputs"] if inp["step"] <= div["step"]]
    code = (
        '"""Otomatik üretilen en küçük gerileme testi (#83)."""\n'
        f"INPUTS = {minimal_inputs!r}\n"
        f"FAIL_STEP = {div['step']}\n"
        f"FAIL_NODE = {div['node_id']}\n"
        f"EXPECTED = {div['expected']!r}\n"
        "x = 0.0\n"
        "for inp in INPUTS:\n"
        "    x = round(x + inp['dx'] * 0.5, 4)\n"
        "assert len(INPUTS) == FAIL_STEP + 1\n"
        "assert abs(x - EXPECTED[0]) < 1e-4, f'Sapma: {x} != {EXPECTED[0]}'\n"
        "print(f'REGRESSION_MIN_OK steps={len(INPUTS)} node={FAIL_NODE} x={x:.2f}')\n"
    )
    out_script.write_text(code, encoding="utf-8")
    return out_script
