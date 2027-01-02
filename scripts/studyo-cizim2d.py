"""2D çizim kabul testi: farklı pencere oranları, tam piksel kamera ve çizim bütçesi."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from studio_png import read_rgb_rows

ASPECTS = ((640, 360), (640, 480), (480, 480), (360, 640))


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


def load_rgba(path: Path, expected_size: tuple[int, int]) -> bytes:
    w, h, rows = read_rgb_rows(path.read_bytes(), path, force_rgba=True)
    if (w, h) != expected_size:
        raise RuntimeError(f"{path} boyut uyuşmuyor: {(w, h)} != {expected_size}")
    raw = b"".join(rows)
    if len(raw) != w * h * 4:
        raise RuntimeError(f"{path} RGBA bayt uzunluğu uyumsuz: {len(raw)}")
    return raw


def center_rgb(path: Path, size: tuple[int, int]) -> tuple[int, int, int]:
    raw = load_rgba(path, size)
    w, h = size
    off = ((h // 2) * w + (w // 2)) * 4
    return (raw[off], raw[off + 1], raw[off + 2])


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-cizim2d.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"

        ed_out = run_cmd([str(editor), "--test-render2d", str(proj)], "editor render2d")
        if "RENDER2D_PIXELCAM_OK frames=24 w_jitter=0 h_jitter=0 rel_drift=0.000 reversals=0" not in ed_out:
            raise RuntimeError(f"Beklenen RENDER2D_PIXELCAM_OK satırı yok:\n{ed_out}")
        if "RENDER2D_BUDGET_OK" not in ed_out or "within_exceeded=0" not in ed_out or "tight_exceeded=2" not in ed_out:
            raise RuntimeError(f"Beklenen RENDER2D_BUDGET_OK satırı yok:\n{ed_out}")
        if "RENDER2D_MIXED_PROFILES_D165_OK sprites=2 atlas_pad=4 map_sheets=2 live_flip=1 reopen=1 modes=2" not in ed_out:
            raise RuntimeError(f"Beklenen RENDER2D_MIXED_PROFILES_D165_OK satırı yok:\n{ed_out}")
        if "RENDER2D_SCALE_SNAP_D166_OK zooms=7 pan_px_jitter=0 smooth_subpixel=1 tile_seam=0 edit_vs_game=1" not in ed_out:
            raise RuntimeError(f"Beklenen RENDER2D_SCALE_SNAP_D166_OK satırı yok:\n{ed_out}")
        for line in ed_out.splitlines():
            if line.startswith(("RENDER2D_PIXELCAM_OK", "RENDER2D_BUDGET_OK", "RENDER2D_MIXED_PROFILES_D165_OK", "RENDER2D_SCALE_SNAP_D166_OK")):
                print(line)

        ref_rgb: tuple[int, int, int] | None = None
        ref_shot: Path | None = None
        for w, h in ASPECTS:
            shot = root / f"aspect_{w}x{h}.png"
            out = run_cmd(
                [
                    str(player),
                    "--project",
                    str(proj),
                    "--smoke-frames",
                    "5",
                    "--width",
                    str(w),
                    "--height",
                    str(h),
                    "--shot",
                    str(shot),
                    "--draw-budget",
                    "64",
                ],
                f"player {w}x{h}",
            )
            if "PLAYER_PROJECT_OK" not in out or "PLAYER_DRAW_BUDGET limit=64 " not in out or "exceeded=0" not in out:
                raise RuntimeError(f"player {w}x{h} bütçe/durum hatası:\n{out}")
            rgb = center_rgb(shot, (w, h))
            r, g, b = rgb
            if not (b > g > r > 20):
                raise RuntimeError(f"player {w}x{h} beklenmeyen saydamlık sırası RGB={rgb}")
            if ref_rgb is None:
                ref_rgb = rgb
                ref_shot = shot
            elif rgb != ref_rgb:
                raise RuntimeError(
                    f"player {w}x{h} oran sapması: RGB={rgb} != ref={ref_rgb}"
                )

        pak = root / "game.pak"
        run_cmd([str(editor), "--pack-pak", str(proj), str(pak)], "pack-pak")
        pak_shot = root / "pak_640x360.png"
        pak_out = run_cmd(
            [
                str(player),
                "--pak",
                str(pak),
                "--smoke-frames",
                "5",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(pak_shot),
                "--draw-budget",
                "64",
            ],
            "player pak 640x360",
        )
        if "PLAYER_PROJECT_OK" not in pak_out or "exceeded=0" not in pak_out:
            raise RuntimeError(f"player pak hatası:\n{pak_out}")
        assert ref_shot is not None
        if load_rgba(ref_shot, (640, 360)) != load_rgba(pak_shot, (640, 360)):
            raise RuntimeError("player --project ve --pak 640x360 piksel çıktısı farklı")

        # D16.5: Mixed Pixel Art + Smooth 2D sprites, padded atlas, and external map tiles
        # must render identically between standalone player --project and --pak.
        d165_proj = root / "proj_d165"
        if not (d165_proj / "project.mtproj").is_file():
            raise RuntimeError(f"D16.5 proje dizini eksik: {d165_proj}")
        d165_pak = root / "d165.pak"
        run_cmd([str(editor), "--pack-pak", str(d165_proj), str(d165_pak)], "pack-pak d165")
        d165_proj_shot = root / "d165_proj.png"
        d165_pak_shot = root / "d165_pak.png"
        d165_p_out = run_cmd(
            [
                str(player),
                "--project",
                str(d165_proj),
                "--smoke-frames",
                "5",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(d165_proj_shot),
            ],
            "player d165 project",
        )
        d165_k_out = run_cmd(
            [
                str(player),
                "--pak",
                str(d165_pak),
                "--smoke-frames",
                "5",
                "--width",
                "640",
                "--height",
                "360",
                "--shot",
                str(d165_pak_shot),
            ],
            "player d165 pak",
        )
        if "PLAYER_PROJECT_OK" not in d165_p_out or "PLAYER_PROJECT_OK" not in d165_k_out:
            raise RuntimeError("player D16.5 proje/pak smoke testi başarısız")
        if load_rgba(d165_proj_shot, (640, 360)) != load_rgba(d165_pak_shot, (640, 360)):
            raise RuntimeError("player D16.5 --project ve --pak piksel çıktısı farklı")

        env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
        neg = subprocess.run(
            [
                str(player),
                "--project",
                str(proj),
                "--smoke-frames",
                "5",
                "--width",
                "640",
                "--height",
                "360",
                "--draw-budget",
                "1",
            ],
            capture_output=True,
            text=True,
            timeout=60,
            env=env,
        )
        neg_out = neg.stdout + neg.stderr
        check_clean(neg_out, "player negative budget")
        if (
            neg.returncode == 0
            or "PLAYER_DRAW_BUDGET limit=1 " not in neg_out
            or "exceeded=5" not in neg_out
        ):
            raise RuntimeError(f"Negatif bütçe reddedilmedi ({neg.returncode}):\n{neg_out}")

    print("render2d_ok aspects=4 pixel_jitter=0 draw_budget=1 pak_parity=1")


if __name__ == "__main__":
    main()
