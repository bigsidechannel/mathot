"""Studio harita aktarımı, canlı güncelleme ve bağımsız Player eşliği."""

from __future__ import annotations

import argparse
import base64
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zlib

from studio_png import read_rgb_rows


def chunk(tag: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


def fixtures(root: Path) -> None:
    # Her çeyreğin rengi ayrı. Simetrik bir resim yön hatalarını gizler.
    colors = (b"\xff\x00\x00", b"\x00\xff\x00", b"\x00\x00\xff", b"\xff\xff\x00")
    pixels = bytearray()
    for y in range(16):
        pixels.append(0)
        for x in range(32):
            pixels.extend(colors[(y // 8) * 2 + x // 8] if x < 16 else b"\x27\xae\x80")
    header = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 32, 16, 8, 2, 0, 0, 0))
    (root / "grass.png").write_bytes(header + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))
    (root / "bad.png").write_bytes(header)
    tsx = ('<?xml version="1.0" encoding="UTF-8"?>\n'
           '<tileset name="Forest" tilewidth="16" tileheight="16" tilecount="2" columns="2">'
           '<image source="grass.png" width="32" height="16"/>')
    (root / "empty.tsx").write_text(tsx + "</tileset>", encoding="utf-8")
    wall = ('<tile id="1"><objectgroup id="2">'
            '<object id="1" x="0" y="0" width="16" height="16"/>'
            '</objectgroup></tile>')
    (root / "solid.tsx").write_text(tsx + wall + "</tileset>", encoding="utf-8")

    data = [0] * 200
    for mask in range(8):
        flags = ((mask & 1) << 31) | ((mask & 2) << 29) | ((mask & 4) << 27)
        data[3 * 20 + 6 + mask] = 1 | flags
    data[5 * 20 + 11] = data[5 * 20 + 19] = 2
    props = [{"name": "coins", "type": "int", "value": 75}]
    obj = {"name": "Lantern", "class": "Chest", "id": 4, "properties": props,
           "x": 112, "y": 80, "width": 16, "height": 16}
    tmj = {
        "orientation": "orthogonal", "width": 20, "height": 10,
        "tilewidth": 16, "tileheight": 16, "type": "map",
        "tilesets": [{"firstgid": 1, "source": "ground.tsx"}],
        "layers": [{"id": 1, "type": "tilelayer", "name": "Paint", "data": data},
                   {"id": 2, "type": "objectgroup", "name": "Props", "objects": [obj]}],
    }
    (root / "forest.tmj").write_text(json.dumps(tmj), encoding="utf-8")
    packed = struct.pack("<200I", *data)
    tmj["layers"][0].update(encoding="base64", compression="zlib",
                            data=base64.b64encode(zlib.compress(packed)).decode("ascii"))
    props[0]["value"] = 125
    props.append({"name": "title", "type": "string", "value": "Fener 🌿"})
    (root / "second.tmj").write_text(json.dumps(tmj, ensure_ascii=False), encoding="utf-8")

    # Komut paletinin 256 satırlık tamponundan sonraki nesneyi de bul.
    crowd = [{"id": i + 1, "name": f"Bird {i}", "x": 8, "y": 8} for i in range(300)]
    crowd.append({"id": 301, "name": "Summit", "x": 132, "y": 8})
    large = {"width": 2, "height": 1, "tilewidth": 16, "tileheight": 16,
             "layers": [{"type": "objectgroup", "name": "Crowd", "objects": crowd}]}
    (root / "crowd.tmj").write_text(json.dumps(large), encoding="utf-8")

    actor = {"__identifier": "Gate", "iid": "a-1", "width": 16, "height": 16,
             "px": [0, 0], "__tile": {"tilesetUid": 4, "x": 16, "y": 0, "w": 16, "h": 16},
             "fieldInstances": [
                 {"__identifier": "Key", "__type": "Int", "__value": 3}]}
    layers = [{"__type": "Entities", "__identifier": "Gates", "__gridSize": 16,
               "entityInstances": [actor]},
              {"__type": "IntGrid", "__identifier": "Walls", "__gridSize": 16,
               "__cWid": 2, "__cHei": 1, "intGridCsv": [0, 7]}]
    ldtk = {"defaultGridSize": 16, "defs": {"tilesets": [{"uid": 4, "relPath": "grass.png"}]},
            "levels": [{"identifier": "Room", "pxWid": 32, "pxHei": 16,
                                 "layerInstances": layers}]}
    (root / "level.ldtk").write_text(json.dumps(ldtk), encoding="utf-8")


def run(program: Path, *args: object, marker: str = "", success: bool = True) -> None:
    result = subprocess.run([str(program), *map(str, args)], env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
                            text=True, capture_output=True, timeout=60)
    out = result.stdout + result.stderr
    if (result.returncode != 0 if success else result.returncode != 1) or marker not in out or re.search(
            r"VUID-|Validation Error|SYNC-HAZARD|AddressSanitizer|runtime error:|LeakSanitizer", out):
        raise RuntimeError(f"{program.name} {args[0]} ({result.returncode})\n{out}")
    for line in result.stdout.splitlines():
        if line.startswith("MAP_"):
            print(line, flush=True)


def pixels(path: Path, size: tuple[int, int]) -> list[bytes]:
    width, height, rows = read_rgb_rows(path.read_bytes(), path, force_rgba=True)
    if (width, height) != size:
        raise RuntimeError(f"Unexpected screenshot size for {path}: {width} x {height}")
    return list(rows)


def check_flips(rows: list[bytes]) -> None:
    # Tiled önce eksenleri değiştirir, daha sonra ekran yatay/dikey çevirmesi yapar.
    # Pikselden kaynağa giderken bu adımları ters sırayla uygula.
    expected = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)]
    for mask in range(8):
        for y in range(2):
            for x in range(2):
                u, v = x ^ (mask & 1), y ^ ((mask >> 1) & 1)
                if mask & 4:
                    u, v = v, u
                off = (160 + 40 * mask + 10 + 20 * x) * 4
                color = tuple(rows[110 + 20 * y][off:off + 3])
                want = expected[2 * v + u]
                if any(abs(a - b) > 2 for a, b in zip(color, want)):
                    raise RuntimeError(f"Tile {mask}, quadrant {x},{y}: {color} != {want}")


