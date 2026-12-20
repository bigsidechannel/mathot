"""#72: Proje varlık bağımlılık denetleyicisi (kullanılan, eksik, yinelenen, kullanılmayan, harf çakışması) ve onarıcı."""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import sys


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def sha256_bytes(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def collect_refs(proj_dir: Path) -> dict[str, set[str]]:
    refs: dict[str, set[str]] = defaultdict(set)
    scenes_dir = proj_dir / "scenes"
    if not scenes_dir.is_dir():
        return refs
    for sc in sorted(scenes_dir.glob("*.mtscene")):
        rel_sc = sc.relative_to(proj_dir).as_posix()
        for line in sc.read_text(encoding="utf-8").splitlines():
            if "|" in line and not line.startswith(("mathot-", "checksum=")):
                parts = line.split("|")
                if len(parts) >= 10:
                    asset = parts[9].strip()
                    if asset.startswith("assets/"):
                        refs[asset].add(rel_sc)
        rules = Path(str(sc) + ".rules")
        if rules.exists():
            for line in rules.read_text(encoding="utf-8").splitlines():
                if line.startswith("rule|"):
                    parts = line.split("|")
                    if len(parts) >= 8:
                        payload = parts[7].strip()
                        if payload.startswith("assets/"):
                            refs[payload].add(rel_sc)
    return refs


def audit_project(proj_dir: Path) -> dict:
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

    refs = collect_refs(proj_dir)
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


def rewrite_scene(path: Path, mapping: dict[str, str]) -> bool:
    lines = path.read_text(encoding="utf-8").splitlines()
    if len(lines) < 2 or not lines[0].startswith("mathot-scene-v1"):
        return False
    body_lines = []
    changed = False
    for line in lines[2:]:
        parts = line.split("|")
        if len(parts) >= 10 and parts[9] in mapping:
            parts[9] = mapping[parts[9]]
            changed = True
        body_lines.append("|".join(parts))
    if not changed:
        return False
    body = ("\n".join(body_lines) + "\n").encode("utf-8")
    out = f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    tmp = Path(str(path) + ".tmp")
    tmp.write_bytes(out)
    tmp.replace(path)
    return True


def rewrite_rules(path: Path, mapping: dict[str, str]) -> bool:
    if not path.exists():
        return False
    lines = path.read_text(encoding="utf-8").splitlines()
    if len(lines) < 2 or not lines[0].startswith("mathot-rules-v1"):
        return False
    body_lines = []
    changed = False
    for line in lines[2:]:
        parts = line.split("|")
        if len(parts) >= 8 and parts[7] in mapping:
            parts[7] = mapping[parts[7]]
            changed = True
        body_lines.append("|".join(parts))
    if not changed:
        return False
    body = ("\n".join(body_lines) + "\n").encode("utf-8")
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
    args = p.parse_args()

    proj = Path(args.project).resolve()
    report = audit_project(proj)

    if args.repair:
        mapping: dict[str, str] = {}
        for c in report["case_conflicts"]:
            if c["kind"] == "ref_case_mismatch":
                mapping[c["ref"]] = c["actual"]
        for item in args.remap:
            if "=" in item:
                old, new = item.split("=", 1)
                mapping[old] = new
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


if __name__ == "__main__":
    main()
