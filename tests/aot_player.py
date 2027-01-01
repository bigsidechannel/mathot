"""Run with a Player built using -DMATHOT_GAME_SCRIPTS=<repo>/tests/aot/game."""
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

from packager_audit import PACKAGER, VERSION, node_line, write_checksummed


def check(player: Path, project: Path) -> None:
    source = (Path(__file__).parent / "aot/game/award.mt2").read_bytes()
    script = project / "scripts/award.mt2"
    script.parent.mkdir()
    script.write_bytes(source)
    write_checksummed(project / "project.mtproj", "mathot-project-v1",
                      f"name=AotGame\nengine={VERSION}\nmain_scene=scenes/main.mtscene\n")
    write_checksummed(project / "scenes/main.mtscene", "mathot-scene-v1",
                      node_line(1, "Hero", ""))
    write_checksummed(project / "scenes/main.mtscene.rules", "mathot-rules-v2",
                      "rule|0|8|1|1|1.000000|0|scripts/award.mt2#award(5)\n")
    runtime = [str(player), "--project", str(project)]
    if sys.platform.startswith("linux"):
        dist = project.parent / "dist"
        subprocess.run(
            [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(project),
             "--player", str(player), "--editor-data", str(player.parent / "editor-data"),
             "--out", str(dist), "--name", "AotGame"], check=True, timeout=60)
        with tarfile.open(next(dist.glob("*.tar.gz"))) as archive:
            archive.extractall(dist, filter="data")
        launch = next(dist.glob("*/oyna.sh"))
        runtime = [str(launch)]
        script = launch.parent / "project/scripts/award.mt2"
        if script.read_bytes() != source:
            raise AssertionError("Packaged script differs from the source")
    for label, data, expected, native in [
        ("compiled", source, 15, True),
        ("edited", source.replace(b"score(n)", b"score(7)"), 21, False),
        ("invalid", b"fn award(", 0, False),
        ("restored", source, 15, True),
    ]:
        script.write_bytes(data)
        state = project / f"{label}.txt"
        run = subprocess.run(
            [*runtime, "--smoke-frames", "3",
             "--test-right", "--state-out", str(state)],
            env={**os.environ, "MATHOT_AOT_TRACE": "1"}, cwd=project,
            capture_output=True, text=True, timeout=45)
        log = run.stdout + run.stderr
        if run.returncode or not state.exists():
            raise AssertionError(log)
        lines = state.read_text(encoding="utf-8").splitlines()
        summary = ("script_rules calls=0 last=0 errs=3" if label == "invalid"
                   else f"script_rules calls=3 last={expected} errs=0")
        if (f"score {expected}" not in lines or summary not in lines or
                ("script_aot scripts/award.mt2" in log) != native):
            raise AssertionError((label, lines, log))
        print(label, expected, flush=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        project = Path(folder) / "game"
        project.mkdir()
        check(Path(sys.argv[1]).resolve(), project)
