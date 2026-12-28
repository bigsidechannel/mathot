"""#100: Editörden tek düğmeyle bağımsız oyun paketi üretme ve temiz dizinde oynatma."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

if len(sys.argv) != 2:
    sys.exit("Kullanım: python3 scripts/studyo-paketle-editor.py build-gpu/mathot-editor")

editor = Path(sys.argv[1]).resolve(strict=True)
repo = Path(__file__).resolve().parent.parent
red = repo / "tests/fixtures/images/red.png"
green = repo / "tests/fixtures/images/green.png"
wav = repo / "tests/fixtures/audio/tone.wav"
env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    proj = root / "oyun_projesi"
    out_pkg = root / "paket_cikti"
    clean_dir = root / "temiz_sistem" / "oyun"

    subprocess.run(
        [editor, "--test-nocode-build", proj, red, green, wav],
        env=env, check=True, timeout=30,
    )
    autosave = Path("scenes/main.mtscene.autosave")
    (proj / autosave).write_bytes((proj / "scenes/main.mtscene").read_bytes())
    res = subprocess.run(
        [editor, "--test-export-game", proj, out_pkg],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "export_game_ok files=6 guard=preserved" not in res.stdout:
        raise RuntimeError(res.stdout + res.stderr)

    selection = Path("scenes/main.mtscene.selection")
    if not (proj / selection).is_file() or (out_pkg / "project" / selection).exists():
        raise RuntimeError("Seçim dosyası yalnızca editör projesinde kalmalı.")
    if not (proj / autosave).is_file() or (out_pkg / "project" / autosave).exists():
        raise RuntimeError("Kurtarma kopyası yalnızca editör projesinde kalmalı.")

    # Paketi bambaşka temiz dizine taşı ve özgün projeyi sil.
    clean_dir.parent.mkdir(parents=True, exist_ok=True)
    shutil.move(str(out_pkg), str(clean_dir))
    shutil.rmtree(proj)

    launcher = clean_dir / ("oyna.bat" if os.name == "nt" else "oyna.sh")
    play = subprocess.run(
        [str(launcher), "--smoke-frames", "5"],
        cwd=clean_dir.parent, env=env, capture_output=True, text=True,
        check=True, timeout=30,
    )
    if "PLAYER_PROJECT_OK nodes=2 rules=4 frames=5" not in play.stdout:
        raise RuntimeError(play.stdout + play.stderr)

    # #110/#113: İki sahneli + alt klasör varlıklı projeyi paketle, boşluk ve
    # Türkçe karakterli dizine taşı ve oyna.sh ile sına.
    m_proj = root / "iki_sahne_proje"
    m_out = root / "iki_sahne_paket"
    m_clean = root / "temiz sistem" / "Oyun Paketi Şölen"
    subprocess.run(
        [editor, "--test-multi-scene", m_proj],
        env=env, check=True, timeout=30,
    )
    sub_asset = m_proj / "assets" / "sub" / "hero.png"
    sub_asset.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(red, sub_asset)
    res2 = subprocess.run(
        [editor, "--test-export-game", m_proj, m_out],
        env=env, capture_output=True, text=True, check=True, timeout=30,
    )
    if "export_game_ok files=6 guard=preserved" not in res2.stdout:
        raise RuntimeError(res2.stdout + res2.stderr)
    m_clean.parent.mkdir(parents=True, exist_ok=True)
    shutil.move(str(m_out), str(m_clean))
    shutil.rmtree(m_proj)
    for rel in ("project/scenes/main.mtscene", "project/scenes/scene2.mtscene",
                "project/assets/sub/hero.png", "VERSION.txt",
                "LICENSES/third_party.md"):
        if not (m_clean / rel).is_file():
            raise RuntimeError(f"Eksik paket dosyası: {rel}")
    launcher2 = m_clean / ("oyna.bat" if os.name == "nt" else "oyna.sh")
    play2 = subprocess.run(
        [str(launcher2), "--smoke-frames", "20"],
        cwd=m_clean.parent, env=env, capture_output=True, text=True,
        check=True, timeout=30,
    )
    if ("PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0" not in play2.stdout or
            "PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count=1 nodes=2" not in play2.stdout):
        raise RuntimeError(play2.stdout + play2.stderr)

print("editor_export_game_ok moved_clean=1 unicode_space=1 multi_scene_export=1 PLAYER_PROJECT_OK")
