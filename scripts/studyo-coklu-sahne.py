"""#104/#105: Proje içinde çoklu sahne oluşturma, korumalı geçiş ve kural sahne geçişi."""
from pathlib import Path
import os
import re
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

    def attempt_delete(copy, expected, status=""):
        before = snapshot(copy)
        result = subprocess.run(
            [editor, "--test-multi-scene-reopen", copy / "project.mtproj"],
            env={**env, "MATHOT_TEST_SCENE_DELETE": str(copy)},
            capture_output=True, text=True, timeout=30,
        )
        after = snapshot(copy)
        if (result.returncode or f"scene_delete_ok deleted={int(expected)}" not in result.stdout
                or status not in result.stdout):
            raise RuntimeError(f"{copy.name}: {result.stdout} {result.stderr} lost={before.keys() - after.keys()}")
        if not expected and before != after:
            raise RuntimeError(f"{copy.name}: başarısız silmede proje değişti")
        if expected:
            kept = {p: data for p, data in before.items()
                    if not p.name.startswith("main.mtscene") or p.name.endswith(".bak")}
            kept[Path("project.mtproj")] = after[Path("project.mtproj")]
            if after != kept or b"main_scene=scenes/scene2.mtscene" not in after[Path("project.mtproj")]:
                raise RuntimeError("Silme sonrası dosyalar veya başlangıç sahnesi yanlış")
            check = subprocess.run([player, "--project", copy, "--smoke-frames", "5"],
                                   env=env, capture_output=True, text=True, timeout=30)
            if check.returncode or "PLAYER_PROJECT_OK nodes=2" not in check.stdout:
                raise RuntimeError(check.stdout + check.stderr)

    # Editörde kurulan iki sahneli proje paketlenip temiz dizinde sahne değiştirir.
    (proj / "scenes/scene2.mtscene.autosave").write_bytes((proj / "scenes/scene2.mtscene").read_bytes())
    version = (Path(__file__).resolve().parents[1] / "VERSION").read_text(encoding="utf-8").strip()
    dist, clean = Path(root_str) / "dist", Path(root_str) / "temiz"
    clean.mkdir()
    subprocess.run([sys.executable, Path(__file__).with_name("oyun-paketle.py"), "--target", "linux",
                    "--project", proj, "--player", player, "--editor-data", editor.parent / "editor-data",
                    "--out", dist, "--name", "iki"], check=True, timeout=60)
    shutil.unpack_archive(dist / f"iki-{version}-linux-x86_64.tar.gz", clean)
    pkg = clean / f"iki-{version}-linux-x86_64"
    scenes = {p.name for p in (pkg / "project/scenes").iterdir()}
    if {"main.mtscene", "scene2.mtscene"} - scenes or any(n.endswith((".selection", ".autosave")) for n in scenes):
        raise RuntimeError(f"Paket sahneleri yanlış: {sorted(scenes)}")
    play = subprocess.run([pkg / "oyna.sh", "--smoke-frames", "60"], cwd=clean, env=env,
                          capture_output=True, text=True, timeout=30)
    if play.returncode or "PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene" not in play.stdout:
        raise RuntimeError(play.stdout + play.stderr)
    print("packaged_two_scene_ok")

    # Editörün ürettiği zamanlayıcıyı farklı hedeflerle kaydet.
    def write_targets(path, *targets):
        template = (proj / "scenes/main.mtscene.rules").read_bytes().split(b"\n", 2)[2]
        body = b"".join(template.replace(b"scenes/scene2.mtscene", target) for target in targets)
        checksum = 14695981039346656037
        for byte in body:
            checksum = ((checksum ^ byte) * 1099511628211) & 0xffffffffffffffff
        path.write_bytes(f"mathot-rules-v1\nchecksum={checksum:016x}\n".encode() + body)

    for case, target in (("link", b"scenes/main.mtscene"), ("filename", b"main.mtscene"),
                         ("short", b"main"), ("relative", b"./scenes/./main.mtscene")):
        copy = shutil.copytree(proj, Path(root_str) / case)
        rules = copy / "scenes/scene2.mtscene.rules"
        write_targets(rules, target)
        attempt_delete(copy, False, "Delete blocked: change rule #1 in scene2.mtscene")
        if case == "link":
            play = subprocess.run([player, "--project", copy, "--smoke-frames", "30"],
                                  env=env, capture_output=True, text=True, timeout=30)
            # Oyuncu iki sahne arasında gidip gelir. Son hedef kare zamanına bağlıdır.
            # Sayaç ikiye ulaştıysa scene2 kuralı main sahnesine geri döndü.
            match = re.search(r"PLAYER_SCENE_SWITCH target=\S+ count=(\d+)", play.stdout)
            if play.returncode or not match or int(match.group(1)) < 2:
                raise RuntimeError(play.stdout + play.stderr)
            write_targets(rules, b"restart")
            attempt_delete(copy, True)
        print(f"scene_delete_{case}_ok")

    copy = shutil.copytree(proj, Path(root_str) / "third")
    shutil.copyfile(copy / "scenes/scene2.mtscene", copy / "scenes/scene3.mtscene")
    rules = copy / "scenes/scene3.mtscene.rules"
    write_targets(rules, b"scenes/scene2.mtscene", b"main")
    attempt_delete(copy, False, "Delete blocked: change rule #2 in scene3.mtscene")
    rules.write_bytes(b"corrupt")
    attempt_delete(copy, False, "Delete blocked: check rules in scene3.mtscene")
    write_targets(rules, *([b"restart"] * 32), b"main")
    attempt_delete(copy, False, "Delete blocked: check rules in scene3.mtscene")
    rules.unlink()
    rules.mkdir()
    attempt_delete(copy, False, "Delete blocked: check rules in scene3.mtscene")
    rules.rmdir()
    write_targets(rules, b"scenes/scene2.mtscene")
    attempt_delete(copy, True)
    print("scene_delete_third_ok")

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
        attempt_delete(copy, case == "success")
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
