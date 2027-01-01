"""Exercise examples extracted from the English and Turkish user guides.

Only reviewed argv lists run. Never pass Markdown to a shell, start a second
Colab runtime or try to install packages from within a documentation test.
"""

from __future__ import annotations

import hashlib
from pathlib import Path
import re
import shlex
import shutil
import sys
import tarfile
import tempfile
import unittest

from starter_support import LIBRARY, ROOT, build_module, checked, compiler

sys.path.insert(0, str(ROOT / "tools"))
import docs_catalog  # noqa: E402
import new_project  # noqa: E402


def examples(lang: str, key: str, kind: str) -> list[str]:
    text = (ROOT / docs_catalog.PAGES[lang][key].source).read_text(encoding="utf-8")
    return re.findall(rf"^```{kind}[ \t]*\n(.*?)^```[ \t]*$", text, re.MULTILINE | re.DOTALL)


def commands(lang: str, key: str) -> list[list[str]]:
    result = []
    for code in examples(lang, key, "(?:bash|sh)"):
        for line in code.replace("\\\n", " ").splitlines():
            if line.strip().startswith("python3 tools/mathot_cli.py "):
                result.append(shlex.split(line)[2:])
    return result


GAME = ["new", "platformer", "my-first-game", "--name", "My First Game"]
SDK = ["new", "topdown", "my-game"]
PACKAGE = ["package", "game", "--target", "linux", "--project", "my-first-game",
           "--player", "build-gpu/mathot-player", "--editor-data", "build-gpu/editor-data",
           "--name", "my-first-game", "--out", "dist"]
LINUX_CC = ["cc", "-std=c2x", "-O2", "-Wall", "-Wextra", "-Werror",
            "-shared", "-fPIC", "-Iinclude", "src/game_module.c", "-o", "scripts/game_module.so"]
START = [["new", "--list"], GAME, ["check", "docs"], ["check", "quality"],
         ["check", "licenses", "--repo"], ["studio", "--list"],
         ["studio", "keyboard", "build-gpu/mathot-editor"],
         ["package", "apps", "build-gpu", "dist"],
         ["package", "wasm", "--build-dir", "build-wasm/showcase/star_courier",
          "--app", "star_courier", "--out", "dist/wasm"],
         ["llms", "--check"], ["colab", "debug"]]
CLI = [sys.executable, str(ROOT / "tools/mathot_cli.py")]


def package_example(work: Path, player: Path | None) -> Path:
    """Use the exact arguments printed in both tutorials. A CPU build only
    checks the archive layout. The Vulkan test runs the actual moved game."""
    build = work / "build-gpu"
    build.mkdir()
    if player:
        shutil.copy2(player, build / "mathot-player")
        shutil.copytree(player.parent / "editor-data", build / "editor-data")
    else:
        (build / "mathot-player").write_bytes(b"CPU-only packaging fixture\n")
        (build / "mathot-player").chmod(0o755)
        (build / "editor-data").mkdir()
    argv = commands("tr", "game")
    if argv != [GAME, PACKAGE] or commands("en", "game") != argv:
        raise AssertionError("Unexpected package arguments in the tutorial")
    checked([*CLI, *argv[1]], work)
    archives = list((work / "dist").glob("*.tar.gz"))
    if len(archives) != 1:
        raise AssertionError(f"Expected a single archive, got {archives}")
    archive = archives[0]
    digest = archive.with_name(archive.name + ".sha256").read_text(encoding="utf-8").split()[0]
    if digest != hashlib.sha256(archive.read_bytes()).hexdigest():
        raise AssertionError("Package checksum mismatch")
    return archive


class Examples(unittest.TestCase):
    def test_reviewed_commands(self):
        for lang in ("en", "tr"):
            self.assertEqual(commands(lang, "start"), START)
            self.assertEqual(commands(lang, "game"), [GAME, PACKAGE])
            self.assertEqual(commands(lang, "sdk"), [SDK])
            self.assertEqual(examples(lang, "api", "cmake"),
                             ["find_package(mathot 2.0 CONFIG REQUIRED)\n"
                              "target_link_libraries(my_game PRIVATE mathot::mathot)\n"])
            builds = [shlex.split(line) for block in examples(lang, "sdk", "bash")
                      for line in block.splitlines() if line.startswith("cc ")]
            self.assertEqual(builds, [LINUX_CC])
        for kind in ("bash", "bat", "c"):
            self.assertEqual(examples("en", "sdk", kind), examples("tr", "sdk", kind))
        with tempfile.TemporaryDirectory() as tmp:
            self.assertIn("platformer", checked([*CLI, *START[0]], Path(tmp)))
            self.assertIn("keyboard", checked([*CLI, "studio", "--list"], Path(tmp)))

    def test_each_sdk_listing(self):
        for lang, pages in docs_catalog.PAGES.items():
            listings = [(key, src) for key in pages for src in examples(lang, key, r"(?:c|c23)")]
            self.assertEqual([key for key, _ in listings], ["sdk", "sdk"], "Register a host test for new examples")
            with self.subTest(lang=lang), tempfile.TemporaryDirectory(prefix="docs sdk ") as tmp:
                root = Path(tmp)
                self.assertEqual(commands(lang, "sdk"), [SDK])
                checked([*CLI, *SDK], root)
                game = root / "my-game"
                (game / "src/game_module.c").write_bytes(listings[0][1].encode("utf-8"))
                self.assertTrue(build_module(game, "guide").is_file())
                if sys.platform.startswith("linux"):
                    checked([compiler(), *LINUX_CC[1:]], game)
                # Apply the migration steps from section 6 to the complete v1 example.
                source = listings[0][1].replace("static unsigned jumps;", "@STATE@")
                source = re.sub(r"\bjumps\b", "state.jumps", source)
                source = source.replace("@STATE@", listings[1][1]).replace(
                    ".abi_version = MT_SDK2D_ABI_V1,",
                    ".abi_version = MT_SDK2D_ABI_V2, .state_schema = schema,")
                (game / "src/game_module.c").write_bytes(source.encode("utf-8"))
                self.assertTrue(build_module(game, "guide-v2").is_file())

    def test_create_and_package(self):
        with tempfile.TemporaryDirectory(prefix="docs game ") as tmp:
            work = Path(tmp)
            checked([*CLI, *GAME], work)
            archive = package_example(work, None)
            with tarfile.open(archive) as stream:
                files = stream.getnames()
                for required in ("oyna.sh", "mathot-player", "project/project.mtproj",
                                 "project/scenes/main.mtscene", "project/assets/player.png"):
                    self.assertTrue(any(name.endswith("/" + required) for name in files), required)


