"""#74: İki proje/sahne kopyasını kimlikle karşılaştır, çakışmaları yan yana göster ve güvenle birleştir."""
import argparse
import json
from pathlib import Path
import struct

FIELDS = ("parent_id", "x", "y", "radians", "sx", "sy", "visible", "name", "asset")


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def hex_to_float(hx: str) -> float:
    return struct.unpack("<f", bytes.fromhex(hx))[0]


def parse_scene(path: Path) -> dict[int, dict]:
    lines = path.read_text(encoding="utf-8").splitlines()
    if len(lines) < 2 or lines[0] != "mathot-scene-v1":
        raise ValueError(f"Geçersiz sahne biçimi: {path}")
    nodes: dict[int, dict] = {}
    for line in lines[2:]:
        if not line.strip():
            continue
        p = line.split("|")
        if len(p) < 10:
            raise ValueError(f"Bozuk düğüm satırı: {line}")
        nid = int(p[0])
        nodes[nid] = {
            "id": nid,
            "parent_id": p[1],
            "x": p[2],
            "y": p[3],
            "radians": p[4],
            "sx": p[5],
            "sy": p[6],
            "visible": p[7],
            "name": p[8],
            "asset": p[9],
        }
    return nodes


def write_scene_atomic(path: Path, nodes: dict[int, dict]) -> None:
    lines = []
    for nid in sorted(nodes):
        n = nodes[nid]
        lines.append(
            f"{n['id']}|{n['parent_id']}|{n['x']}|{n['y']}|{n['radians']}|"
            f"{n['sx']}|{n['sy']}|{n['visible']}|{n['name']}|{n['asset']}"
        )
    body = ("\n".join(lines) + ("\n" if lines else "")).encode("utf-8")
    out = f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    tmp = Path(str(path) + ".tmp")
    tmp.write_bytes(out)
    tmp.replace(path)


def pretty_val(field: str, raw: str) -> str:
    if field in ("x", "y", "radians", "sx", "sy"):
        return f"{hex_to_float(raw):.4f}"
    return raw


def compare_and_merge(
    base: dict[int, dict],
    left: dict[int, dict],
    right: dict[int, dict],
    choices: dict[int, str],
) -> tuple[dict, dict[int, dict]]:
    all_ids = sorted(set(base) | set(left) | set(right))
    changed_ids: list[int] = []
    field_conflicts: list[dict] = []
    delete_edit_conflicts: list[dict] = []
    merged: dict[int, dict] = {}

    for nid in all_ids:
        b = base.get(nid)
        l = left.get(nid)
        r = right.get(nid)
        if b == l == r:
            if b is not None:
                merged[nid] = dict(b)
            continue
        changed_ids.append(nid)

        # Silme / düzenleme çakışması
        if b is not None and (l is None) != (r is None):
            other = r if l is None else l
            deleted_side = "left" if l is None else "right"
            if other != b:
                choice = choices.get(nid)
                delete_edit_conflicts.append(
                    {
                        "id": nid,
                        "deleted_in": deleted_side,
                        "edited_in": "right" if l is None else "left",
                        "choice": choice or "unresolved",
                    }
                )
                if choice in ("keep", "right" if l is None else "left"):
                    merged[nid] = dict(other)
                elif choice in ("delete", deleted_side):
                    pass
                continue
            # Diğer tarafta değişiklik yoksa temiz silme
            continue

        if l is None and r is None:
            continue
        if b is None:
            # Yeni eklenen nesne
            if l is not None and r is None:
                merged[nid] = dict(l)
            elif r is not None and l is None:
                merged[nid] = dict(r)
            elif l == r:
                merged[nid] = dict(l)
            else:
                choice = choices.get(nid)
                field_conflicts.append(
                    {"id": nid, "field": "node", "base": None, "left": l["name"], "right": r["name"], "choice": choice or "unresolved"}
                )
                merged[nid] = dict(r if choice == "right" else l)
            continue

        # İki tarafta da mevcut: alan bazlı 3-yollu birleştirme
        res = dict(b)
        for f in FIELDS:
            bv, lv, rv = b[f], l[f], r[f]
            if lv == rv:
                res[f] = lv
            elif lv == bv:
                res[f] = rv
            elif rv == bv:
                res[f] = lv
            else:
                choice = choices.get(nid)
                field_conflicts.append(
                    {
                        "id": nid,
                        "field": f,
                        "base": pretty_val(f, bv),
                        "left": pretty_val(f, lv),
                        "right": pretty_val(f, rv),
                        "choice": choice or "unresolved",
                    }
                )
                res[f] = rv if choice == "right" else lv
        merged[nid] = res

    report = {
        "changed_ids": changed_ids,
        "field_conflicts": field_conflicts,
        "delete_edit_conflicts": delete_edit_conflicts,
        "merged_count": len(merged),
    }
    return report, merged


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--base", required=True)
    p.add_argument("--left", required=True)
    p.add_argument("--right", required=True)
    p.add_argument("--out", default="")
    p.add_argument("--choose", action="append", default=[])
    p.add_argument("--cancel", action="store_true")
    p.add_argument("--json", action="store_true")
    args = p.parse_args()

    choices: dict[int, str] = {}
    for item in args.choose:
        if "=" in item:
            k, v = item.split("=", 1)
            choices[int(k)] = v

    base = parse_scene(Path(args.base))
    left = parse_scene(Path(args.left))
    right = parse_scene(Path(args.right))
    report, merged = compare_and_merge(base, left, right, choices)

    unresolved = any(
        c["choice"] == "unresolved"
        for c in report["field_conflicts"] + report["delete_edit_conflicts"]
    )
    report["written"] = False
    if args.out and not args.cancel and not unresolved:
        write_scene_atomic(Path(args.out), merged)
        report["written"] = True

    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=2))
    else:
        print(
            f"changed={report['changed_ids']} field_conflicts={len(report['field_conflicts'])} "
            f"del_edit={len(report['delete_edit_conflicts'])} written={report['written']}"
        )


if __name__ == "__main__":
    main()
