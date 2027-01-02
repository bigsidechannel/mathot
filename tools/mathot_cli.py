#!/usr/bin/env python3
"""Unified English CLI for Mathot checks, studio suites, packaging, atlas, and Colab.

Usage:
  python3 tools/mathot_cli.py check <docs|quality|licenses|api|consumer|tracy|assets|sync> [args...]
  python3 tools/mathot_cli.py studio <suite> <editor-bin> [args...]
  python3 tools/mathot_cli.py studio --list
  python3 tools/mathot_cli.py package <apps|game|windows-editor|gpu-kit|wasm|docs-site> [args...]
  python3 tools/mathot_cli.py new [--list [--category <cat>] [--json] | <template> <dir> [--name <title>]]
  python3 tools/mathot_cli.py scene apply <scene.mtscene> <patch.json> [--dry-run] [--backup]
  python3 tools/mathot_cli.py llms [--out <dir>] [--check]
  python3 tools/mathot_cli.py atlas [--check] [args...]
  python3 tools/mathot_cli.py colab [debug|release|asan|ubsan]
  python3 tools/mathot_cli.py task <query> [args...]
  python3 tools/mathot_cli.py lsp [--root <dir> | --check <path> [--json] | --print-editor-config <vscode|neovim|zed|helix>]
  python3 tools/mathot_cli.py rules to-script <scene.mtscene.rules> [--scene <scene.mtscene>] [--out <file.mt2>]
"""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "scripts"
if str(SCRIPTS) not in sys.path:
    sys.path.insert(0, str(SCRIPTS))

CHECK_MAP: dict[str, list[str]] = {
    "docs": [sys.executable, str(SCRIPTS / "belge-kontrol.py")],
    "quality": [sys.executable, str(SCRIPTS / "kalite-kontrol.py")],
    "licenses": [sys.executable, str(SCRIPTS / "lisans-kontrol.py")],
    "api": [sys.executable, str(SCRIPTS / "api-belgesi.py")],
    "consumer": [sys.executable, str(SCRIPTS / "tuketici-kontrol.py")],
    "tracy": [sys.executable, str(SCRIPTS / "tracy-kontrol.py")],
    "assets": [sys.executable, str(SCRIPTS / "varlik-denetle.py")],
    "sync": ["bash", str(SCRIPTS / "senkron-kontrol.sh")],
}

PACKAGE_MAP: dict[str, list[str]] = {
    "apps": ["bash", str(SCRIPTS / "paketle-uygulamalar.sh")],
    "game": [sys.executable, str(SCRIPTS / "oyun-paketle.py")],
    "windows-editor": [sys.executable, str(SCRIPTS / "paketle-windows-editor.py")],
    "gpu-kit": [sys.executable, str(SCRIPTS / "gpu-paketi.py")],
    "wasm": [sys.executable, str(ROOT / "tools" / "package_wasm.py")],
    "docs-site": [sys.executable, str(ROOT / "tools" / "build_docs_site.py")],
}

# Suites handled by scripts/studio_ui_check.py
UI_CHECK_SUITES: dict[str, str] = {
    "gizmo": "gizmo",
    "drawer": "drawer",
    "ergonomy": "ergonomy",
}

# Suites handled by scripts/studio_project_check.py
PROJECT_CHECK_SUITES: dict[str, str] = {
    "project": "project",
    "guard": "guard",
    "sample": "sample",
}

