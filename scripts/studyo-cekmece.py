"""#150 Adım 3: Content Drawer, Console sekmesi ve iki boyut ekran görüntüsü testi."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def run_mode(editor: Path, flag: str, tag: str, proj: Path, png: Path, wav: Path,
             shots_dir: Path | None, env: dict[str, str]) -> list[Path]:
    cmd = [str(editor), flag, str(proj), str(png), str(wav)]
    shots: list[Path] = []
    if shots_dir is not None:
        shots = [
            shots_dir / f"drawer-{tag}.png",
            shots_dir / f"drawer-anim-{tag}.png",
            shots_dir / f"drawer-console-{tag}.png",
        ]
        cmd.extend(str(p) for p in shots)
    res = subprocess.run(
        cmd, env=env, capture_output=True, text=True, timeout=45
    )
    if res.returncode != 0:
        raise RuntimeError(f"exit={res.returncode}\n{res.stdout}{res.stderr}")
    compact = "1" if "compact" in flag else "0"
    expected = f"DRAWER_TEST_OK compact={compact}"
    if expected not in res.stdout or "clipped=0" not in res.stdout:
        raise RuntimeError(res.stdout + res.stderr)
    print(res.stdout.strip())
    for shot in shots:
        if not shot.exists() or shot.stat().st_size <= 0:
            raise RuntimeError(f"Ekran görüntüsü üretilemedi: {shot}")
    return shots


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Content Drawer, Console sekmesi ve iki boyut ekran görüntüsü doğrulaması."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--shots-dir", help="İki boyut PNG ekran görüntüleri dizini")
    args = parser.parse_args()

    editor = Path(args.editor).resolve(strict=True)
    repo = Path(__file__).resolve().parent.parent
    png = repo / "tests" / "fixtures" / "images" / "red.png"
    wav = repo / "tests" / "fixtures" / "audio" / "tone.wav"
    shots_dir = Path(args.shots_dir).resolve() if args.shots_dir else None
    if shots_dir is not None:
        shots_dir.mkdir(parents=True, exist_ok=True)

    env = {
        **os.environ,
        "SDL_AUDIO_DRIVER": "dummy",
        "SDL_AUDIODRIVER": "dummy",
    }

    all_shots: list[Path] = []
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        all_shots.extend(
            run_mode(editor, "--test-drawer", "1360x824", root / "proj_normal", png, wav, shots_dir, env)
        )
        all_shots.extend(
            run_mode(editor, "--test-drawer-compact", "960x660", root / "proj_compact", png, wav, shots_dir, env)
        )

    print(f"DRAWER_ALL_OK shots_count={len(all_shots)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