def verify(editor: Path, player: Path, root: Path, shots: Path | None) -> None:
    for mode, size in (("normal", (1360, 824)), ("compact", (960, 660))):
        folder = root / mode
        folder.mkdir()
        fixtures(folder)
        run(editor, "--test-map-import", folder, mode, marker=f"MAP_IMPORT_OK width={size[0]}")
        for name in ("studio", "palette"):
            shot = folder / f"{name}.png"
            pixels(shot, size)
            if shots is not None:
                shots.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(shot, shots / f"map-{name}-{mode}.png")
        # Taşınan proje, eski dosyaları okuyamasa da tamamen çalışmalı.
        project = root / f"reopened-{mode}"
        (folder / "game").rename(project)
        (folder / "watch").rename(folder / "offline")
        snap = project / "scenes" / "main.mtscene.mtmap"
        raw = snap.read_bytes()
        if any(path.as_posix().encode() in raw for path in (folder, project)):
            raise RuntimeError("The map snapshot must not store absolute source paths.")
        run(editor, "--test-map-reopen", project, folder, marker="MAP_REOPEN_OK")
        reference = (folder / "studio.state").read_bytes()
        edit = b"".join(row[:640 * 4] for row in pixels(folder / "game.png", (1360, 824))[:360])
        pak = folder / "forest.pak"
        run(editor, "--pack-pak", project, pak)
        previous = None
        for flag, source in (("--project", project), ("--pak", pak)):
            png, state = folder / f"{flag}.png", folder / f"{flag}.state"
            run(player, flag, source, "--smoke-frames", 60, "--test-right",
                "--width", 640, "--height", 360, "--shot", png, "--state-out", state,
                marker="PLAYER_PROJECT_OK")
            if state.read_bytes() != reference:
                raise RuntimeError(f"Studio and Player states differ for {flag}")
            rows = pixels(png, (640, 360))
            check_flips(rows)
            game = b"".join(rows)
            if previous is not None and game != previous:
                raise RuntimeError("Player project and package pixels differ.")
            if len(edit) != len(game) or max(abs(x - y) for x, y in zip(edit, game)) > 2:
                raise RuntimeError(f"Studio and Player rendering differ for {flag}")
            previous = game
        snap.write_bytes(raw[:-1])
        run(player, "--project", project, "--smoke-frames", 1, success=False)
        run(editor, "--test-map-reopen", project, folder, success=False)
    print("map_import_ok modes=2 orientation_cases=8 state_parity=1 pixel_parity=1 corrupt_rejected=1")


def main() -> None:
    parser = argparse.ArgumentParser(description="Check live LDtk/Tiled map import and Player parity.")
    parser.add_argument("editor", type=Path)
    parser.add_argument("player", type=Path)
    parser.add_argument("--shots-dir", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="mathot_map_") as tmp:
        verify(args.editor.resolve(strict=True), args.player.resolve(strict=True), Path(tmp), args.shots_dir)


if __name__ == "__main__":
    main()
