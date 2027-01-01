"""Unit tests for the unified tools/mathot_cli.py CLI."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / "tools" / "mathot_cli.py"


def run_cli(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(CLI), *args],
        capture_output=True,
        text=True,
        timeout=30,
    )


def main() -> int:
    res = run_cli("--help")
    assert res.returncode == 0 and "mathot_cli.py check" in res.stdout, res.stdout

    res = run_cli("studio", "--list")
    assert res.returncode == 0, res.stderr
    suites = set(res.stdout.split())
    for expected in ("keyboard", "hub", "script-palette", "map-import", "gizmo", "drawer", "ergonomy", "project", "guard", "sample", "logic-adv"):
        assert expected in suites, f"missing suite {expected}"

    res = run_cli("check", "--help")
    assert res.returncode == 0 and "quality" in res.stdout and "docs" in res.stdout

    res = run_cli("package", "--help")
    assert res.returncode == 0 and "wasm" in res.stdout and "apps" in res.stdout

    bad = run_cli("nonexistent-group")
    assert bad.returncode == 2

    bad_suite = run_cli("studio", "nonexistent-suite")
    assert bad_suite.returncode == 2

    lsp_help = run_cli("lsp", "--help")
    assert lsp_help.returncode == 0, lsp_help.stderr
    assert "--print-editor-config" in lsp_help.stdout and "--check" in lsp_help.stdout

    for editor in ("vscode", "neovim", "zed", "helix"):
        cfg = run_cli("lsp", "--print-editor-config", editor)
        assert cfg.returncode == 0, cfg.stderr
        assert "mathot_cli.py" in cfg.stdout and "lsp" in cfg.stdout, cfg.stdout

    rules_help = run_cli("rules", "--help")
    assert rules_help.returncode == 0, rules_help.stderr
    assert "to-script" in rules_help.stdout and "v3" in rules_help.stdout

    docs_ok = run_cli("check", "docs")
    assert docs_ok.returncode == 0, docs_ok.stdout + docs_ok.stderr

    print("mathot_cli_ok suites=" + str(len(suites)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
