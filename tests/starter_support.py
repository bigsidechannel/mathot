"""Compile a starter exactly as a consumer would, with no internal headers."""

from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
LIBRARY = "scripts/game_module.dll" if os.name == "nt" else "scripts/game_module.so"


def checked(args, cwd: Path, timeout: int = 45) -> str:
    result = subprocess.run(args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            encoding="utf-8", errors="replace", timeout=timeout)
    if result.returncode:
        raise AssertionError(f"{args} failed ({result.returncode}) in {cwd}\n{result.stdout[-3000:]}")
    return result.stdout


def compiler() -> str:
    names = ("clang", "gcc", "cc") if os.name == "nt" else ("cc", "gcc", "clang")
    for name in (os.environ.get("CC", ""), *names):
        if name and (path := shutil.which(name)):
            return path
    raise AssertionError("These C23 SDK tests require a C compiler (cc, clang or gcc).")


def build_module(folder: Path, mode: str) -> Path:
    """Link the real entry point, test callbacks, and build a standalone module."""
    cc = compiler()
    common = [cc, "-std=c2x", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-Iinclude",
              "src/game_module.c"]
    if os.name == "nt":
        link = ["-shared"]
    elif sys.platform == "darwin":
        link = ["-dynamiclib"]
    else:
        link = ["-shared", "-fPIC"]
    (folder / "scripts").mkdir(exist_ok=True)
    checked([*common, *link, "-o", LIBRARY], folder)
    binary = folder / ("starter.exe" if os.name == "nt" else "starter")
    checked([*common, str(ROOT / "tests/starter_host.c"), "-o", str(binary)], folder)
    if "STARTER_ABI_OK" not in checked([str(binary), mode], folder):
        raise AssertionError("Starter did not pass its host contract")
    binary.unlink()
    return folder / LIBRARY