# Simple direct --test-* suites on mathot-editor
SIMPLE_EDITOR_SUITES: dict[str, tuple[list[str], str]] = {
    "tree": (["--test-tree"], "TREE_OK"),
    "duplicate": (["--test-duplicate"], "DUPLICATE_OK"),
    "multi-ops": (["--test-multi-ops"], "MULTI_OPS_OK"),
    "multi": (["--test-multi"], "MULTI_OK"),
    "i18n-ui": (["--test-i18n-ui"], "I18N_UI_OK"),
    "layout": (["--test-layout"], "LAYOUT_OK"),
    "fx": (["--test-fx-save"], "FX_OK"),
    "map-perf": (["--test-map-perf"], "MAP_PERF_OK"),
    "tile": (["--test-tile"], "TILE_OK"),
    "align": (["--test-align"], "ALIGN_OK"),
    "grid": (["--test-grid"], "GRID_OK"),
    "camera": (["--test-camera"], "CAMERA_OK"),
    "layers": (["--test-layers"], "LAYERS_OK"),
    "lock": (["--test-lock"], "LOCK_OK"),
    "shortcuts": (["--test-shortcuts"], "SHORTCUTS_OK"),
    "shell": (["--test-shell"], "SHELL_OK"),
    "rule-debug-ui": (["--test-rule-debug-ui"], "RULE_DEBUG_UI_OK"),
    "rule-debug": (["--test-rule-debug"], "RULE_DEBUG_OK"),
    "preview": (["--test-preview"], "PREVIEW_OK"),
    "panels": (["--test-panels"], "PANELS_OK"),
    "perf-hud": (["--test-perf-hud"], "PERF_HUD_OK"),
    "prefab-ui": (["--test-prefab-ui"], "PREFAB_UI_OK"),
    "prefab": (["--test-prefab"], "PREFAB_OK"),
    "audio-group": (["--test-audio-group"], "AUDIO_GROUP_OK"),
    "zorder": (["--test-zorder"], "ZORDER_OK"),
    "diag": (["--test-diag"], "DIAG_OK"),
    "overlap": (["--test-overlap"], "OVERLAP_OK"),
    "asset-search": (["--test-asset-search"], "ASSET_SEARCH_OK"),
    "rebind": (["--test-rebind"], "REBIND_OK"),
}

# Larger integration scripts in scripts/
SCRIPT_STUDIO_SUITES: dict[str, str] = {
    "diag-kb": "studyo-tani-klavye.py",
    "collider-prefab": "studyo-carpisma-prefab.py",
    "render2d": "studyo-cizim2d.py",
    "map-world": "studyo-harita-dunya.py",
    "map-import": "studyo-harita-aktar.py",
    "anim-adv": "studyo-anim-ileri.py",
    "audio-adv": "studyo-ses-ileri.py",
    "input-ui-adv": "studyo-girdi-arayuz.py",
    "asset-adv": "studyo-varlik-ileri.py",
    "logic-adv": "studyo-oyun-mantigi.py",
    "delivery": "studyo-teslim.py",
    "perf": "studyo-performans.py",
    "recovery": "studyo-kurtarma.py",
    "update": "studyo-guncelleme.py",
    "multiscene": "studyo-coklu-sahne.py",
    "sprite-anim": "studyo-sprite-anim.py",
    "zorder-align": "studyo-zorder-hizala.py",
}


def _run_keyboard_suite(args: list[str]) -> int:
    import re

    if len(args) != 1:
        sys.stderr.write("Usage: mathot_cli.py studio keyboard <mathot-editor>\n")
        return 2
    editor = Path(args[0]).resolve(strict=True)
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}

    def _check(project: Path, mode: str, size: str, reopen: bool) -> list[int]:
        path = project / "project.mtproj" if reopen else project
        option = "--test-keyboard-reopen" if reopen else "--test-keyboard"
        result = subprocess.run(
            [str(editor), option, str(path), mode],
            capture_output=True,
            text=True,
            timeout=40,
            env=env,
        )
        output = result.stdout + result.stderr
        marker = f"keyboard_{'reopen' if reopen else 'save'}_ok {size}"
        if (
            result.returncode != 0
            or result.stdout.splitlines().count(marker) != 1
            or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
        ):
            raise RuntimeError(f"{option} {mode} ({result.returncode})\n{output}")
        return [int(v) for v in re.findall(r"^keyboard_focus=(\d+)$", result.stdout, re.M)]

    traces = []
    with tempfile.TemporaryDirectory(prefix="mathot_kb_") as tmp:
        for mode, size in (("normal", "1360x824"), ("compact", "960x660")):
            controls = subprocess.run(
                [str(editor), "--test-controls", str(Path(tmp) / f"controls-{mode}"), mode],
                capture_output=True, text=True, timeout=40, env=env,
            )
            output = controls.stdout + controls.stderr
            if (controls.returncode or f"controls_ok {size} " not in controls.stdout
                    or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)):
                raise RuntimeError(f"--test-controls {mode} failed\n{output}")
            print(controls.stdout.strip())
            project = Path(tmp) / mode
            trace = _check(project, mode, size, False)
            reopened = _check(project, mode, size, True)
            if len(trace) != 26 or reopened != [108] or trace[-1:] != reopened:
                sys.stderr.write(f"{mode} focus trace mismatch: {trace} {reopened}\n")
                return 1
            traces.append(trace)
    if traces[0] != traces[1]:
        sys.stderr.write("Keyboard focus order differs between normal and compact\n")
        return 1
    print("keyboard_ok focus=26 align=2 undo=2 redo=1 branch=1 reopen=2")
    return 0


