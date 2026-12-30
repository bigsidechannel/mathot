"""Tests for Mathot starter project generator (`tools/new_project.py`)."""

from __future__ import annotations

import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import new_project  # noqa: E402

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
    def test_template_ids_match_c_hub_core(self) -> None:
        self.assertEqual(set(new_project.TEMPLATES.keys()), EXPECTED_TEMPLATES)
        hub_src = (ROOT / "src" / "editor" / "hub.c").read_text(encoding="utf-8")
        hub_ids = set(re.findall(r'\.id\s*=\s*"([a-z_]+)"', hub_src))
        self.assertEqual(hub_ids, EXPECTED_TEMPLATES)

    def test_all_templates_generate_valid_projects_and_compile_c23(self) -> None:
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        std_flag = "-std=c23"
        if cc:
            probe = subprocess.run(
                [cc, "-std=c23", "-x", "c", "-c", "-", "-o", "/dev/null"],
                input="",
                capture_output=True,
                text=True,
            )
            if probe.returncode != 0:
                std_flag = "-std=c2x"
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

                if cc:
                    so_path = created / "build" / "game_module.so"
                    res = subprocess.run(
                        [
                            cc,
                            std_flag,
                            "-Wall",
                            "-Wextra",
                            "-Wpedantic",
                            "-Werror",
                            "-shared",
                            "-fPIC",
                            "-I",
                            str(created / "include"),
                            str(created / "src" / "game_module.c"),
                            "-o",
                            str(so_path),
                        ],
                        capture_output=True,
                        text=True,
                    )
                    self.assertEqual(res.returncode, 0, msg=f"{tpl} C23 build failed:\n{res.stderr}")
                    self.assertTrue(so_path.is_file())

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

            for bad_name in ("", "   ", "Line1\nLine2", "A" * 61):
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
