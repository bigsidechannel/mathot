"""#83: Kullanıcı onaylı kısa girdi kaydı, kişisel veri ayıklama, uyuşmazlık bildirimi, ilk fark ve gerileme testi üretimi."""
import argparse
import ast
import json
import math
import os
from pathlib import Path
import re
import tempfile

REPRO_FORMAT = "mathot-repro-v1"
URL_AUTH_RE = re.compile(r"(https?://)[^\s/:@]+:[^\s/@]+@", re.IGNORECASE)
PATH_RE = re.compile(
    r"(file://[^\s\"'<>]+"
    r"|/home/[^\s\"']+"
    r"|/Users/[^\s\"']+"
    r"|/root(?:/[^\s\"']*)?"
    r"|/run/user/\d+[^\s\"']*"
    r"|~[A-Za-z0-9_.-]*/[^\s\"']+"
    r"|[A-Za-z]:[\\/][Uu]sers[\\/][^\s\"']+"
    r"|\\\\[A-Za-z0-9_.-]+\\[^\s\"']+)"
)
EMAIL_RE = re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}")
DIGEST_RE = re.compile(r"^[A-Za-z0-9_-]{1,128}$")


def _is_strict_int(value: object) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def _as_finite_float(value: object, label: str) -> float:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError(f"Geçersiz sayısal alan ({label}): {value!r}")
    out = float(value)
    if not math.isfinite(out):
        raise ValueError(f"Sonlu olmayan sayı reddedildi ({label}): {value!r}")
    return out


def _validate_version(value: object, label: str = "engine_version") -> str:
    if (
        not isinstance(value, str)
        or not value
        or len(value) > 64
        or any(ord(ch) <= 32 or ord(ch) == 127 for ch in value)
    ):
        raise ValueError(f"Geçersiz sürüm dizgesi ({label}): {value!r}")
    return value


def _is_safe_rel_path(rel: object) -> bool:
    if not isinstance(rel, str) or not rel:
        return False
    if len(rel.encode("utf-8")) >= 256:
        return False
    if rel.startswith(("/", "\\")) or rel.endswith("/") or "\\" in rel or ":" in rel or "|" in rel:
        return False
    if any(ord(ch) < 32 or ord(ch) == 127 for ch in rel):
        return False
    parts = rel.split("/")
    return all(part not in ("", ".", "..") for part in parts)


def _validate_assets(assets: object, label: str = "assets") -> dict[str, str]:
    if not isinstance(assets, dict):
        raise ValueError(f"Varlık özetleri sözlük olmalı ({label}).")
    clean: dict[str, str] = {}
    for path, digest in assets.items():
        if not _is_safe_rel_path(path):
            raise ValueError(f"Güvensiz varlık yolu ({label}): {path!r}")
        if not isinstance(digest, str) or not DIGEST_RE.fullmatch(digest):
            raise ValueError(f"Geçersiz varlık özeti ({label}, {path}): {digest!r}")
        clean[path] = digest
    return clean


def _validate_inputs(inputs: object) -> list[dict]:
    if not isinstance(inputs, list):
        raise ValueError("inputs alanı liste olmalı.")
    clean: list[dict] = []
    for idx, item in enumerate(inputs):
        if not isinstance(item, dict):
            raise ValueError(f"Geçersiz girdi girişi (indeks={idx}).")
        step = item.get("step")
        if not _is_strict_int(step) or step < 0:
            raise ValueError(f"Geçersiz girdi adımı (indeks={idx}): {step!r}")
        dx = _as_finite_float(item.get("dx"), f"inputs[{idx}].dx")
        dy = _as_finite_float(item.get("dy"), f"inputs[{idx}].dy")
        clean.append({"step": step, "dx": dx, "dy": dy})
    return clean


