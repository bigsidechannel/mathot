"""Tests for `tools/scene_apply.py` and `tools/llms_export.py` (D10.6)."""

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import llms_export  # noqa: E402
import scene_apply  # noqa: E402

CLI = ROOT / "tools" / "mathot_cli.py"


def patch(*ops: dict) -> dict:
    return {"schema": scene_apply.SCHEMA, "ops": list(ops)}


class SceneApplyTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self._tmp.name)
        self.scene = self.dir / "a.mtscene"
        scene_apply.SCENE.write_scene_atomic(self.scene, {})

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def write_patch(self, data: object) -> Path:
        path = self.dir / "p.json"
        path.write_text(json.dumps(data), encoding="utf-8")
        return path

    def test_success_builds_tree_with_refs(self) -> None:
        p = self.write_patch(patch(
            {"op": "add_node", "ref": "root", "name": "World"},
            {"op": "add_node", "ref": "hero", "name": "Hero", "parent": "@root", "x": 1.5, "asset": "art/hero.png"},
            {"op": "set_transform", "id": "@hero", "y": -2},
            {"op": "validate"},
        ))
        report = scene_apply.run(self.scene, p, dry_run=False, backup=False)
        self.assertEqual((report["nodes_after"], report["refs"]), (2, {"root": 1, "hero": 2}))
        nodes = scene_apply.SCENE.parse_scene(self.scene)
        self.assertEqual(nodes[2]["parent_id"], "1")
        self.assertEqual(nodes[2]["x"], "3fc00000")
        self.assertEqual(nodes[2]["y"], "c0000000")

    def test_failure_writes_nothing(self) -> None:
        before = self.scene.read_bytes()
        p = self.write_patch(patch(
            {"op": "add_node", "name": "Ok"},
            {"op": "reparent", "id": 99, "parent": 1},
        ))
        with self.assertRaises(scene_apply.PatchError) as ctx:
            scene_apply.run(self.scene, p, dry_run=False, backup=False)
        self.assertIn("op[1]", str(ctx.exception))
        self.assertEqual(self.scene.read_bytes(), before)

    def test_cycle_unknown_field_and_nonfinite_rejected(self) -> None:
        base = {1: {"id": 1, "parent_id": "0"}}
        nodes = {}
        nodes, _ = scene_apply.apply_patch(nodes, patch(
            {"op": "add_node", "name": "A"}, {"op": "add_node", "name": "B", "parent": 1}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, patch({"op": "reparent", "id": 1, "parent": 2}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, patch({"op": "rename", "id": 1, "name": "X", "bogus": 1}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, patch({"op": "set_transform", "id": 1, "x": float("inf")}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, patch({"op": "add_node", "name": "bad|name"}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, patch({"op": "set_asset", "id": 1, "asset": "../evil.png"}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, {"schema": "wrong", "ops": []})
        self.assertEqual(len(base), 1)

    def test_remove_requires_recursive(self) -> None:
        nodes, _ = scene_apply.apply_patch({}, patch(
            {"op": "add_node", "name": "A"}, {"op": "add_node", "name": "B", "parent": 1}))
        with self.assertRaises(scene_apply.PatchError):
            scene_apply.apply_patch(nodes, patch({"op": "remove_node", "id": 1}))
        out, _ = scene_apply.apply_patch(nodes, patch({"op": "remove_node", "id": 1, "recursive": True}))
        self.assertEqual(out, {})

    def test_dry_run_and_backup(self) -> None:
        p = self.write_patch(patch({"op": "add_node", "name": "A"}))
        before = self.scene.read_bytes()
        scene_apply.run(self.scene, p, dry_run=True, backup=False)
        self.assertEqual(self.scene.read_bytes(), before)
        scene_apply.run(self.scene, p, dry_run=False, backup=True)
        self.assertEqual(self.scene.with_name("a.mtscene.bak").read_bytes(), before)

    def test_cli_entry_and_corrupt_scene(self) -> None:
        p = self.write_patch(patch({"op": "add_node", "name": "A"}))
        res = subprocess.run([sys.executable, str(CLI), "scene", "apply", str(self.scene), str(p)],
                             capture_output=True, text=True, timeout=30)
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertTrue(json.loads(res.stdout)["ok"])
        self.scene.write_bytes(self.scene.read_bytes()[:-3] + b"zzz")
        res = subprocess.run([sys.executable, str(CLI), "scene", "apply", str(self.scene), str(p)],
                             capture_output=True, text=True, timeout=30)
        self.assertEqual(res.returncode, 1)
        self.assertFalse(json.loads(res.stdout)["ok"])


class LlmsExportTests(unittest.TestCase):
    def test_manifest_covers_headers_and_is_deterministic(self) -> None:
        a = llms_export.render_manifest(llms_export.build_manifest())
        b = llms_export.render_manifest(llms_export.build_manifest())
        self.assertEqual(a, b)
        data = json.loads(a)
        names = {f["name"] for m in data["modules"] for f in m["functions"]}
        for expected in ("mt_vec2_add", "mt_tilemap_autotile_mask4"):
            self.assertIn(expected, names)
        self.assertEqual(data["version"], (ROOT / "VERSION").read_text().strip())
        self.assertTrue(any("scene apply" in c for c in data["cli"]))
        self.assertIn("# Mathot", llms_export.render_llms(data))

    def test_check_detects_stale_and_missing(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(llms_export.main(["--out", tmp, "--check"]), 1)
            self.assertEqual(llms_export.main(["--out", tmp]), 0)
            self.assertEqual(llms_export.main(["--out", tmp, "--check"]), 0)
            (Path(tmp) / "llms.txt").write_text("old\n", encoding="utf-8")
            self.assertEqual(llms_export.main(["--out", tmp, "--check"]), 1)


if __name__ == "__main__":
    unittest.main()
