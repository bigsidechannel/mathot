"""Hata konumundan düzenlemeye klavyeyle dönüş testini iki boyutta çalıştır."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def run_case(editor: Path, project: Path, mode: str, size: str, reopen: bool) -> None:
    target = project / "project.mtproj" if reopen else project
    flag = "--test-diag-kb-reopen" if reopen else "--test-diag-kb"
    marker = f"diag_kb_{'reopen' if reopen else 'save'}_ok {size}"
    result = subprocess.run(
        [editor, flag, target, mode],
        capture_output=True,
        text=True,
        timeout=45,
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
    )
    output = result.stdout + result.stderr
    if (
        result.returncode != 0
        or result.stdout.splitlines().count(marker) != 1
        or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
    ):
        raise RuntimeError(f"{flag} {mode} ({result.returncode})\n{output}")


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit("Kullanım: python3 scripts/studyo-tani-klavye.py build-gpu/mathot-editor")
    editor = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory() as root:
        for mode, size in (("normal", "1360x824"), ("compact", "960x660")):
            project = Path(root) / mode
            run_case(editor, project, mode, size, False)
            run_case(editor, project, mode, size, True)
            print(f"{size} diag_kb save+reopen OK")
    print(
        "diag_kb_ok modes=2 escape_return=1 collapsed_expand=1 "
        "tab_edit=1 undo_redo=1 rebind=1 zero_diag_reopen=1"
    )


if __name__ == "__main__":
    main()