def _validate_frames(frames: object, label: str = "frames") -> list[dict]:
    if not isinstance(frames, list):
        raise ValueError(f"{label} alanı liste olmalı.")
    clean: list[dict] = []
    prev_step = -1
    for fidx, frame in enumerate(frames):
        if not isinstance(frame, dict):
            raise ValueError(f"Geçersiz kare girişi ({label}[{fidx}]).")
        step = frame.get("step")
        if not _is_strict_int(step) or step < 0 or step <= prev_step:
            raise ValueError(f"Geçersiz veya artmayan kare adımı ({label}[{fidx}]): {step!r}")
        prev_step = step
        nodes = frame.get("nodes")
        if not isinstance(nodes, list):
            raise ValueError(f"Kare nodes alanı liste olmalı ({label}[{fidx}]).")
        clean_nodes: list[dict] = []
        seen_ids: set[int] = set()
        for nidx, node in enumerate(nodes):
            if not isinstance(node, dict):
                raise ValueError(f"Geçersiz düğüm girişi ({label}[{fidx}].nodes[{nidx}]).")
            nid = node.get("id")
            if not _is_strict_int(nid) or nid < 1:
                raise ValueError(f"Geçersiz düğüm kimliği ({label}[{fidx}]): {nid!r}")
            if nid in seen_ids:
                raise ValueError(f"Yinelenen düğüm kimliği ({label}, step={step}): {nid}")
            seen_ids.add(nid)
            x = _as_finite_float(node.get("x"), f"{label}[{fidx}].nodes[{nidx}].x")
            y = _as_finite_float(node.get("y"), f"{label}[{fidx}].nodes[{nidx}].y")
            clean_nodes.append({"id": nid, "x": x, "y": y})
        clean.append({"step": step, "nodes": clean_nodes})
    return clean


def _atomic_write_text(target: Path, text: str) -> None:
    if target.is_symlink() or (target.exists() and not target.is_file()):
        raise ValueError(f"Hedef yol düzenli bir dosya değil: {target}")
    if not target.parent.is_dir():
        raise ValueError(f"Hedef dizin bulunamadı: {target.parent}")
    tmp_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            dir=target.parent,
            prefix=f".{target.name}.",
            suffix=".tmp",
            delete=False,
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(text)
            fh.flush()
            os.fsync(fh.fileno())
        os.replace(tmp_path, target)
        tmp_path = None
    finally:
        if tmp_path is not None and tmp_path.exists():
            tmp_path.unlink()


def _load_json(path: Path, label: str) -> object:
    if path.is_symlink() or not path.is_file():
        raise ValueError(f"{label} dosyası bulunamadı veya düzenli dosya değil: {path}")
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise ValueError(f"Bozuk {label} JSON verisi: {path}") from exc


def sanitize_text(text: str) -> str:
    if not isinstance(text, str):
        raise ValueError(f"Günlük satırı metin olmalı: {text!r}")
    text = URL_AUTH_RE.sub(r"\1<REDACTED_AUTH>@", text)
    text = PATH_RE.sub("<REDACTED_PATH>", text)
    text = EMAIL_RE.sub("<REDACTED_EMAIL>", text)
    return text


def sanitize_bundle(bundle: dict) -> dict:
    if not isinstance(bundle, dict):
        raise ValueError("Hata paketi JSON nesnesi olmalı.")
    if bundle.get("consent") is not True:
        raise PermissionError("Kullanıcı onayı olmadan hata kaydı paylaşılamaz.")
    try:
        json.dumps(bundle, allow_nan=False)
    except (TypeError, ValueError) as exc:
        raise ValueError("Hata paketi geçerli sonlu JSON değerleri içermeli.") from exc

    fmt = bundle.get("format", REPRO_FORMAT)
    if fmt != REPRO_FORMAT:
        raise ValueError(f"Desteklenmeyen hata paketi biçimi: {fmt!r}")
    engine_version = _validate_version(bundle.get("engine_version"))
    cleaned: dict = {
        "format": REPRO_FORMAT,
        "consent": True,
        "engine_version": engine_version,
        "inputs": _validate_inputs(bundle.get("inputs")),
    }
    if "assets" in bundle:
        cleaned["assets"] = _validate_assets(bundle["assets"])
    if "log" in bundle:
        logs = bundle["log"]
        if not isinstance(logs, list):
            raise ValueError("log alanı metin listesi olmalı.")
        cleaned["log"] = [sanitize_text(line) for line in logs]
    if "frames" in bundle:
        cleaned["frames"] = _validate_frames(bundle["frames"])
    return cleaned


