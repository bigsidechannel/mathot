"""Editör önizlemesi ile bağımsız çalıştırıcının sabit adım ve piksel eşliği."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import time

editor = Path(sys.argv[1]).resolve()
player = Path(sys.argv[2]).resolve()


def run_and_capture(cmd, title, out_png, crop_geom, env):
    proc = subprocess.Popen(
        cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env
    )
    try:
        ready = None
        for line in proc.stdout:
            if line.startswith(("PARITY_READY", "PLAYER_READY")):
                ready = line.strip()
                break
        if not ready:
            stderr = proc.stderr.read()
            raise RuntimeError(f"Hazır sinyali alınamadı: {stderr}")
        time.sleep(0.25)
        raw_png = out_png.with_suffix(".raw.png")
        subprocess.run(
            ["import", "-window", title, str(raw_png)], check=True, env=env
        )
        if crop_geom:
            subprocess.run(
                ["magick", str(raw_png), "-crop", crop_geom, "+repage", str(out_png)],
                check=True,
            )
        else:
            raw_png.rename(out_png)
        return ready
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()


with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    scene_file = root / "parity.mtscene"
    input_file = root / "input.log"
    preview_state = root / "preview.state"
    player_state = root / "player.state"

    lines = []
    for step in range(60):
        dx = 1 if step < 25 else (-1 if step < 45 else 0)
        dy = 1 if 10 <= step < 35 else (-1 if step >= 45 else 0)
        lines.append(f"16666667 {dx} {dy}\n")
    input_file.write_text("".join(lines), encoding="utf-8")

    env = {**os.environ, "SDL_VIDEODRIVER": "x11"}
    ready = run_and_capture(
        [editor, "--parity-preview", scene_file, input_file, preview_state],
        "mathot   ·   2D Editör",
        root / "preview.png",
        None,
        env,
    )
    _, vx, vy, vw, vh = ready.split()
    subprocess.run(
        [
            "magick",
            str(root / "preview.png"),
            "-crop",
            f"{vw}x{vh}+{vx}+{vy}",
            "+repage",
            str(root / "preview_crop.png"),
        ],
        check=True,
    )

    run_and_capture(
        [player, scene_file, input_file, player_state, vw, vh],
        "mathot   ·   Bağımsız Oyuncu",
        root / "player.png",
        None,
        env,
    )

    p_lines = [l for l in preview_state.read_text().splitlines() if not l.startswith("viewport ")]
    s_lines = [l for l in player_state.read_text().splitlines() if not l.startswith("viewport ")]
    if p_lines != s_lines:
        raise RuntimeError(f"Sabit adım durumu farklı:\n{p_lines}\n!=\n{s_lines}")

    cmp = subprocess.run(
        [
            "magick",
            "compare",
            "-metric",
            "PAE",
            str(root / "preview_crop.png"),
            str(root / "player.png"),
            "null:",
        ],
        capture_output=True,
        text=True,
    )
    pae_text = (cmp.stderr or cmp.stdout).strip()
    pae_val = float(pae_text.split()[0])
    # PAE 16-bit/8-bit kuantuma göre piksel kanal farkı; 8-bitte <= 257 (~1/255)
    cmp_mae = subprocess.run(
        [
            "magick",
            "compare",
            "-metric",
            "MAE",
            str(root / "preview_crop.png"),
            str(root / "player.png"),
            "null:",
        ],
        capture_output=True,
        text=True,
    )
    mae_text = (cmp_mae.stderr or cmp_mae.stdout).strip()
    print(f"parity_ok viewport={vw}x{vh} state_diff=0 PAE={pae_text} MAE={mae_text}")
    if pae_val > 257.0:
        raise RuntimeError(f"Piksel farkı toleransı aştı: PAE={pae_text}")