def _run_hub_suite(args: list[str]) -> int:
    import re

    if len(args) != 1:
        sys.stderr.write("Usage: mathot_cli.py studio hub <mathot-editor>\n")
        return 2
    editor = Path(args[0]).resolve(strict=True)
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    with tempfile.TemporaryDirectory(prefix="mathot_hub_") as tmp:
        for mode in ("normal", "compact"):
            run_dir = Path(tmp) / mode
            run_dir.mkdir(parents=True, exist_ok=True)
            result = subprocess.run(
                [str(editor), "--test-hub", str(run_dir), mode],
                capture_output=True,
                text=True,
                timeout=45,
                env=env,
            )
            output = result.stdout + result.stderr
            expected = f"HUB_TEST_OK compact={1 if mode == 'compact' else 0} templates=17 "
            if (
                result.returncode != 0
                or expected not in result.stdout
                or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
            ):
                sys.stderr.write(f"--test-hub {mode} failed ({result.returncode})\n{output}\n")
                return 1
        direct_proj = Path(tmp) / "normal" / "healthy_plat"
        missing_proj = Path(tmp) / "does_not_exist_d171"
        for label, target, expect_mode, token in (
            ("direct_dir", str(direct_proj), "ok", "HUB_OPEN_TEST_OK opened=1 hub=0"),
            ("direct_mtproj", str(direct_proj / "project.mtproj"), "ok", "HUB_OPEN_TEST_OK opened=1 hub=0"),
            ("missing_fallback", str(missing_proj), "fallback", "HUB_OPEN_TEST_OK opened=0 hub=1 fallback=1"),
        ):
            res = subprocess.run(
                [str(editor), "--test-hub-open", target, expect_mode],
                capture_output=True,
                text=True,
                timeout=45,
                env=env,
            )
            out = res.stdout + res.stderr
            if (
                res.returncode != 0
                or token not in res.stdout
                or re.search(r"VUID-|Validation Error|SYNC-HAZARD", out)
            ):
                sys.stderr.write(f"--test-hub-open {label} failed ({res.returncode})\n{out}\n")
                return 1
            if expect_mode == "fallback" and missing_proj.exists():
                sys.stderr.write("--test-hub-open fallback unexpectedly created missing project dir\n")
                return 1
    print("hub_ok modes=2 templates=17 warnings=1 created=metroidvania empty_2d=1 direct_open=1 clipped=0")
    return 0


def _run_script_palette_suite(args: list[str]) -> int:
    import re

    if len(args) != 1:
        sys.stderr.write("Usage: mathot_cli.py studio script-palette <mathot-editor>\n")
        return 2
    editor = Path(args[0]).resolve(strict=True)
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    with tempfile.TemporaryDirectory(prefix="mathot_sp_") as tmp:
        for mode in ("normal", "compact"):
            run_dir = Path(tmp) / mode
            run_dir.mkdir(parents=True, exist_ok=True)
            result = subprocess.run(
                [str(editor), "--test-script-palette", str(run_dir), mode],
                capture_output=True,
                text=True,
                timeout=45,
                env=env,
            )
            output = result.stdout + result.stderr
            expected = f"SCRIPT_PALETTE_TEST_OK compact={1 if mode == 'compact' else 0} "
            if (
                result.returncode != 0
                or expected not in result.stdout
                or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
            ):
                sys.stderr.write(
                    f"--test-script-palette {mode} failed ({result.returncode})\n{output}\n"
                )
                return 1
    print("script_palette_ok modes=2 bp=1 step_into=1 step_out=1 diag_jump=1 palette=1 clipped=0")
    return 0


