"""#76: Görsel atlasını ızgara+boşlukla dilimle, pivot ata, yeniden içe aktarımda kimlik koru ve hatalı aktarımı geri al."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def png_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    if len(data) < 24 or data[:8] != PNG_SIG or data[12:16] != b"IHDR":
        raise ValueError(f"Geçersiz PNG: {path}")
    w, h = struct.unpack(">II", data[16:24])
    if w == 0 or h == 0:
        raise ValueError("Sıfır boyutlu PNG")
    return w, h


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def slice_grid(
    img_w: int,
    img_h: int,
    cell_w: int,
    cell_h: int,
    margin: int,
    spacing: int,
    frame_ids: list[str],
    pivots: dict[str, tuple[float, float]],
) -> list[dict]:
    cols = (img_w - 2 * margin + spacing) // (cell_w + spacing)
    rows = (img_h - 2 * margin + spacing) // (cell_h + spacing)
    if cols <= 0 or rows <= 0:
        raise ValueError("Izgara ölçüsü görsele sığmıyor")
    frames = []
    idx = 0
    for r in range(rows):
        for c in range(cols):
            if idx >= len(frame_ids):
                break
            fid = frame_ids[idx]
            px, py = pivots.get(fid, (0.5, 0.5))
            frames.append(
                {
                    "id": fid,
                    "index": idx,
                    "col": c,
                    "row": r,
                    "x": margin + c * (cell_w + spacing),
                    "y": margin + r * (cell_h + spacing),
                    "w": cell_w,
                    "h": cell_h,
                    "pivot": [px, py],
                }
            )
            idx += 1
    return frames


def resolve_clips(frames: list[dict], clips: dict[str, list[str]]) -> tuple[dict, dict]:
    by_id = {f["id"]: f for f in frames}
    resolved = {}
    broken = {}
    for cname, fids in clips.items():
        missing = [fid for fid in fids if fid not in by_id]
        if missing:
            broken[cname] = missing
        resolved[cname] = [by_id[fid]["index"] for fid in fids if fid in by_id]
    return resolved, broken


def reimport(
    atlas_path: Path,
    new_png: Path,
    cell_w: int,
    cell_h: int,
    margin: int,
    spacing: int,
    new_order: list[str],
) -> dict:
    old = json.loads(atlas_path.read_text(encoding="utf-8"))
    img_path = atlas_path.parent / old["image"]
    bak_img = Path(str(img_path) + ".bak")
    bak_atlas = Path(str(atlas_path) + ".bak")
    shutil.copy2(img_path, bak_img)
    shutil.copy2(atlas_path, bak_atlas)

    try:
        w, h = png_size(new_png)
        pivots = {f["id"]: tuple(f["pivot"]) for f in old["frames"]}
        frames = slice_grid(w, h, cell_w, cell_h, margin, spacing, new_order, pivots)
        resolved, broken = resolve_clips(frames, old["clips"])
        shutil.copy2(new_png, img_path)
        updated = {
            "format": "mathot-atlas-v1",
            "image": old["image"],
            "image_sha256": sha256_file(img_path),
            "cell_w": cell_w,
            "cell_h": cell_h,
            "margin": margin,
            "spacing": spacing,
            "frames": frames,
            "clips": old["clips"],
            "resolved_clips": resolved,
            "broken_clips": broken,
        }
        tmp = Path(str(atlas_path) + ".tmp")
        tmp.write_text(json.dumps(updated, ensure_ascii=False, indent=2), encoding="utf-8")
        tmp.replace(atlas_path)
        return updated
    except Exception:
        shutil.copy2(bak_img, img_path)
        shutil.copy2(bak_atlas, atlas_path)
        raise


def rollback(atlas_path: Path) -> dict:
    old = json.loads(atlas_path.read_text(encoding="utf-8"))
    img_path = atlas_path.parent / old["image"]
    bak_img = Path(str(img_path) + ".bak")
    bak_atlas = Path(str(atlas_path) + ".bak")
    shutil.copy2(bak_img, img_path)
    shutil.copy2(bak_atlas, atlas_path)
    return json.loads(atlas_path.read_text(encoding="utf-8"))


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--atlas", required=True)
    p.add_argument("--rollback", action="store_true")
    args = p.parse_args()
    if args.rollback:
        res = rollback(Path(args.atlas))
        print(json.dumps(res, ensure_ascii=False))


if __name__ == "__main__":
    main()