def check_compatibility(bundle: dict, cur_version: str, cur_assets: dict[str, str]) -> list[str]:
    if not isinstance(bundle, dict):
        raise ValueError("Hata paketi JSON nesnesi olmalı.")
    current_ver = _validate_version(cur_version, label="cur_version")
    current_assets = _validate_assets(cur_assets, label="cur_assets")
    bundle_ver = (
        _validate_version(bundle["engine_version"]) if "engine_version" in bundle else None
    )
    bundle_assets = _validate_assets(bundle["assets"]) if "assets" in bundle else {}

    issues: list[str] = []
    if bundle_ver != current_ver:
        issues.append(f"version_mismatch:{bundle_ver}!={current_ver}")
    for path, digest in sorted(bundle_assets.items()):
        if path not in current_assets:
            issues.append(f"asset_missing:{path}")
        elif current_assets[path] != digest:
            issues.append(f"asset_changed:{path}")
    return issues


def find_first_divergence(
    expected_frames: list[dict],
    actual_frames: list[dict],
    eps: float = 1e-4,
) -> dict | None:
    tol = _as_finite_float(eps, "eps")
    if tol < 0.0:
        raise ValueError(f"eps negatif olamaz: {eps!r}")
    exp = _validate_frames(expected_frames, label="expected_frames")
    act = _validate_frames(actual_frames, label="actual_frames")

    common = min(len(exp), len(act))
    for i in range(common):
        ef = exp[i]
        af = act[i]
        if ef["step"] != af["step"]:
            raise ValueError(
                f"Kare adımları eşleşmiyor (indeks={i}): {ef['step']} != {af['step']}"
            )
        step = ef["step"]
        amap = {n["id"]: n for n in af["nodes"]}
        emap = {n["id"]: n for n in ef["nodes"]}
        for en in ef["nodes"]:
            an = amap.get(en["id"])
            if an is None or abs(en["x"] - an["x"]) > tol or abs(en["y"] - an["y"]) > tol:
                return {
                    "step": step,
                    "node_id": en["id"],
                    "expected": [en["x"], en["y"]],
                    "actual": [an["x"], an["y"]] if an is not None else None,
                }
        for an in af["nodes"]:
            if an["id"] not in emap:
                return {
                    "step": step,
                    "node_id": an["id"],
                    "expected": None,
                    "actual": [an["x"], an["y"]],
                }

    if len(act) < len(exp):
        ef = exp[common]
        if ef["nodes"]:
            en = ef["nodes"][0]
            return {
                "step": ef["step"],
                "node_id": en["id"],
                "expected": [en["x"], en["y"]],
                "actual": None,
            }
        return {"step": ef["step"], "node_id": None, "expected": None, "actual": None}
    if len(exp) < len(act):
        af = act[common]
        if af["nodes"]:
            an = af["nodes"][0]
            return {
                "step": af["step"],
                "node_id": an["id"],
                "expected": None,
                "actual": [an["x"], an["y"]],
            }
        return {"step": af["step"], "node_id": None, "expected": None, "actual": None}
    return None