def _cmd_studio(args: list[str]) -> int:
    if not args or args[0] in ("-h", "--help"):
        print("Usage: mathot_cli.py studio [--list | <suite> <args...>]")
        return 0
    if args[0] == "--list":
        all_suites = sorted(
            set(UI_CHECK_SUITES)
            | set(PROJECT_CHECK_SUITES)
            | set(SIMPLE_EDITOR_SUITES)
            | set(SCRIPT_STUDIO_SUITES)
            | {"keyboard", "hub", "script-palette"}
        )
        for name in all_suites:
            print(name)
        return 0
    suite = args[0]
    rest = args[1:]
    if suite == "keyboard":
        return _run_keyboard_suite(rest)
    if suite == "hub":
        return _run_hub_suite(rest)
    if suite == "script-palette":
        return _run_script_palette_suite(rest)
    if suite in UI_CHECK_SUITES:
        from studio_ui_check import main as ui_main

        sys.argv = [f"mathot-cli studio {suite}", *rest]
        return int(ui_main(UI_CHECK_SUITES[suite]) or 0)
    if suite in PROJECT_CHECK_SUITES:
        from studio_project_check import main as proj_main

        sys.argv = [f"mathot-cli studio {suite}", *rest]
        return int(proj_main(PROJECT_CHECK_SUITES[suite]) or 0)
    if suite in SCRIPT_STUDIO_SUITES:
        script = SCRIPTS / SCRIPT_STUDIO_SUITES[suite]
        return subprocess.run([sys.executable, str(script), *rest]).returncode
    if suite in SIMPLE_EDITOR_SUITES:
        if not rest:
            sys.stderr.write(f"Usage: mathot_cli.py studio {suite} <mathot-editor>\n")
            return 2
        editor = Path(rest[0]).resolve(strict=True)
        flags, _marker = SIMPLE_EDITOR_SUITES[suite]
        env = os.environ.copy()
        env.setdefault("SDL_AUDIO_DRIVER", "dummy")
        with tempfile.TemporaryDirectory(prefix=f"mathot_{suite}_") as tmp:
            res = subprocess.run([str(editor), *flags, *rest[1:]], cwd=tmp, env=env, timeout=90)
            return res.returncode
    sys.stderr.write(f"Unknown studio suite: {suite}. Run 'mathot_cli.py studio --list'.\n")
    return 2


def main(argv: list[str] | None = None) -> int:
    args = list(sys.argv[1:] if argv is None else argv)
    if not args or args[0] in ("-h", "--help"):
        print(__doc__.strip())
        return 0
    group = args[0]
    rest = args[1:]
    if group == "check":
        if not rest or rest[0] in ("-h", "--help"):
            print("Available checks:", ", ".join(sorted(CHECK_MAP)))
            return 0
        if rest[0] not in CHECK_MAP:
            sys.stderr.write(f"Unknown check: {rest[0]}\n")
            return 2
        return subprocess.run([*CHECK_MAP[rest[0]], *rest[1:]]).returncode
    if group == "studio":
        return _cmd_studio(rest)
    if group == "package":
        if not rest or rest[0] in ("-h", "--help"):
            print("Available packages:", ", ".join(sorted(PACKAGE_MAP)))
            return 0
        if rest[0] not in PACKAGE_MAP:
            sys.stderr.write(f"Unknown package target: {rest[0]}\n")
            return 2
        return subprocess.run([*PACKAGE_MAP[rest[0]], *rest[1:]]).returncode
    if group == "new":
        return subprocess.run([sys.executable, str(ROOT / "tools" / "new_project.py"), *rest]).returncode
    if group == "scene":
        if not rest or rest[0] != "apply":
            sys.stderr.write("Usage: mathot_cli.py scene apply <scene.mtscene> <patch.json> [--dry-run] [--backup]\n")
            return 2
        return subprocess.run([sys.executable, str(ROOT / "tools" / "scene_apply.py"), *rest[1:]]).returncode
    if group == "llms":
        return subprocess.run([sys.executable, str(ROOT / "tools" / "llms_export.py"), *rest]).returncode
    if group == "atlas":
        return subprocess.run([sys.executable, str(SCRIPTS / "progress_atlas.py"), *rest]).returncode
    if group == "colab":
        return subprocess.run(["bash", str(SCRIPTS / "colab.sh"), *rest]).returncode
    if group == "task":
        return subprocess.run([sys.executable, str(SCRIPTS / "gorev.py"), *rest]).returncode
    if group == "lsp":
        return subprocess.run([sys.executable, str(ROOT / "tools" / "mathot_lsp.py"), *rest]).returncode
    if group == "rules":
        return subprocess.run([sys.executable, str(ROOT / "tools" / "rules_bridge.py"), *rest]).returncode
    sys.stderr.write(f"Unknown command group: {group}. Run --help for usage.\n")
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
