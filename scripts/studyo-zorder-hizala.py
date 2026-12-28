"""#161: Marquee/Shift+Click, grup Move gizmo, 6 ALIGN_NODES, Z-Order ve mathot-player piksel eşliği."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def parse_kv(stdout: str, prefix: str) -> dict[str, str]:
    for line in stdout.splitlines():
        parts = line.strip().split()
        if parts and parts[0] == prefix:
            out: dict[str, str] = {}
            for tok in parts[1:]:
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    out[k] = v
            return out
    return {}


def center_pixel_rgba(png_path: Path) -> tuple[int, int, int, int]:
    """ImageMagick kullanarak PNG merkez pikselinin 8-bit RGBA değerini okur."""
    info = subprocess.run(
        ["magick", "identify", "-format", "%w %h", str(png_path)],
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    w_s, h_s = info.stdout.strip().split()
    cx, cy = int(w_s) // 2, int(h_s) // 2
    res = subprocess.run(
        [
            "magick",
            str(png_path),
            "-format",
            f"%[pixel:u.p{{{cx},{cy}}}]",
            "info:",
        ],
        capture_output=True,
        text=True,
        check=True,
        timeout=30,
    )
    px = res.stdout.strip()
    # Ornek: srgba(255,0,0,1) veya srgb(255,0,0) veya rgb(...)
    if "(" in px and ")" in px:
        inner = px[px.index("(") + 1 : px.index(")")]
        vals = [float(x.strip().rstrip("%")) for x in inner.split(",")]
        if "%" in px:
            vals = [v * 2.55 for v in vals[:3]] + ([vals[3]] if len(vals) > 3 else [1.0])
        r, g, b = int(round(vals[0])), int(round(vals[1])), int(round(vals[2]))
        a = int(round(vals[3] * 255)) if len(vals) > 3 and vals[3] <= 1.0 else (
            int(round(vals[3])) if len(vals) > 3 else 255
        )
        return (r, g, b, a)
    raise RuntimeError(f"Beklenmeyen piksel bicimi: {px!r}")


def run_suite_mode(
    editor: Path,
    flag: str,
    tag: str,
    proj: Path,
    red: Path,
    green: Path,
    blue: Path,
    shot: Path | None,
    env: dict[str, str],
) -> None:
    cmd = [str(editor), flag, str(proj), str(red), str(green), str(blue)]
    if shot is not None:
        cmd.append(str(shot))
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=90)
    if res.returncode != 0:
        raise RuntimeError(f"exit={res.returncode}\n{res.stdout}{res.stderr}")
    fields = parse_kv(res.stdout, "ZORDER_ALIGN_OK")
    compact = "1" if "compact" in flag else "0"
    want = {
        "compact": compact,
        "size": tag,
        "marquee": "1",
        "shift_marquee": "1",
        "shift_click": "1",
        "group_gizmo": "1",
        "snap": "1",
        "parent_child": "1",
        "undo_redo": "1",
        "cancel_play": "1",
        "align_6": "1",
        "zorder_ui": "1",
        "min_splitters": "1",
        "clipped": "0",
        "overlap": "0",
        "shot": "1" if shot is not None else "0",
    }
    bad = [f"{k}:{fields.get(k)!r}!={v!r}" for k, v in want.items() if fields.get(k) != v]
    if bad or not fields.get("order"):
        raise RuntimeError(f"ZORDER_ALIGN_OK hatasi: {bad}\n{res.stdout}{res.stderr}")
    print(res.stdout.strip())
    if shot is not None and (not shot.exists() or shot.stat().st_size <= 0):
        raise RuntimeError(f"Ekran goruntusu uretilemedi: {shot}")

    def check_reopen(primary: int, group: str) -> None:
        reopen = subprocess.run(
            [str(editor), "--test-zorder-align-reopen", str(proj / "project.mtproj"), fields["order"]],
            env=env, capture_output=True, text=True, timeout=60,
        )
        got = parse_kv(reopen.stdout, "ZORDER_ALIGN_REOPEN_OK")
        if reopen.returncode or got.get("primary") != str(primary) or got.get("group") != group:
            raise RuntimeError(f"Beklenen seçim {primary}/{group}\n{reopen.stdout}{reopen.stderr}")
        print(reopen.stdout.strip())

    if compact == "1":
        check_reopen(3, "-")
        return
    check_reopen(1, "1,2,3")
    selection = proj / "scenes/main.mtscene.selection"
    # Yalnız geçici proje değişir. Oyuncuya editör seçimi taşınmamalı.
    pak = proj.parent / "selection.pak"
    subprocess.run([str(editor), "--pack-pak", str(proj), str(pak)],
                   env=env, check=True, timeout=60)
    data = pak.read_bytes()
    if b"main.mtscene" not in data or b".mtscene.selection" in data:
        raise RuntimeError("Paketin sahne veya seçim içeriği hatalı.")
    header = b"mathot-selection-v1\n"
    selection.write_bytes(header + b"3\n3\n1\n2\n3\n")
    check_reopen(3, "1,2,3")
    selection.write_bytes(header + b"0\n0\n")
    check_reopen(0, "-")
    # Kilitli 5, gizli 6 ve silinmiş 99 atlanır. Liste sırası korunur.
    selection.write_bytes(header + b"99\n5\n5\n3\n99\n6\n1\n")
    check_reopen(3, "3,1")
    for bad in (b"1\n2\n1\n", b"1\n2\n1\n1\n", b"18446744073709551616\n0\n", b"1\n0\nx"):
        selection.write_bytes(header + bad)
        check_reopen(2, "-")
    selection.write_bytes(b"mathot-selection-v2\n3\n0\n")
    check_reopen(2, "-")
    selection.unlink()
    check_reopen(2, "-")


def run_player_parity(
    editor: Path,
    player: Path,
    root: Path,
    red: Path,
    green: Path,
    env: dict[str, str],
) -> None:
    for order, top in ((0, "green"), (1, "red")):
        proj = root / f"parity_{order}"
        save = subprocess.run(
            [
                str(editor),
                "--test-zorder-align-parity",
                str(proj),
                str(red),
                str(green),
                str(order),
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=60,
        )
        if save.returncode != 0 or f"ZORDER_PARITY_SAVED order={order} top={top}" not in save.stdout:
            raise RuntimeError(save.stdout + save.stderr)
        print(save.stdout.strip())

        trace = root / f"parity_{order}.trace"
        shot = root / f"parity_{order}.png"
        play = subprocess.run(
            [
                str(player),
                "--project",
                str(proj),
                "--smoke-frames",
                "2",
                "--anim-trace",
                str(trace),
                str(shot),
            ],
            env=env,
            capture_output=True,
            text=True,
            timeout=60,
        )
        if play.returncode != 0 or not shot.exists():
            raise RuntimeError(play.stdout + play.stderr)
        r, g, b, a = center_pixel_rgba(shot)
        print(f"PLAYER_ZORDER_PIXEL order={order} expected_top={top} rgba=({r},{g},{b},{a})")
        if top == "green" and not (g >= 100 and r < 40 and b < 40 and a > 200):
            raise RuntimeError(f"Beklenen ust sprite green, gercek rgba=({r},{g},{b},{a})")
        if top == "red" and not (r > 180 and g < 40 and b < 40 and a > 200):
            raise RuntimeError(f"Beklenen ust sprite red, gercek rgba=({r},{g},{b},{a})")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="#161 Marquee, coklu hizalama, gorsel Z-Order ve oyuncu piksel esligi."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("player", help="mathot-player ikili yolu")
    parser.add_argument("--shots-dir", help="En fazla 2 PNG (1360x824 ve 960x660) dizini")
    args = parser.parse_args()

    editor = Path(args.editor).resolve(strict=True)
    player = Path(args.player).resolve(strict=True)
    repo = Path(__file__).resolve().parent.parent
    red = (repo / "tests" / "fixtures" / "images" / "red.png").resolve(strict=True)
    green = (repo / "tests" / "fixtures" / "images" / "green.png").resolve(strict=True)
    blue_jpg = (repo / "tests" / "fixtures" / "images" / "blue.jpg").resolve(strict=True)

    shots_dir = Path(args.shots_dir).resolve() if args.shots_dir else None
    if shots_dir is not None:
        shots_dir.mkdir(parents=True, exist_ok=True)
        for existing in shots_dir.glob("*.png"):
            existing.unlink()

    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

    shots: list[Path] = []
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        # Editörün sprite rafı PNG okur. Kaynak JPEG değişmeden kalır.
        blue = root / "blue.png"
        subprocess.run(
            ["magick", str(blue_jpg), "PNG24:" + str(blue)],
            check=True,
            timeout=30,
        )
        s1 = shots_dir / "align-zorder-1360x824.png" if shots_dir else None
        s2 = shots_dir / "align-zorder-960x660.png" if shots_dir else None
        run_suite_mode(
            editor,
            "--test-zorder-align",
            "1360x824",
            root / "proj_normal",
            red,
            green,
            blue,
            s1,
            env,
        )
        if s1 is not None:
            shots.append(s1)
        run_suite_mode(
            editor,
            "--test-zorder-align-compact",
            "960x660",
            root / "proj_compact",
            red,
            green,
            blue,
            s2,
            env,
        )
        if s2 is not None:
            shots.append(s2)
        run_player_parity(editor, player, root, red, green, env)

    if shots_dir is not None and len(shots) != 2:
        raise RuntimeError(f"Tam 2 PNG bekleniyordu, uretilen={len(shots)}")

    print(f"ZORDER_ALIGN_ALL_OK shots_count={len(shots)} player_parity=1")
    return 0


if __name__ == "__main__":
    sys.exit(main())
