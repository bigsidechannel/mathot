"""Alan 05 (Harita ve dünya) kabul testi: katman eşliği, A* yenileme, kamera sınırı ve büyük harita."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from studio_png import read_rgb_rows


def check_clean(output: str, label: str) -> None:
    if re.search(r"VUID-|Validation Error|SYNC-HAZARD", output):
        raise RuntimeError(f"{label} Vulkan doğrulama hatası:\n{output}")


def run_cmd(cmd: list[str], label: str) -> str:
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=60, env=env)
    output = res.stdout + res.stderr
    check_clean(output, label)
    if res.returncode != 0:
        raise RuntimeError(f"{label} ({res.returncode})\n{output}")
    return output


def load_rgba(path: Path, expected_size: tuple[int, int] | None = None) -> tuple[int, int, bytes]:
    w, h, rows = read_rgb_rows(path.read_bytes(), path, force_rgba=True)
    if expected_size is not None and (w, h) != expected_size:
        raise RuntimeError(f"{path} boyut uyuşmuyor: {(w, h)} != {expected_size}")
    raw = b"".join(rows)
    if len(raw) != w * h * 4:
        raise RuntimeError(f"{path} RGBA bayt uzunluğu uyumsuz: {len(raw)}")
    return w, h, raw


def crop_top_left(src: bytes, sw: int, sh: int, cw: int, ch: int) -> bytes:
    if cw > sw or ch > sh:
        raise RuntimeError(f"Kırpma boyutu kaynağı aşıyor: {(cw, ch)} > {(sw, sh)}")
    out = bytearray(cw * ch * 4)
    row_bytes = cw * 4
    for y in range(ch):
        s_off = y * sw * 4
        d_off = y * row_bytes
        out[d_off : d_off + row_bytes] = src[s_off : s_off + row_bytes]
    return bytes(out)


def max_channel_diff(a: bytes, b: bytes) -> int:
    if len(a) != len(b):
        raise RuntimeError(f"Görüntü bayt uzunlukları farklı: {len(a)} != {len(b)}")
    diff = 0
    for x, y in zip(a, b):
        d = abs(x - y)
        if d > diff:
            diff = d
    return diff


def cell_center_rgb(raw: bytes, w: int, h: int, col: int, row: int, zoom: float = 40.0) -> tuple[int, int, int]:
    cx = w * 0.5
    cy = h * 0.5
    px = int(cx + ((col - 8) + 0.5) * zoom)
    py = int(cy - ((row - 5) + 0.5) * zoom)
    if not (0 <= px < w and 0 <= py < h):
        raise RuntimeError(f"Hücre pikseli görüntü dışında: ({col},{row}) -> ({px},{py})")
    off = (py * w + px) * 4
    return (raw[off], raw[off + 1], raw[off + 2])


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-harita-dunya.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"
        cam_proj = root / "cam_proj"
        ed_state = root / "editor.state"
        ed_shot = root / "editor.png"
        pl_state = root / "player.state"
        pl_shot = root / "player.png"
        pk_state = root / "pak.state"
        pk_shot = root / "pak.png"
        pak_file = root / "game.pak"

        build_out = run_cmd([str(editor), "--test-map-world-build", str(proj)], "map world build")
        if "MAP_WORLD_BUILD_OK bg=4 fg=3 col=3" not in build_out:
            raise RuntimeError(f"Beklenen MAP_WORLD_BUILD_OK satırı yok:\n{build_out}")
        if not (proj / "scenes" / "main.mtscene.tiles").is_file():
            raise RuntimeError("scenes/main.mtscene.tiles oluşmadı")

        reopen_out = run_cmd(
            [
                str(editor),
                "--test-map-world-reopen",
                str(proj),
                str(ed_state),
                str(ed_shot),
                str(cam_proj),
            ],
            "map world reopen",
        )
        for marker in (
            "MAP_WORLD_REOPEN_OK ",
            "MAP_WORLD_NAV_OK ",
            "MAP_WORLD_CAM_OK ",
            "MAP_LARGE_MEM_OK ",
        ):
            if marker not in reopen_out:
                raise RuntimeError(f"Beklenen {marker} satırı yok:\n{reopen_out}")
        for line in reopen_out.splitlines():
            if line.startswith(
                (
                    "MAP_WORLD_BUILD_OK",
                    "MAP_WORLD_REOPEN_OK",
                    "MAP_WORLD_NAV_OK",
                    "MAP_WORLD_CAM_OK",
                    "MAP_LARGE_MEM_OK",
                )
            ):
                print(line)

        pl_out = run_cmd(
            [
                str(player),
                "--project",
                str(proj),
                "--smoke-frames",
                "60",
                "--test-right",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(pl_shot),
                "--state-out",
                str(pl_state),
            ],
            "player project",
        )
        if "PLAYER_PROJECT_OK" not in pl_out:
            raise RuntimeError(f"player project çıktı hatası:\n{pl_out}")

        run_cmd([str(editor), "--pack-pak", str(proj), str(pak_file)], "pack-pak")
        pk_out = run_cmd(
            [
                str(player),
                "--pak",
                str(pak_file),
                "--smoke-frames",
                "60",
                "--test-right",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(pk_shot),
                "--state-out",
                str(pk_state),
            ],
            "player pak",
        )
        if "PLAYER_PROJECT_OK" not in pk_out:
            raise RuntimeError(f"player pak çıktı hatası:\n{pk_out}")

        s_ed = ed_state.read_text(encoding="utf-8")
        s_pl = pl_state.read_text(encoding="utf-8")
        s_pk = pk_state.read_text(encoding="utf-8")
        if s_ed != s_pl or s_ed != s_pk:
            raise RuntimeError(
                f"Durum eşliği uyuşmuyor!\n--- editor ---\n{s_ed}"
                f"\n--- player ---\n{s_pl}\n--- pak ---\n{s_pk}"
            )

        ew, eh, ed_rgba = load_rgba(ed_shot)
        _, _, pl_rgba = load_rgba(pl_shot, (640, 360))
        _, _, pk_rgba = load_rgba(pk_shot, (640, 360))
        if pl_rgba != pk_rgba:
            raise RuntimeError("player --project ve --pak 640x360 piksel çıktısı farklı")
        ed_crop = crop_top_left(ed_rgba, ew, eh, 640, 360)
        pae = max_channel_diff(ed_crop, pl_rgba)
        if pae > 2:
            raise RuntimeError(f"Editör ve player piksel farkı eşiği aştı: PAE={pae}")

        # Katman renklerinin boş arka plandan farklı olduğunu doğrula
        empty_rgb = cell_center_rgb(pl_rgba, 640, 360, 1, 7)
        bg_rgb = cell_center_rgb(pl_rgba, 640, 360, 4, 2)
        fg_rgb = cell_center_rgb(pl_rgba, 640, 360, 4, 6)
        both_rgb = cell_center_rgb(pl_rgba, 640, 360, 6, 6)
        col_rgb = cell_center_rgb(pl_rgba, 640, 360, 9, 4)
        for label, rgb in (
            ("bg(4,2)", bg_rgb),
            ("fg(4,6)", fg_rgb),
            ("bg+fg(6,6)", both_rgb),
            ("col(9,4)", col_rgb),
        ):
            if rgb == empty_rgb:
                raise RuntimeError(f"{label} boş arka planla aynı çizildi: RGB={rgb}")

        # Kamera sınır projesi için --project ve --pak eşliği
        cam_pak = root / "cam.pak"
        cam_pl_shot = root / "cam_pl.png"
        cam_pk_shot = root / "cam_pk.png"
        run_cmd([str(editor), "--pack-pak", str(cam_proj), str(cam_pak)], "cam pack-pak")
        run_cmd(
            [
                str(player),
                "--project",
                str(cam_proj),
                "--smoke-frames",
                "60",
                "--test-right",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(cam_pl_shot),
            ],
            "cam player project",
        )
        run_cmd(
            [
                str(player),
                "--pak",
                str(cam_pak),
                "--smoke-frames",
                "60",
                "--test-right",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(cam_pk_shot),
            ],
            "cam player pak",
        )
        _, _, cam_pl_rgba = load_rgba(cam_pl_shot, (640, 360))
        _, _, cam_pk_rgba = load_rgba(cam_pk_shot, (640, 360))
        if cam_pl_rgba != cam_pk_rgba:
            raise RuntimeError("cam_proj --project ve --pak piksel çıktısı farklı")

    print(f"map_world_ok layers_parity=1 nav_replan=1 cam_boundary=1 large_map=1 pak_parity=1 ed_pae={pae}")


if __name__ == "__main__":
    main()
