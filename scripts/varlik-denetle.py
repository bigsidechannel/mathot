"""#72: Proje varlık bağımlılık denetleyicisi (kullanılan, eksik, yinelenen, kullanılmayan, harf çakışması) ve onarıcı."""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def sha256_bytes(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def is_safe_rel_path(rel: str, prefix: str = "") -> bool:
    if not rel or rel.startswith(("/", "\\")) or "\\" in rel or ":" in rel:
        return False
    if any(ord(c) < 32 for c in rel):
        return False
    if prefix and (not rel.startswith(prefix) or len(rel) <= len(prefix)):
        return False
    parts = rel.split("/")
    return all(part not in ("", ".", "..") for part in parts)


def parse_checksummed_lines(path: Path, tag: str) -> list[str]:
    if not path.is_file():
        raise SystemExit(f"Hata: Dosya bulunamadı veya düzenli dosya değil: {path}")
    raw = path.read_bytes()
    if b"\x00" in raw:
        raise SystemExit(f"Hata: Bozuk ikili içerik (NUL baytı): {path}")
    hdr = f"{tag}\nchecksum=".encode("utf-8")
    if not raw.startswith(hdr) or len(raw) < len(hdr) + 17:
        raise SystemExit(f"Hata: Geçersiz dosya başlığı ({tag} bekleniyordu): {path}")
    sum_bytes = raw[len(hdr):len(hdr) + 16]
    if raw[len(hdr) + 16:len(hdr) + 17] != b"\n":
        raise SystemExit(f"Hata: Geçersiz sağlama toplamı satırı: {path}")
    hex_digits = b"0123456789abcdefABCDEF"
    if not all(b in hex_digits for b in sum_bytes):
        raise SystemExit(f"Hata: Geçersiz sağlama toplamı biçimi: {path}")
    body = raw[len(hdr) + 17:]
    if body and not body.endswith(b"\n"):
        raise SystemExit(f"Hata: Eksik satır sonu veya bozuk dosya: {path}")
    if fnv1a_64(body) != sum_bytes.decode("ascii").lower():
        raise SystemExit(f"Hata: Sağlama toplamı uyuşmuyor veya bozuk dosya: {path}")
    try:
        text = body.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise SystemExit(f"Hata: Geçersiz UTF-8 içeriği: {path}") from exc
    return text.splitlines()


def validate_project_header(proj_dir: Path) -> str:
    proj_file = proj_dir / "project.mtproj"
    if not proj_dir.is_dir() or not proj_file.is_file():
        raise SystemExit(f"Hata: Geçerli proje dizini veya project.mtproj bulunamadı: {proj_dir}")
    lines = parse_checksummed_lines(proj_file, "mathot-project-v1")
    fields: dict[str, str] = {}
    for line in lines:
        if "=" not in line:
            raise SystemExit(f"Hata: Bozuk proje üstveri satırı: {proj_file}")
        key, val = line.split("=", 1)
        fields[key] = val
    for req in ("name", "engine", "main_scene"):
        if not fields.get(req):
            raise SystemExit(f"Hata: Proje üstverisinde eksik alan ({req}): {proj_file}")
    main_scene = fields["main_scene"]
    if not is_safe_rel_path(main_scene) or not (proj_dir / main_scene).is_file():
        raise SystemExit(f"Hata: Ana sahne eksik veya geçersiz: {main_scene}")
    return main_scene


def collect_refs(proj_dir: Path) -> dict[str, set[str]]:
    validate_project_header(proj_dir)
    scenes_dir = proj_dir / "scenes"
    if not scenes_dir.is_dir():
        raise SystemExit(f"Hata: Sahne dizini (scenes) bulunamadı: {scenes_dir}")
    refs: dict[str, set[str]] = defaultdict(set)
    for sc in sorted(scenes_dir.glob("*.mtscene")):
        if not sc.is_file():
            raise SystemExit(f"Hata: Sahne yolu düzenli dosya değil: {sc}")
        rel_sc = sc.relative_to(proj_dir).as_posix()
        for line in parse_checksummed_lines(sc, "mathot-scene-v1"):
            parts = line.split("|")
            if len(parts) != 10 or not parts[8].strip() or parts[7] not in ("0", "1"):
                raise SystemExit(f"Hata: Bozuk sahne düğüm satırı: {sc}")
            asset = parts[9].strip()
            if asset:
                if not is_safe_rel_path(asset):
                    raise SystemExit(f"Hata: Geçersiz sahne varlık yolu ({asset}): {sc}")
                if asset.startswith("assets/"):
                    refs[asset].add(rel_sc)
        rules = Path(str(sc) + ".rules")
        if rules.exists():
            if not rules.is_file():
                raise SystemExit(f"Hata: Kural yolu düzenli dosya değil: {rules}")
            for line in parse_checksummed_lines(rules, "mathot-rules-v1"):
                parts = line.split("|", 7)
                if len(parts) < 7 or parts[0] != "rule":
                    raise SystemExit(f"Hata: Bozuk kural satırı: {rules}")
                payload = parts[7].strip() if len(parts) == 8 else ""
                if payload.startswith("assets/"):
                    if not is_safe_rel_path(payload, "assets/"):
                        raise SystemExit(f"Hata: Geçersiz kural varlık yolu ({payload}): {rules}")
                    refs[payload].add(rel_sc)
                elif payload.startswith(("../", "/")) or "/../" in payload:
                    raise SystemExit(f"Hata: Güvensiz kural yolu ({payload}): {rules}")
    return refs


def audit_project(proj_dir: Path) -> dict:
    refs = collect_refs(proj_dir)
    assets_dir = proj_dir / "assets"
    disk_files: list[str] = []
    lower_map: dict[str, list[str]] = defaultdict(list)
    hash_map: dict[str, list[str]] = defaultdict(list)

    if assets_dir.is_dir():
        for p in sorted(assets_dir.rglob("*")):
            if p.is_file():
                rel = p.relative_to(proj_dir).as_posix()
                disk_files.append(rel)
                lower_map[rel.lower()].append(rel)
                hash_map[sha256_bytes(p)].append(rel)

    disk_set = set(disk_files)

    used: dict[str, list[str]] = {}
    missing: dict[str, list[str]] = {}
    case_conflicts: list[dict] = []

    for low, paths in sorted(lower_map.items()):
        if len(paths) > 1:
            case_conflicts.append({"kind": "disk_collision", "paths": paths})

    matched_disk: set[str] = set()
    for ref, scenes in sorted(refs.items()):
        slist = sorted(scenes)
        if ref in disk_set:
            used[ref] = slist
            matched_disk.add(ref)
        elif ref.lower() in lower_map:
            actual = lower_map[ref.lower()][0]
            case_conflicts.append(
                {"kind": "ref_case_mismatch", "ref": ref, "actual": actual, "scenes": slist}
            )
            matched_disk.add(actual)
        else:
            missing[ref] = slist

    unused = sorted(f for f in disk_files if f not in matched_disk)
    duplicates = [sorted(v) for v in hash_map.values() if len(v) > 1]

    return {
        "used": used,
        "missing": missing,
        "duplicates": duplicates,
        "unused": unused,
        "case_conflicts": case_conflicts,
    }


def validate_remaps(proj_dir: Path, remaps: list[str]) -> dict[str, str]:
    parsed: dict[str, str] = {}
    for item in remaps:
        if "=" not in item:
            raise SystemExit(f"Hata: Geçersiz --remap argümanı veya hedef varlık eksik: {item}")
        old, new = item.split("=", 1)
        if (not is_safe_rel_path(old, "assets/") or
                not is_safe_rel_path(new, "assets/") or
                not (proj_dir / new).is_file()):
            raise SystemExit(f"Hata: Geçersiz --remap argümanı veya hedef varlık eksik: {item}")
        parsed[old] = new
    return parsed


def rewrite_scene(path: Path, mapping: dict[str, str]) -> bool:
    lines = parse_checksummed_lines(path, "mathot-scene-v1")
    body_lines = []
    changed = False
    for line in lines:
        parts = line.split("|")
        if len(parts) == 10 and parts[9] in mapping:
            parts[9] = mapping[parts[9]]
            changed = True
        body_lines.append("|".join(parts))
    if not changed:
        return False
    body = (("\n".join(body_lines) + "\n").encode("utf-8")) if body_lines else b""
    out = f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    tmp = Path(str(path) + ".tmp")
    tmp.write_bytes(out)
    tmp.replace(path)
    return True


def rewrite_rules(path: Path, mapping: dict[str, str]) -> bool:
    if not path.exists():
        return False
    lines = parse_checksummed_lines(path, "mathot-rules-v1")
    body_lines = []
    changed = False
    for line in lines:
        parts = line.split("|", 7)
        if len(parts) == 8 and parts[7] in mapping:
            parts[7] = mapping[parts[7]]
            changed = True
        body_lines.append("|".join(parts))
    if not changed:
        return False
    body = (("\n".join(body_lines) + "\n").encode("utf-8")) if body_lines else b""
    out = f"mathot-rules-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    tmp = Path(str(path) + ".tmp")
    tmp.write_bytes(out)
    tmp.replace(path)
    return True


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("project")
    p.add_argument("--repair", action="store_true")
    p.add_argument("--remap", action="append", default=[])
    p.add_argument("--json", action="store_true")
    p.add_argument("--check", action="store_true")
    args = p.parse_args()

    proj = Path(args.project).resolve()
    report = audit_project(proj)
    user_remaps = validate_remaps(proj, args.remap)

    if args.repair:
        mapping: dict[str, str] = {}
        for c in report["case_conflicts"]:
            if c["kind"] == "ref_case_mismatch":
                mapping[c["ref"]] = c["actual"]
        mapping.update(user_remaps)
        for sc in sorted((proj / "scenes").glob("*.mtscene")):
            rewrite_scene(sc, mapping)
            rewrite_rules(Path(str(sc) + ".rules"), mapping)
        report = audit_project(proj)

    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=2))
    else:
        print(
            f"used={len(report['used'])} missing={len(report['missing'])} "
            f"duplicates={len(report['duplicates'])} unused={len(report['unused'])} "
            f"case_conflicts={len(report['case_conflicts'])}"
        )

    if args.check and (report["missing"] or report["case_conflicts"]):
        raise SystemExit(1)


if __name__ == "__main__":
    main()
