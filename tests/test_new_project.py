"""Tests for Mathot starter project generator (`tools/new_project.py`)."""

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import new_project  # noqa: E402
from starter_support import build_module, checked  # noqa: E402

HUB = None
if "--hub" in sys.argv:
    index = sys.argv.index("--hub")
    HUB = Path(sys.argv[index + 1]).resolve()
    del sys.argv[index:index + 2]

EXPECTED_TEMPLATES = {
    "blank",
    "platformer",
    "topdown",
    "metroidvania",
    "roguelike",
    "fighter",
    "bullet_hell",
    "tower_defense",
    "physics_puzzle",
    "cozy_rpg",
    "rhythm",
    "visual_novel",
    "twin_stick",
    "deckbuilder",
    "endless_runner",
}


class NewProjectTests(unittest.TestCase):
    def test_catalog_in_view(self) -> None:
        self.assertEqual(set(new_project.TEMPLATES), EXPECTED_TEMPLATES)
        for key, spec in new_project.TEMPLATES.items():
            with self.subTest(template=key):
                nodes = spec["nodes"]
                self.assertLessEqual(len(nodes), 8)
                self.assertEqual(sum(n[8] == "Player" and n[7] for n in nodes), 1)
                for _, _, x, y, _, w, h, visible, name, asset in nodes:
                    self.assertGreater(min(w, h), 0)
                    if not visible:
                        self.assertEqual(asset, "assets/valley.png")
                        continue
                    self.assertLessEqual(abs(x) + w / 2, 8, name)
                    self.assertLessEqual(abs(y) + h / 2, 4.5, name)

    @unittest.skipUnless(HUB, "CTest supplies the Project Hub executable")
    def test_hub_and_cli_emit_identical_projects(self):
        with tempfile.TemporaryDirectory(prefix="mathot hub ") as tmp:
            folder = Path(tmp)
            checked([str(HUB), "--emit-starters", str(new_project.ASSETS_DIR)], folder)
            self.assertEqual({f.name for f in folder.iterdir()}, EXPECTED_TEMPLATES)
            for key in sorted(EXPECTED_TEMPLATES):
                cli = new_project.create_project(key, folder / "cli" / key)
                hub = folder / key
                for relative in ("project.mtproj", "scenes/main.mtscene", "src/game_module.c",
                                 "include/mathot_sdk2d.h"):
                    with self.subTest(template=key, path=relative):
                        self.assertEqual((cli / relative).read_bytes(), (hub / relative).read_bytes())
                self.assertEqual(sorted(p.name for p in (cli / "assets").iterdir()),
                                 sorted(p.name for p in (hub / "assets").iterdir()))

    def test_all_templates_generate_valid_projects_and_compile_c23(self) -> None:
        canonical_sdk = (ROOT / "assets" / "editor" / "mathot_sdk2d.h").read_bytes()
        with tempfile.TemporaryDirectory(prefix="mathot_tpl_") as tmp:
            for tpl in sorted(EXPECTED_TEMPLATES):
                out = Path(tmp) / f"demo_{tpl}"
                created = new_project.create_project(tpl, out, f"Demo {tpl}")
                self.assertTrue((created / "project.mtproj").is_file())
                self.assertTrue((created / "scenes" / "main.mtscene").is_file())
                self.assertEqual((created / "include" / "mathot_sdk2d.h").read_bytes(), canonical_sdk)
                self.assertTrue((created / "src" / "game_module.c").is_file())
                self.assertTrue((created / ".vscode" / "tasks.json").is_file())
                self.assertTrue((created / ".vscode" / "settings.json").is_file())

                proj_lines = (created / "project.mtproj").read_text(encoding="utf-8").splitlines(True)
                self.assertEqual(proj_lines[0], "mathot-project-v1\n")
                expected_sum = f"checksum={new_project.fnv1a_64(''.join(proj_lines[2:]).encode('utf-8')):016x}\n"
                self.assertEqual(proj_lines[1], expected_sum)

                scene_lines = (created / "scenes" / "main.mtscene").read_text(encoding="utf-8").splitlines(True)
                self.assertEqual(scene_lines[0], "mathot-scene-v1\n")
                expected_scene_sum = (
                    f"checksum={new_project.fnv1a_64(''.join(scene_lines[2:]).encode('utf-8')):016x}\n"
                )
                self.assertEqual(scene_lines[1], expected_scene_sum)

                for asset in new_project.TEMPLATES[tpl]["assets"]:  # type: ignore[union-attr]
                    self.assertTrue((created / "assets" / str(asset)).is_file())

                for rel in ("project.mtproj", "scenes/main.mtscene"):
                    self.assertNotIn(b"\r", (created / rel).read_bytes())
                task = json.loads((created / ".vscode/tasks.json").read_text(encoding="utf-8"))["tasks"][0]
                self.assertIn("scripts/game_module.so", task["command"])
                self.assertIn("scripts/game_module.so", task["osx"]["command"])
                self.assertIn("scripts\\game_module.dll", task["windows"]["command"])
                spec = new_project.TEMPLATES[tpl]
                mode = "platform" if spec["side_scroll"] else "arena" if spec["speed"] else "stationary"
                self.assertTrue(build_module(created, mode).is_file())

    def test_cli_list_filters_and_json(self) -> None:
        script = str(ROOT / "tools" / "new_project.py")
        all_res = subprocess.run([sys.executable, script, "--list", "--json"], capture_output=True, text=True)
        self.assertEqual(all_res.returncode, 0, all_res.stderr)
        data = json.loads(all_res.stdout)
        self.assertEqual(len(data), 15)
        self.assertEqual({item["id"] for item in data}, EXPECTED_TEMPLATES)

        act_res = subprocess.run(
            [sys.executable, script, "--list", "--category", "Action", "--json"],
            capture_output=True,
            text=True,
        )
        self.assertEqual(act_res.returncode, 0, act_res.stderr)
        act_data = json.loads(act_res.stdout)
        self.assertEqual({item["id"] for item in act_data}, {"metroidvania", "fighter", "twin_stick"})

        plain = subprocess.run([sys.executable, script, "--list"], capture_output=True, text=True)
        self.assertEqual(plain.returncode, 0)
        self.assertIn("metroidvania", plain.stdout)

        missing_args = subprocess.run([sys.executable, script], capture_output=True, text=True)
        self.assertEqual(missing_args.returncode, 2)

    def test_invalid_inputs_preserve_existing_files(self) -> None:
        with tempfile.TemporaryDirectory(prefix="mathot_tpl_bad_") as tmp:
            non_empty = Path(tmp) / "existing"
            non_empty.mkdir()
            sentinel = non_empty / "keep.txt"
            sentinel.write_text("do-not-touch", encoding="utf-8")

            with self.assertRaises(FileExistsError):
                new_project.create_project("platformer", non_empty, "Clash")
            self.assertEqual(sentinel.read_text(encoding="utf-8"), "do-not-touch")

            with self.assertRaises(ValueError):
                new_project.create_project("nonexistent_genre", Path(tmp) / "bad1", "X")

            for bad_name in ("", "   ", "Line1\nLine2", "A" * 61, "🎮" * 32):
                with self.assertRaises(ValueError):
                    new_project.create_project("blank", Path(tmp) / "bad2", bad_name)

            bad_cli = subprocess.run(
                [sys.executable, str(ROOT / "tools" / "new_project.py"), "unknown", str(Path(tmp) / "bad3")],
                capture_output=True,
                text=True,
            )
            self.assertEqual(bad_cli.returncode, 1)


if __name__ == "__main__":
    unittest.main()