def play(player: Path) -> None:
    """Full Linux run under the same X display as the other Studio suites."""
    with tempfile.TemporaryDirectory(prefix="mathot example ") as tmp:
        work = Path(tmp)
        game = work / "my-first-game"
        checked([*CLI, *GAME], work)
        path = work / "input.txt"
        state = work / "state.txt"

        def simulate(command: list[str], frames: int, inputs: str, expected: int) -> str:
            path.write_bytes(inputs.encode("ascii"))
            state.unlink(missing_ok=True)
            out = checked([*command, "--test-input-script", str(path), "--smoke-frames",
                           str(frames), "--width", "640", "--height", "360",
                           "--state-out", str(state)], work, timeout=65)
            if "PLAYER_PROJECT_OK" not in out or f"frames={frames} score={expected}\n" not in out:
                raise AssertionError(out[-1200:])
            data = state.read_text(encoding="utf-8")
            if f"\nscore {expected}\n" not in data:
                raise AssertionError(data)
            return data

        # D (7) moves right, Space (44) jumps from the crate towards the ledge.
        jump = "0 key_down 7\n57 key_down 44\n59 key_up 44\n95 key_up 7\n"
        command = [str(player), "--project", str(game)]
        checked([compiler(), *LINUX_CC[1:]], game)
        landed = simulate(command, 120, jump, 10)
        if ("logic_rt hot=1" not in landed or
                not re.search(r"^node 4 4\.\d+ 1\.\d+ .* 1$", landed, re.M) or
                not re.search(r"^node 6 .* 0$", landed, re.M)):
            raise AssertionError(landed)
        if list((game / "scripts").glob("*.hot.*")):
            raise AssertionError("Player left a temporary module on disk")
        archive = package_example(work, player)
        moved = work / "moved game"
        with tarfile.open(archive) as stream:
            if hasattr(tarfile, "data_filter"):
                stream.extractall(moved, filter="data")
            else:
                for entry in stream:
                    dest = (moved / entry.name).resolve()
                    if not dest.is_relative_to(moved) or not (entry.isdir() or entry.isfile()):
                        raise AssertionError(entry.name)
                    stream.extract(entry, moved)
        launcher, = moved.glob("*/oyna.sh")
        game.rename(work / "original")
        if simulate([str(launcher)], 120, jump, 10) != landed:
            raise AssertionError("Moved game diverged from the source project")

        # Verify the three rules a user creates in the no-code branch.
        checked([*CLI, *GAME], work)
        rules = (b"rule|0|0|4|0|3.0000|0|\nrule|1|3|4|6|0.0000|0|\n"
                 b"rule|1|4|4|6|0.0000|0|\n")
        head = f"mathot-rules-v1\nchecksum={new_project.fnv1a_64(rules):016x}\n"
        (game / "scenes/main.mtscene.rules").write_bytes(head.encode("ascii") + rules)
        direct = simulate(command, 175, "0 key_down 7\n0 key_down 26\n59 key_up 26\n163 key_up 7\n", 10)
        if "hot=1" in direct or not re.search(r"^node 6 .* 0$", direct, re.M):
            raise AssertionError(direct)

        checked([*CLI, *SDK], work)
        sdk = work / "my-game"
        listing, _ = examples("tr", "sdk", "c")
        (sdk / "src/game_module.c").write_bytes(listing.encode("utf-8"))
        checked([compiler(), *LINUX_CC[1:]], sdk)
        scored = simulate([str(player), "--project", str(sdk)], 60,
                          "0 key_down 44\n30 key_up 44\n35 key_down 44\n40 key_up 44\n", 2)
        if "logic_rt hot=1" not in scored or not (sdk / LIBRARY).is_file():
            raise AssertionError(scored)
        print("DOCS_PLAYER_OK ledge=1 pickup=10 moved=1 visual_rules=10 sdk_score=2")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--player":
        play(Path(sys.argv[2]).resolve())
    else:
        unittest.main()
