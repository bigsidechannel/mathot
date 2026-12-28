"""#74: İki proje/sahne kopyasını kimlikle karşılaştır, çakışmaları yan yana göster ve güvenle birleştir."""
import argparse
import json
import math
import os
from pathlib import Path
import struct
import sys
import tempfile

FIELDS = ("parent_id", "x", "y", "radians", "sx", "sy", "visible", "name", "asset")
FLOAT_FIELDS = ("x", "y", "radians", "sx", "sy")
MT_SCENE_MAX_BYTES = 16 * 1024 * 1024
MT_SCENE_NODE_NAME_MAX = 96
MT_SCENE_ASSET_PATH_MAX = 256
UINT64_MAX = 0xFFFFFFFFFFFFFFFF
VALID_CHOICES = frozenset(("left", "right", "keep", "delete"))
FIELD_CONFLICT_CHOICES = frozenset(("left", "right"))
HEX_DIGITS = frozenset("0123456789abcdefABCDEF")
ASCII_DIGITS = frozenset("0123456789")


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & UINT64_MAX
    return f"{h:016x}"


def hex_to_float(hx: str) -> float:
    if not isinstance(hx, str) or len(hx) != 8 or any(ch not in HEX_DIGITS for ch in hx):
        raise ValueError(f"Geçersiz 32-bit hex float değeri: {hx!r}")
    val = struct.unpack(">f", bytes.fromhex(hx))[0]
    if not math.isfinite(val):
        raise ValueError(f"Sonlu olmayan float değeri reddedildi: {hx}")
    return val


def _parse_u64(raw: str, *, allow_zero: bool, label: str) -> int:
    if (
        not isinstance(raw, str)
        or not (1 <= len(raw) <= 20)
        or any(ch not in ASCII_DIGITS for ch in raw)
    ):
        raise ValueError(f"Geçersiz {label} değeri: {raw!r}")
    val = int(raw)
    if val > UINT64_MAX or (not allow_zero and val == 0):
        raise ValueError(f"Aralık dışı {label} değeri: {raw}")
    return val


def _is_safe_rel_path(rel: str) -> bool:
    if not rel or rel.startswith(("/", "\\")) or "\\" in rel or ":" in rel or "|" in rel:
        return False
    if any(ord(ch) < 32 or ord(ch) == 127 for ch in rel):
        return False
    parts = rel.split("/")
    return all(part not in ("", ".", "..") for part in parts)


def _validate_node_fields(nid: int, node: dict) -> dict:
    if not isinstance(nid, int) or isinstance(nid, bool) or not (1 <= nid <= UINT64_MAX):
        raise ValueError(f"Geçersiz düğüm kimliği: {nid!r}")
    pid = _parse_u64(node["parent_id"], allow_zero=True, label="parent_id")
    if pid == nid:
        raise ValueError(f"Düğüm kendisinin ebeveyni olamaz: id={nid}")
    for f in FLOAT_FIELDS:
        hex_to_float(node[f])
    if node["visible"] not in ("0", "1"):
        raise ValueError(f"Geçersiz visible değeri (id={nid}): {node['visible']!r}")
    name = node["name"]
    if (
        not isinstance(name, str)
        or not name
        or "|" in name
        or any(ord(ch) < 32 or ord(ch) == 127 for ch in name)
        or len(name.encode("utf-8")) >= MT_SCENE_NODE_NAME_MAX
    ):
        raise ValueError(f"Geçersiz düğüm adı (id={nid}): {name!r}")
    asset = node["asset"]
    if not isinstance(asset, str) or len(asset.encode("utf-8")) >= MT_SCENE_ASSET_PATH_MAX:
        raise ValueError(f"Geçersiz varlık yolu (id={nid}): {asset!r}")
    if asset and not _is_safe_rel_path(asset):
        raise ValueError(f"Güvensiz varlık yolu (id={nid}): {asset!r}")
    return {
        "id": nid,
        "parent_id": str(pid),
        "x": node["x"].lower(),
        "y": node["y"].lower(),
        "radians": node["radians"].lower(),
        "sx": node["sx"].lower(),
        "sy": node["sy"].lower(),
        "visible": node["visible"],
        "name": name,
        "asset": asset,
    }


def _find_hierarchy_conflicts(nodes: dict[int, dict]) -> list[dict]:
    conflicts: list[dict] = []
    # 0=UNSEEN, 1=VISITING, 2=DONE (özyinelemesiz graf taraması)
    marks: dict[int, int] = {}
    cycle_ids: set[int] = set()
    for nid in sorted(nodes):
        pid = int(nodes[nid]["parent_id"])
        if pid != 0 and pid not in nodes:
            conflicts.append({"id": nid, "parent_id": pid, "kind": "missing_parent"})
            continue
        if marks.get(nid, 0) != 0:
            continue
        path: list[int] = []
        index_in_path: dict[int, int] = {}
        cur = nid
        while cur != 0 and cur in nodes and marks.get(cur, 0) == 0:
            marks[cur] = 1
            index_in_path[cur] = len(path)
            path.append(cur)
            cur = int(nodes[cur]["parent_id"])
        if cur != 0 and cur in nodes and marks.get(cur, 0) == 1:
            start = index_in_path[cur]
            for cid in path[start:]:
                cycle_ids.add(cid)
        for visited in path:
            marks[visited] = 2
    for cid in sorted(cycle_ids):
        conflicts.append(
            {"id": cid, "parent_id": int(nodes[cid]["parent_id"]), "kind": "parent_cycle"}
        )
    return conflicts


