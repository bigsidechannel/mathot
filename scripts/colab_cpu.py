"""Colab veya yerel Linux üzerinde yayımlanmış tek bir Mathot kaydını sına."""

import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

REPO = "https://github.com/bigsidechannel/mathot.git"


def run(*args, cwd):
    print("+", *args, flush=True)
    with subprocess.Popen(args, cwd=cwd, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, errors="replace",
                          env=dict(os.environ, GIT_TERMINAL_PROMPT="0")) as proc:
        for line in proc.stdout:
            print(line, end="", flush=True)
        if proc.wait():
            raise subprocess.CalledProcessError(proc.returncode, args)


def find_compiler():
    for name in ("clang-18", "clang", "gcc"):
        if path := shutil.which(name):
            return path
    raise RuntimeError("Clang veya GCC gerekli. Colab için docs/COLAB.md dosyasına bak.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("revision")
    parser.add_argument("preset", choices=["debug", "release", "asan", "ubsan"])
    args = parser.parse_args()
    if not re.fullmatch("[0-9a-f]{40}", args.revision):
        parser.error("Git kaydı 40 küçük onaltılık karakter olmalı")
    with tempfile.TemporaryDirectory(prefix="mathot-") as tmp:
        root = Path(tmp)
        src = root / "src"
        run("git", "init", "-q", "src", cwd=root)
        run("git", "fetch", "--depth=1", "--no-tags", REPO, args.revision, cwd=src)
        run("git", "checkout", "--detach", "FETCH_HEAD", cwd=src)
        if subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=src,
                                   text=True).strip() != args.revision:
            raise RuntimeError("Git kaydı eşleşmedi")
        compiler = find_compiler()
        run(compiler, "--version", cwd=src)
        cmake = shutil.which("cmake")
        ninja = shutil.which("ninja")
        if cmake:
            version = json.loads(subprocess.check_output(
                [cmake, "-E", "capabilities"], text=True))["version"]
            if (version["major"], version["minor"]) < (3, 25):
                cmake = None
        if not cmake or not ninja or not Path(cmake).with_name("ctest").is_file():
            tools = root / "tools"
            run(sys.executable, "-m", "pip", "install", "--target", str(tools),
                "--only-binary=:all:", "cmake==3.31.6", "ninja==1.11.1.4", cwd=root)
            cmake = str(tools / "cmake/data/bin/cmake")
            ninja = str(tools / "bin/ninja")
        build = "build-" + args.preset
        run(cmake, "--preset", args.preset, "-DCMAKE_C_COMPILER=" + compiler,
            "-DCMAKE_MAKE_PROGRAM=" + ninja, "-DMATHOT_GRAPHICS=OFF",
            "-DMATHOT_FILES=ON", "-DMATHOT_AUDIO=ON", cwd=src)
        run(cmake, "--build", build, "--parallel", "1", cwd=src)
        run(str(Path(cmake).with_name("ctest")), "--test-dir", build, "-j", "1",
            "--timeout", "120", "--output-on-failure", "--no-tests=error", cwd=src)
    print("MATHOT_CPU_OK", args.revision, args.preset, flush=True)


if __name__ == "__main__":
    main()
