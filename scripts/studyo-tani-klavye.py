"""Tanıdan düzenlemeye klavyeyle dönüşü ve görünür odağı iki boyutta doğrula."""

import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

from studio_png import read_rgb8


def check_focus(shots: Path, size: str, output: str) -> None:
    hits = re.findall(r"^DIAG_FOCUS (\w+) (\d+) (\d+) (\d+) (\d+)$", output, re.M)
    if [h[0] for h in hits] != ["scale", "diagnostics", "empty"]:
        raise RuntimeError(f"{size} odak alanları eksik: {hits}")
    expected = tuple(map(int, size.split("x")))
    for label, *coords in hits:
        x, y, w, h = map(int, coords)
        path = shots / f"{label}-{size}.png"
        # Yuvarlatılmış köşeler dışındaki üst ve alt çerçeve şeritleri.
        width, height, rgb = read_rgb8(
            path.read_bytes(), path, expected_size=expected, region=(x + 7, y - 1, w - 14, h + 2)
        )

        def focus_pixels(row: int) -> int:
            start = row * width * 3
            pixels = rgb[start:start + width * 3]
            return sum(b > 180 and b > g + 35 and b > r + 75
                       for r, g, b in zip(pixels[0::3], pixels[1::3], pixels[2::3]))

        top = max(focus_pixels(0), focus_pixels(1))
        bottom = max(focus_pixels(height - 2), focus_pixels(height - 1))
        if min(top, bottom) < 0.8 * width:
            raise RuntimeError(f"{path} odak çerçevesi görünmüyor: {top}/{width}, {bottom}/{width}")


def run_case(editor: Path, project: Path, mode: str, size: str, shots: Path | None) -> None:
    reopen = shots is None
    target = project / "project.mtproj" if reopen else project
    flag = "--test-diag-kb-reopen" if reopen else "--test-diag-kb"
    marker = f"diag_kb_{'reopen' if reopen else 'save'}_ok {size}"
    result = subprocess.run(
        [editor, flag, target, mode] + ([] if reopen else ["--shots-dir", shots]),
        capture_output=True,
        text=True,
        timeout=60,
        env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
    )
    output = result.stdout + result.stderr
    if (
        result.returncode != 0
        or result.stdout.splitlines().count(marker) != 1
        or re.search(r"VUID-|Validation Error|SYNC-HAZARD|Sanitizer|runtime error:", output)
    ):
        raise RuntimeError(f"{flag} {mode} ({result.returncode})\n{output}")
    if shots is not None:
        check_focus(shots, size, result.stdout)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path)
    parser.add_argument("--shots-dir", type=Path, help="Altı odak görüntüsü için yeni klasör")
    args = parser.parse_args()
    editor = args.editor.resolve(strict=True)
    with tempfile.TemporaryDirectory() as root:
        shots = args.shots_dir or Path(root) / "shots"
        if shots.exists() or shots.is_symlink():
            parser.error("--shots-dir için yeni bir dizin seçin.")
        shots.mkdir(parents=True)
        for mode, size in (("normal", "1360x824"), ("compact", "960x660")):
            project = Path(root) / mode
            run_case(editor, project, mode, size, shots)
            run_case(editor, project, mode, size, None)
            print(f"{size} diag_kb save+reopen OK")
    print(
        "diag_kb_ok modes=2 escape_return=1 collapsed_expand=1 "
        "tab_edit=1 undo_redo=1 rebind=1 zero_diag_reopen=1 "
        "hidden_panels=1 locked=1 wrap=16 isolated_input=1 focus_png=6"
    )


if __name__ == "__main__":
    main()
