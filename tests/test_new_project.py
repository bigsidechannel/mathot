"""Tests for Mathot starter project generator (`tools/new_project.py`)."""

from __future__ import annotations

from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import new_project  # noqa: E402


class NewProjectTests(unittest.TestCase):
    def test_all_templates_generate_valid_projects_and_compile_c23(self) -> None:
        cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        with tempfile.TemporaryDirectory(prefix="mathot_tpl_") as tmp:
            for tpl in ("blank", "platformer", "topdown"):
                out = Path(tmp) / f"demo_{tpl}"
                created = new_project.create_project(tpl, out, f"Demo {tpl}")
                self.assertTrue((created / "project.mtproj").is_file())
                self.assertTrue((created / "scenes" / "main.mtscene").is_file())
                self.assertTrue((created / "include" / "mathot_sdk2d.h").is_file())
                self.assertTrue((created / "src" / "game_module.c").is_file())
                self.assertTrue((created / ".vscode" / "tasks.json").is_file())
                self.assertTrue((created / ".vscode" / "settings.json").is_file())

                # Verify checksums in project.mtproj and main.mtscene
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

                # Compile generated C23 gameplay module strictly if a C compiler is present
                if cc:
                    so_path = created / "build" / "game_module.so"
                    res = subprocess.run(
                        [
                            cc,
                            "-std=c23",
                            "-Wall",
                            "-Wextra",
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


if __name__ == "__main__":
    unittest.main()