def validate_scene_graph(nodes: dict[int, dict]) -> None:
    for nid, node in sorted(nodes.items()):
        _validate_node_fields(nid, node)
    conflicts = _find_hierarchy_conflicts(nodes)
    if conflicts:
        first = conflicts[0]
        if first["kind"] == "missing_parent":
            raise ValueError(
                f"Eksik ebeveyn düğüm: id={first['id']} parent_id={first['parent_id']}"
            )
        raise ValueError(
            f"Ebeveyn döngüsü tespit edildi: id={first['id']} parent_id={first['parent_id']}"
        )


def parse_scene(path: Path) -> dict[int, dict]:
    if not path.is_file():
        raise ValueError(f"Sahne dosyası bulunamadı veya düzenli dosya değil: {path}")
    size = path.stat().st_size
    if size > MT_SCENE_MAX_BYTES:
        raise ValueError(f"Sahne dosyası boyut sınırını aşıyor: {path}")
    raw = path.read_bytes()
    if len(raw) > MT_SCENE_MAX_BYTES:
        raise ValueError(f"Sahne dosyası boyut sınırını aşıyor: {path}")
    if b"\x00" in raw:
        raise ValueError(f"Sahne dosyası bozuk ikili veri (NUL) içeriyor: {path}")
    hdr = b"mathot-scene-v1\nchecksum="
    if not raw.startswith(hdr) or len(raw) < len(hdr) + 17:
        raise ValueError(f"Geçersiz sahne biçimi: {path}")
    sum_bytes = raw[len(hdr):len(hdr) + 16]
    if raw[len(hdr) + 16:len(hdr) + 17] != b"\n":
        raise ValueError(f"Geçersiz sağlama toplamı satırı: {path}")
    hex_bytes = b"0123456789abcdefABCDEF"
    if any(b not in hex_bytes for b in sum_bytes):
        raise ValueError(f"Geçersiz sağlama toplamı biçimi: {path}")
    body = raw[len(hdr) + 17:]
    if body and not body.endswith(b"\n"):
        raise ValueError(f"Eksik son satır sonu: {path}")
    if b"\r" in body:
        raise ValueError(f"Geçersiz satır sonu (CR): {path}")
    if fnv1a_64(body) != sum_bytes.decode("ascii").lower():
        raise ValueError(f"Sahne sağlama toplamı uyuşmuyor: {path}")
    try:
        text = body.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise ValueError(f"Sahne dosyası geçersiz UTF-8 içeriyor: {path}") from exc

    nodes: dict[int, dict] = {}
    if text:
        for line in text[:-1].split("\n"):
            if not line:
                raise ValueError(f"Sahne dosyasında boş düğüm satırı: {path}")
            p = line.split("|")
            if len(p) != 10:
                raise ValueError(f"Bozuk düğüm satırı: {line}")
            nid = _parse_u64(p[0], allow_zero=False, label="id")
            if nid in nodes:
                raise ValueError(f"Yinelenen düğüm kimliği: {nid}")
            raw_node = {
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
            nodes[nid] = _validate_node_fields(nid, raw_node)
    validate_scene_graph(nodes)
    return nodes


def write_scene_atomic(path: Path, nodes: dict[int, dict]) -> None:
    if path.exists() and not path.is_file():
        raise ValueError(f"Hedef yol düzenli bir dosya değil: {path}")
    if not path.parent.is_dir():
        raise ValueError(f"Hedef üst dizin bulunamadı: {path.parent}")
    validate_scene_graph(nodes)
    lines = []
    for nid in sorted(nodes):
        n = _validate_node_fields(nid, nodes[nid])
        lines.append(
            f"{n['id']}|{n['parent_id']}|{n['x']}|{n['y']}|{n['radians']}|"
            f"{n['sx']}|{n['sy']}|{n['visible']}|{n['name']}|{n['asset']}"
        )
    body = ("\n".join(lines) + ("\n" if lines else "")).encode("utf-8")
    out = f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body
    tmp_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb",
            dir=path.parent,
            prefix=f".{path.name}.",
            suffix=".tmp",
            delete=False,
        ) as fh:
            tmp_path = Path(fh.name)
            fh.write(out)
            fh.flush()
            os.fsync(fh.fileno())
        os.replace(tmp_path, path)
        tmp_path = None
    finally:
        if tmp_path is not None and tmp_path.exists():
            tmp_path.unlink()


