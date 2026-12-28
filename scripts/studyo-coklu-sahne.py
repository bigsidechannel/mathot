"""#104/#105: Proje içinde çoklu sahne oluşturma, korumalı geçiş ve kural sahne geçişi."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-coklu-sahne.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
player = editor.with_name("mathot-player" + editor.suffix)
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

    # Her silme deneyi yalnızca ayrı bir geçici kopyayı kullanır.
    def snapshot(folder):
        return {f.relative_to(folder): f.read_bytes() if f.is_file() else None
                for f in folder.rglob("*")}

    for case in ("scene", "layers", "sidecar", "manifest", "tmp", "success"):
        copy = shutil.copytree(proj, Path(root_str) / case)
        scenes = copy / "scenes"
        if case == "scene":
            (scenes / "scene2.mtscene").write_bytes(b"corrupt")
        elif case == "layers":
            (scenes / "scene2.mtscene.layers").write_bytes(b"corrupt")
        elif case == "sidecar":
            (scenes / "main.mtscene.nav").mkdir()
        elif case == "manifest":
            (copy / "project.mtproj.tmp").mkdir()
        elif case == "tmp":
            (copy / "project.mtproj.tmp").write_bytes(b"keep")
        (scenes / "main.mtscene.bak").write_bytes(b"keep")
        before = snapshot(copy)
        result = subprocess.run(
            [editor, "--test-multi-scene-reopen", copy / "project.mtproj"],
            env={**env, "MATHOT_TEST_SCENE_DELETE": str(copy)},
            capture_output=True, text=True, timeout=30,
        )
        after = snapshot(copy)
        if result.returncode or f"scene_delete_ok deleted={int(case == 'success')}" not in result.stdout:
            raise RuntimeError(f"{case}: {result.stdout} {result.stderr} lost={before.keys() - after.keys()}")
        if case != "success" and before != after:
            raise RuntimeError(f"{case}: başarısız silmede proje değişti")
        if case == "success":
            expected = {p: data for p, data in before.items()
                        if not p.name.startswith("main.mtscene") or p.name.endswith(".bak")}
            expected[Path("project.mtproj")] = after[Path("project.mtproj")]
            if after != expected or b"main_scene=scenes/scene2.mtscene" not in after[Path("project.mtproj")]:
                raise RuntimeError("Silme sonrası dosyalar veya başlangıç sahnesi yanlış")
            check = subprocess.run([player, "--project", copy, "--smoke-frames", "5"],
                                   env=env, capture_output=True, text=True, timeout=30)
            if check.returncode or "PLAYER_PROJECT_OK nodes=2" not in check.stdout:
                raise RuntimeError(check.stdout + check.stderr)
        print(f"scene_delete_{case}_ok")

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
