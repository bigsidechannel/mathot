"""Girdiyle hareket, temasla ses/puan, süreyle sahne geçişi, hatalı kural tanısı
ve iki pencere boyutunda (1360x824, 960x660) Rules sekmesi kırpmasızlık testi."""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument("editor")
p.add_argument("--shots-dir", default="")
args = p.parse_args()

editor = Path(args.editor).resolve()
wav = Path(__file__).resolve().parents[1] / "tests/fixtures/audio/tone.wav"
runs = [
    ("normal", "--test-rules", 0, "1360x824", "rules-1360x824.png"),
    ("compact", "--test-rules-compact", 1, "960x660", "rules-960x660.png"),
]
expected_shots = [shot_name for _, _, _, _, shot_name in runs]
shots_dir = Path(args.shots_dir).resolve() if args.shots_dir else None
if shots_dir is not None:
    shots_dir.mkdir(parents=True, exist_ok=True)
    for shot_name in expected_shots:
        (shots_dir / shot_name).unlink(missing_ok=True)

env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
expected_base = (
    "rules_ok speed=6 timer_ms=600 target=5 audio=tone2.wav del=1 "
    "move_up=1 move_down=1 undo=1 diag_errors=3"
)

for label, flag, compact, size, shot_name in runs:
    with tempfile.TemporaryDirectory() as directory:
        cmd = [str(editor), flag, str(wav)]
        shot_path = shots_dir / shot_name if shots_dir is not None else None
        if shot_path is not None:
            cmd.append(str(shot_path))
        res = subprocess.run(
            cmd,
            cwd=directory,
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
        )
        if res.returncode != 0:
            raise RuntimeError(
                f"rules({label}) başarısız (rc={res.returncode}):\n"
                f"{res.stdout}\n{res.stderr}"
            )
        lines = res.stdout.splitlines()
        expected_ui = (
            f"rules_ui_ok compact={compact} size={size} "
            "all_types=4 score_row=1 overlap=0 clipped=0"
        )
        if expected_base not in lines or expected_ui not in lines:
            raise RuntimeError(
                f"rules({label}) beklenen çıktı satırları eksik:\n{res.stdout}"
            )
        if shot_path is not None and not shot_path.is_file():
            raise RuntimeError(f"Rules ekran görüntüsü yazılmadı: {shot_path}")
        print(expected_ui)

if shots_dir is not None:
    shots = sorted(name for name in expected_shots if (shots_dir / name).is_file())
    if shots != sorted(expected_shots):
        raise RuntimeError(
            f"Beklenen Rules ekran görüntüleri eksik: beklenen={sorted(expected_shots)} bulunan={shots}"
        )
    print(f"RULES_SHOTS_OK count={len(shots)} shots={','.join(shots)}")

print("Girdi/temas/zamanlayıcı kuralları ile kopuk/geçersiz/döngü tanısı ve iki boyutta Rules UI doğrulandı.")