def pretty_val(field: str, raw: str) -> str:
    if field in FLOAT_FIELDS:
        return f"{hex_to_float(raw):.4f}"
    return raw


def parse_choices(items: list[str]) -> dict[int, str]:
    choices: dict[int, str] = {}
    for item in items:
        if "=" not in item:
            raise ValueError(f"Geçersiz --choose biçimi (<id>=<secim> bekleniyor): {item!r}")
        raw_id, val = item.split("=", 1)
        nid = _parse_u64(raw_id, allow_zero=False, label="choose id")
        if val not in VALID_CHOICES:
            raise ValueError(f"Geçersiz --choose değeri ({sorted(VALID_CHOICES)}): {item!r}")
        if nid in choices and choices[nid] != val:
            raise ValueError(f"Çelişen --choose tekrarı: id={nid} ({choices[nid]} vs {val})")
        choices[nid] = val
    return choices


def _validate_choices_map(choices: dict[int, str]) -> dict[int, str]:
    clean: dict[int, str] = {}
    for nid, val in choices.items():
        if not isinstance(nid, int) or isinstance(nid, bool) or not (1 <= nid <= UINT64_MAX):
            raise ValueError(f"Geçersiz seçim kimliği: {nid!r}")
        if val not in VALID_CHOICES:
            raise ValueError(f"Geçersiz seçim değeri (id={nid}): {val!r}")
        clean[nid] = val
    return clean


def compare_and_merge(
    base: dict[int, dict],
    left: dict[int, dict],
    right: dict[int, dict],
    choices: dict[int, str],
) -> tuple[dict, dict[int, dict]]:
    clean_choices = _validate_choices_map(choices)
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
            edited_side = "right" if l is None else "left"
            if other != b:
                choice = clean_choices.get(nid)
                delete_edit_conflicts.append(
                    {
                        "id": nid,
                        "deleted_in": deleted_side,
                        "edited_in": edited_side,
                        "choice": choice or "unresolved",
                    }
                )
                if choice in ("keep", edited_side):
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
                choice = clean_choices.get(nid)
                if choice is not None and choice not in FIELD_CONFLICT_CHOICES:
                    raise ValueError(
                        f"Alan çakışması için geçersiz seçim (id={nid}, yalnız left/right): {choice}"
                    )
                field_conflicts.append(
                    {
                        "id": nid,
                        "field": "node",
                        "base": None,
                        "left": l["name"],
                        "right": r["name"],
                        "choice": choice or "unresolved",
                    }
                )
                if choice == "right":
                    merged[nid] = dict(r)
                else:
                    merged[nid] = dict(l)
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
                choice = clean_choices.get(nid)
                if choice is not None and choice not in FIELD_CONFLICT_CHOICES:
                    raise ValueError(
                        f"Alan çakışması için geçersiz seçim (id={nid}, yalnız left/right): {choice}"
                    )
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

    hierarchy_conflicts = _find_hierarchy_conflicts(merged)
    report = {
        "changed_ids": changed_ids,
        "field_conflicts": field_conflicts,
        "delete_edit_conflicts": delete_edit_conflicts,
        "hierarchy_conflicts": hierarchy_conflicts,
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

    try:
        out_path = Path(args.out) if args.out else None
        if out_path is not None and not args.cancel and out_path.exists() and not out_path.is_file():
            raise ValueError(f"Hedef çıktı yolu düzenli bir dosya değil: {out_path}")
        choices = parse_choices(args.choose)
        base = parse_scene(Path(args.base))
        left = parse_scene(Path(args.left))
        right = parse_scene(Path(args.right))
        report, merged = compare_and_merge(base, left, right, choices)

        unresolved = any(
            c["choice"] == "unresolved"
            for c in report["field_conflicts"] + report["delete_edit_conflicts"]
        )
        has_hierarchy = bool(report["hierarchy_conflicts"])
        report["written"] = False
        if out_path is not None and not args.cancel and not unresolved and not has_hierarchy:
            write_scene_atomic(out_path, merged)
            report["written"] = True
    except (ValueError, OSError) as exc:
        raise SystemExit(f"Hata: {exc}") from exc

    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=2))
    else:
        print(
            f"changed={report['changed_ids']} field_conflicts={len(report['field_conflicts'])} "
            f"del_edit={len(report['delete_edit_conflicts'])} "
            f"hierarchy={len(report['hierarchy_conflicts'])} written={report['written']}"
        )
    if out_path is not None and not args.cancel and (unresolved or has_hierarchy):
        print(
            "Hata: Çözülmemiş sahne veya ebeveyn çakışması nedeniyle çıktı yazılmadı.",
            file=sys.stderr,
        )
        raise SystemExit(2)


if __name__ == "__main__":
    main()
