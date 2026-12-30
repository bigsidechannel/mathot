"""Taşınmış editörden çıkan oyunu ve başarısız dışa aktarımda eski paketi doğrula."""

import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

REPO = Path(__file__).resolve().parents[1]
FIXTURES = REPO / "tests/fixtures"


def run(*cmd, failure=""):
    result = subprocess.run(cmd, text=True, capture_output=True, timeout=40,
                            env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"})
    output = result.stdout + result.stderr
    if ((result.returncode != 0) != bool(failure) or failure not in output
            or any(tag in output for tag in ("VUID-", "Validation Error", "SYNC-HAZARD",
                                              "Sanitizer", "runtime error:", "Traceback"))):
        raise AssertionError(f"{cmd} ({result.returncode})\n{output}")
    return result.stdout


def snapshot(root):
    return {item.relative_to(root): hashlib.sha256(item.read_bytes()).digest()
            for item in root.rglob("*") if item.is_file()}


def verify(editor, player, root):
    portable = root / "Bağımsız Editör"
    portable.mkdir()
    binary = Path(shutil.copy2(editor, portable))
    shutil.copy2(player, portable)
    if os.name == "nt":
        shutil.copy2(editor.with_name("SDL3.dll"), portable)
    data = portable / "editor-data"
    shutil.copytree(editor.with_name("editor-data"), data)
    (root / "LICENSE").write_text("unrelated parent file", encoding="utf-8")
    (root / "third_party").mkdir()
    (root / "third_party/README.md").write_text("unrelated parent file", encoding="utf-8")
    project = root / "örnek"
    package = root / "Oyun Paketi"
    run(binary, "--test-nocode-build", project, FIXTURES / "images/red.png",
        FIXTURES / "images/green.png", FIXTURES / "audio/tone.wav")
    export = (binary, "--test-export-game", project, package)
    audit = (sys.executable, REPO / "scripts/lisans-kontrol.py", "--package", package,
             "--kind", "game", "--json")
    run(*export)
    if (package / "LICENSES/LICENSE").exists():
        raise AssertionError("Kurulumun üst dizininden ilgisiz lisans kopyalandı.")
    report = json.loads(run(*audit))
    if not report["ok"] or report["matched"] < 5:
        raise AssertionError(report)
    # İkinci geçerli dışa aktarımın gerçekten hedefi yenilediğini de denetle.
    (package / "LICENSES/licenses/tomlc17.txt").write_bytes(b"corrupt")
    run(*audit, failure="tomlc17.txt")
    run(*export)
    run(*audit)
    ofl = data / "OFL.txt"
    original = ofl.read_bytes()
    ofl.unlink()
    run(*export)
    run(*audit)
    if (package / "editor-data/OFL.txt").read_bytes() != original:
        raise AssertionError("Eksik font bildirimi geri konulamadı.")
    saved = snapshot(package)
    ofl.write_bytes(b"X" + original[1:])
    run(*export, failure="editor-data/OFL.txt")
    if snapshot(package) != saved or package.with_suffix(".tmp").exists():
        raise AssertionError("Bozuk yazı bildirimi önceki paketi etkiledi.")
    ofl.write_bytes(original)
    if os.name != "nt":
        external = root / "outside"
        external.mkdir()
        (external / "marker").write_bytes(b"keep")
        link = project / "outside"
        link.symlink_to(external)
        run(*export, failure="Existing output preserved")
        link.unlink()
        if snapshot(package) != saved:
            raise AssertionError("Kaynak bağlantısı eski çıktıyı etkiledi.")
        (package / "link").symlink_to(external)
        run(*export)
        if (external / "marker").read_bytes() != b"keep":
            raise AssertionError("Eski paketten bağlantı hedefine geçildi.")
        saved = snapshot(package)
    for suffix in (".tmp", ".bak"):
        conflict = package.with_suffix(suffix)
        conflict.mkdir()
        marker = conflict / "keep"
        marker.write_bytes(b"keep")
        run(*export, failure=".tmp or .bak")
        if marker.read_bytes() != b"keep" or snapshot(package) != saved:
            raise AssertionError(f"Önceki dosya kayboldu: {suffix}")
        marker.unlink()
        conflict.rmdir()
    unrelated = root / "başka çalışma"
    unrelated.mkdir()
    (unrelated / "keep").write_bytes(b"keep")
    run(binary, "--test-export-game", project, unrelated, failure="not a game package")
    if (unrelated / "keep").read_bytes() != b"keep":
        raise AssertionError("İlgisiz bir klasör değiştirildi.")
    shutil.move(package, root / "taşınan oyun")
    moved = root / "taşınan oyun"
    player_out = run(moved / player.name, "--project", moved / "project", "--smoke-frames", "5")
    if "PLAYER_PROJECT_OK" not in player_out:
        raise AssertionError(player_out)
    print(f"EXPORT_NOTICES_OK matched={report['matched']} relocated=1 repaired=1 "
          "corrupt_preserved=1 conflicts=3 player=1")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="mathot-notices-") as tmp:
        verify(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(tmp))
