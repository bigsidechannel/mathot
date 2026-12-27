"""#104/#105: Proje içinde çoklu sahne oluşturma, korumalı geçiş ve kural sahne geçişi."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-coklu-sahne.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
player = editor.with_name("mathot-player")
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    proj = Path(root_str) / "IkiSahne"
    r1 = subprocess.run(
        [editor, "--test-multi-scene", proj],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "multi_scene_ok scenes=2 s1_nodes=1 s2_nodes=2 switch=scene2" not in r1.stdout:
        raise RuntimeError(r1.stdout + r1.stderr)
    r2 = subprocess.run(
        [editor, "--test-multi-scene-reopen", proj / "project.mtproj"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2" not in r2.stdout:
        raise RuntimeError(r2.stdout + r2.stderr)
    r3 = subprocess.run(
        [player, "--project", proj, "--smoke-frames", "20"],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0" not in r3.stdout:
        raise RuntimeError(r3.stdout + r3.stderr)
    if "PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2" not in r3.stdout:
        raise RuntimeError(r3.stdout + r3.stderr)
    print(r1.stdout.strip() + " | " + r2.stdout.strip() + " | player_switch_ok")
    for number in range(3, 66):
        (proj / "scenes" / f"scene{number}.mtscene").write_bytes(
            (proj / "scenes" / "main.mtscene").read_bytes())
    growth = subprocess.run(
        [editor, "--test-multi-scene-reopen", proj / "project.mtproj"],
        env={**env, "MATHOT_TEST_MANY_SCENES": "1"}, capture_output=True, text=True, timeout=30,
    )
    if growth.returncode or "multi_scene_growth_ok scenes=66" not in growth.stdout:
        raise RuntimeError(growth.stdout + growth.stderr)
    print(growth.stdout.strip())
