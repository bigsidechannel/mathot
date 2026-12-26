"""#151: Editör seçme/çoğaltma/silme, Snap/ızgara ve koruma ergonomi testi."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def run_mode(editor: Path, flag: str, tag: str, proj: Path,
             shot: Path | None, env: dict[str, str]) -> Path | None:
    cmd = [str(editor), flag, str(proj)]
    if shot is not None:
        cmd.append(str(shot))
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=45)
    if res.returncode != 0:
        raise RuntimeError(f"exit={res.returncode}\n{res.stdout}{res.stderr}")
    compact = "1" if "compact" in flag else "0"
    want = f"ERGONOMY_TEST_OK compact={compact}"
    if want not in res.stdout or "assets_ok=1" not in res.stdout:
        raise RuntimeError(res.stdout + res.stderr)
    print(res.stdout.strip())
    if shot is not None and (not shot.exists() or shot.stat().st_size <= 0):
        raise RuntimeError(f"Ekran görüntüsü üretilemedi: {shot}")

    reopen = subprocess.run(
        [str(editor), "--test-ergonomy-reopen", str(proj / "project.mtproj")],
        env=env,
        capture_output=True,
        text=True,
        timeout=30,
    )
    if reopen.returncode != 0 or "ergonomy_reopen_ok count=4 parent_ok=1 dup_parity=1 assets_ok=1" not in reopen.stdout:
        raise RuntimeError(reopen.stdout + reopen.stderr)
    print(reopen.stdout.strip())
    return shot


def main() -> int:
    parser = argparse.ArgumentParser(
        description="#151 editör ergonomi doğrulaması (en fazla 2 PNG)."
    )
    parser.add_argument("editor", help="mathot-editor ikili yolu")
    parser.add_argument("--shots-dir", help="En fazla 2 PNG (1360x824 ve 960x660) dizini")
    args = parser.parse_args()

    editor = Path(args.editor).resolve(strict=True)
    shots_dir = Path(args.shots_dir).resolve() if args.shots_dir else None
    if shots_dir is not None:
        shots_dir.mkdir(parents=True, exist_ok=True)
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

    shots: list[Path] = []
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        s1 = shots_dir / "ergonomy-1360x824.png" if shots_dir else None
        s2 = shots_dir / "ergonomy-960x660.png" if shots_dir else None
        if run_mode(editor, "--test-ergonomy", "1360x824", root / "proj_normal", s1, env):
            shots.append(s1)
        if run_mode(editor, "--test-ergonomy-compact", "960x660", root / "proj_compact", s2, env):
            shots.append(s2)

    print(f"ERGONOMY_ALL_OK shots_count={len(shots)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