def export_minimal_regression(bundle: dict, div: dict, out_script: Path) -> Path:
    if not isinstance(bundle, dict) or not isinstance(div, dict):
        raise ValueError("Hata paketi ve sapma bilgisi nesne olmalı.")
    if bundle.get("consent") is not True:
        raise PermissionError("Kullanıcı onayı olmadan hata kaydı paylaşılamaz.")
    clean_inputs = _validate_inputs(bundle.get("inputs"))

    fail_step = div.get("step")
    if not _is_strict_int(fail_step) or fail_step < 0:
        raise ValueError(f"Geçersiz sapma adımı (step): {fail_step!r}")
    fail_node = div.get("node_id")
    if not _is_strict_int(fail_node) or fail_node < 1:
        raise ValueError(f"Geçersiz sapma düğüm kimliği (node_id): {fail_node!r}")
    expected = div.get("expected")
    if not isinstance(expected, (list, tuple)) or len(expected) != 2:
        raise ValueError(f"Geçersiz beklenen konum (expected): {expected!r}")
    exp_pair = [
        _as_finite_float(expected[0], "div.expected[0]"),
        _as_finite_float(expected[1], "div.expected[1]"),
    ]

    minimal_inputs = [inp for inp in clean_inputs if inp["step"] <= fail_step]
    if [inp["step"] for inp in minimal_inputs] != list(range(fail_step + 1)):
        raise ValueError(
            f"Girdi adımları 0..{fail_step} aralığını eksiksiz ve tekrarsız kapsamalı."
        )

    code = (
        '"""Otomatik üretilen en küçük gerileme testi (#83)."""\n'
        f"INPUTS = {minimal_inputs!r}\n"
        f"FAIL_STEP = {fail_step!r}\n"
        f"FAIL_NODE = {fail_node!r}\n"
        f"EXPECTED = {exp_pair!r}\n"
        "x = 0.0\n"
        "for inp in INPUTS:\n"
        "    x = round(x + inp['dx'] * 0.5, 4)\n"
        "assert len(INPUTS) == FAIL_STEP + 1\n"
        "assert abs(x - EXPECTED[0]) < 1e-4, f'Sapma: {x} != {EXPECTED[0]}'\n"
        "print(f'REGRESSION_MIN_OK steps={len(INPUTS)} node={FAIL_NODE} x={x:.2f}')\n"
    )
    ast.parse(code)
    target = Path(out_script)
    _atomic_write_text(target, code)
    return target


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--sanitize", default="")
    p.add_argument("--check-compat", default="")
    p.add_argument("--diff", default="")
    p.add_argument("--export-regression", default="")
    p.add_argument("--actual", default="")
    p.add_argument("--engine-version", default="")
    p.add_argument("--assets", default="")
    p.add_argument("--out", default="")
    p.add_argument("--eps", type=float, default=1e-4)
    args = p.parse_args()

    try:
        actions = (
            int(bool(args.sanitize))
            + int(bool(args.check_compat))
            + int(bool(args.diff))
            + int(bool(args.export_regression))
        )
        if actions != 1:
            raise ValueError(
                "Tam bir eylem seçilmeli: --sanitize, --check-compat, --diff veya --export-regression"
            )
        if args.sanitize:
            if args.actual or args.engine_version or args.assets or args.eps != 1e-4:
                raise ValueError("--sanitize için desteklenmeyen seçenek verildi.")
            raw = _load_json(Path(args.sanitize), "hata paketi")
            cleaned = sanitize_bundle(raw)
            out_json = json.dumps(cleaned, ensure_ascii=False, indent=2)
            if args.out:
                _atomic_write_text(Path(args.out), out_json + "\n")
            print(out_json)
        elif args.check_compat:
            if args.actual or args.out or args.eps != 1e-4 or not args.engine_version:
                raise ValueError("--check-compat için --engine-version zorunludur ve diğer seçenekler kullanılamaz.")
            raw = _load_json(Path(args.check_compat), "hata paketi")
            cur_assets = _load_json(Path(args.assets), "varlık özetleri") if args.assets else {}
            issues = check_compatibility(raw, args.engine_version, cur_assets)
            print(json.dumps({"issues": issues}, ensure_ascii=False, indent=2))
        elif args.diff:
            if args.engine_version or args.assets or args.out or not args.actual:
                raise ValueError("--diff için --actual zorunludur ve --engine-version/--assets/--out kullanılamaz.")
            exp_frames = _load_json(Path(args.diff), "beklenen kareler")
            act_frames = _load_json(Path(args.actual), "gerçek kareler")
            div = find_first_divergence(exp_frames, act_frames, eps=args.eps)
            print(json.dumps({"divergence": div}, ensure_ascii=False, indent=2))
        else:
            if args.engine_version or args.assets or not args.actual or not args.out:
                raise ValueError("--export-regression için --actual ve --out zorunludur.")
            raw = _load_json(Path(args.export_regression), "hata paketi")
            cleaned = sanitize_bundle(raw)
            if "frames" not in cleaned:
                raise ValueError("--export-regression için hata paketinde frames alanı zorunludur.")
            act_frames = _load_json(Path(args.actual), "gerçek kareler")
            div = find_first_divergence(cleaned["frames"], act_frames, eps=args.eps)
            if div is None:
                raise ValueError("Karşılaştırılan karelerde sapma bulunamadı.")
            out_path = export_minimal_regression(cleaned, div, Path(args.out))
            print(json.dumps({"divergence": div, "script": str(out_path)}, ensure_ascii=False, indent=2))
    except (PermissionError, ValueError, OSError) as exc:
        raise SystemExit(f"Hata: {exc}") from exc


if __name__ == "__main__":
    main()
