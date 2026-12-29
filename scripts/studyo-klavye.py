"""Sahne ağacında klavye odağını ve hizalama geçmişini iki boyutta denetle."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def check(editor: Path, project: Path, mode: str, size: str, reopen: bool) -> list[int]:
    path = project / "project.mtproj" if reopen else project
    option = "--test-keyboard-reopen" if reopen else "--test-keyboard"
    result = subprocess.run(
        [editor, option, path, mode],
        capture_output=True,
        text=True,
        timeout=40,
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
    )
    output = result.stdout + result.stderr
    marker = f"keyboard_{'reopen' if reopen else 'save'}_ok {size}"
    if (
        result.returncode != 0
        or result.stdout.splitlines().count(marker) != 1
        or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
    ):
        raise RuntimeError(f"{option} {mode} ({result.returncode})\n{output}")
    return [int(value) for value in re.findall(r"^keyboard_focus=(\d+)$", result.stdout, re.M)]


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit("Kullanım: python3 scripts/studyo-klavye.py build-gpu/mathot-editor")
    editor = Path(sys.argv[1]).resolve(strict=True)
    traces = []
    with tempfile.TemporaryDirectory() as root:
        for mode, size in (("normal", "1360x824"), ("compact", "960x660")):
            project = Path(root) / mode
            trace = check(editor, project, mode, size, False)
            reopened = check(editor, project, mode, size, True)
            if len(trace) != 26 or reopened != [108] or trace[-1:] != reopened:
                raise RuntimeError(f"{mode} odak kaydı eksik veya hatalı {trace} {reopened}")
            traces.append(trace)
            print(f"{size} odak {trace} yeniden açılış {reopened}")
    if traces[0] != traces[1]:
        raise RuntimeError("İki boyutta odak sırası farklı")
    print("keyboard_ok focus=26 align=2 undo=2 redo=1 branch=1 reopen=2")


if __name__ == "__main__":
    main()
