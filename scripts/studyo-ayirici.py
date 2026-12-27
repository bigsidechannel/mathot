"""#160: Panel ayırıcıları, Content Drawer filtre/kaydırma ve iki boyut testi."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def parse_panels_line(stdout: str) -> dict[str, str]:
    for line in stdout.splitlines():
        parts = line.strip().split()
        if parts and parts[0] == "PANELS_160_OK":
            fields: dict[str, str] = {}
            for token in parts[1:]:
                if "=" in token:
                    key, val = token.split("=", 1)
                    fields[key] = val
            return fields
    return {}


def run_mode(
    editor: Path,
    flag: str,
    tag: str,
    cfg: Path,
    proj: Path,
    png: Path,
    wav: Path,
    shots_dir: Path | None,
    env: dict[str, str],
) -> list[Path]:
    cmd = [str(editor), flag, str(cfg), str(proj), str(png), str(wav)]
    shots: list[Path] = []
    if shots_dir is not None:
        shot = shots_dir / f"layout-drawer-{tag}.png"
        shots.append(shot)
        cmd.append(str(shot))
    res = subprocess.run(
        cmd, env=env, capture_output=True, text=True, timeout=60
    )
    if res.returncode != 0:
        raise RuntimeError(f"exit={res.returncode}\n{res.stdout}{res.stderr}")
    compact = "1" if "compact" in flag else "0"
    expected = {
        "compact": compact,
        "size": tag,
        "min_max": "1",
        "focus_hist": "1",
        "console_save": "1",
        "corrupt": "1",
        "restore": "1",
        "folders_scroll": "1",
        "editor_filter": "1",
        "drag_ok": "1",
        "shot": "1" if shots_dir is not None else "0",
        "clipped": "0",
        "overlap": "0",
    }
    fields = parse_panels_line(res.stdout)
    if not fields:
        raise RuntimeError(f"PANELS_160_OK satırı bulunamadı:\n{res.stdout}{res.stderr}")
    mismatches = [
        f"{k}: beklenen={v}, gerçek={fields.get(k)!r}"
        for k, v in expected.items()
        if fields.get(k) != v
    ]
    if mismatches:
        raise RuntimeError(
            "PANELS_160_OK alan uyuşmazlığı: "
            + ", ".join(mismatches)
            + f"\n{res.stdout}{res.stderr}"
        )
    print(res.stdout.strip())
    for shot in shots:
        if not shot.exists() or shot.stat().st_size <= 0:
            raise RuntimeError(f"Ekran görüntüsü üretilemedi: {shot}")
    return shots


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Panel ayırıcıları, Content Drawer filtre/kaydırma ve iki boyut doğrulaması."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--shots-dir", help="İki boyut PNG ekran görüntüleri dizini")
    args = parser.parse_args()

    editor = Path(args.editor).resolve(strict=True)
    repo = Path(__file__).resolve().parent.parent
    png = (repo / "tests" / "fixtures" / "images" / "red.png").resolve(strict=True)
    wav = (repo / "tests" / "fixtures" / "audio" / "tone.wav").resolve(strict=True)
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
            run_mode(
                editor,
                "--test-panels-160",
                "1360x824",
                root / "layout_normal.cfg",
                root / "proj_normal",
                png,
                wav,
                shots_dir,
                env,
            )
        )
        all_shots.extend(
            run_mode(
                editor,
                "--test-panels-160-compact",
                "960x660",
                root / "layout_compact.cfg",
                root / "proj_compact",
                png,
                wav,
                shots_dir,
                env,
            )
        )

    if shots_dir is not None and len(all_shots) != 2:
        raise RuntimeError(f"Tam iki PNG bekleniyordu, üretilen={len(all_shots)}")

    print(f"PANELS_160_ALL_OK shots_count={len(all_shots)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
