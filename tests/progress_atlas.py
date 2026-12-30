"""Progress Atlas: güncellik, bozuk katalog reddi ve çıktı koruma testi."""
import csv
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

REPO = Path(__file__).resolve().parents[1]
SCRIPT = REPO / "scripts" / "progress_atlas.py"


def load(path):
    spec = importlib.util.spec_from_file_location("progress_atlas", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def expect_error(func, *args):
    try:
        func(*args)
    except ValueError:
        return
    raise AssertionError(f"Reddedilmedi: {args[0] if args else func}")


def run(script, *args):
    return subprocess.run([sys.executable, "-B", str(script), *args],
                          capture_output=True, text=True, timeout=20)


def main():
    atlas = load(SCRIPT)
    result = run(SCRIPT, "--check")
    assert result.returncode == 0, result.stderr + result.stdout

    base = REPO / "docs" / "atlas"
    ET.fromstring((base / "progress.svg").read_text(encoding="utf8"))
    html = (base / "index.html").read_text(encoding="utf8")
    assert "@DATA@" not in html and "</script>" in html

    queue = (REPO / "docs" / "DALGA_KUYRUGU.md").read_text(encoding="utf8")
    packs = atlas.packages(queue)
    with (base / "kriterler.tsv").open(encoding="utf8") as f:
        rows = list(csv.reader(f, delimiter="\t"))[1:]
    groups = atlas.catalog(rows, packs)
    total, done, _, _ = atlas.stats(groups, atlas.date.fromisoformat(
        (base / "tarih.txt").read_text().strip()))
    assert total == len(rows) and 0 < done < total

    def mutate(index, column, value):
        copy = [list(r) for r in rows]
        copy[index][column] = value
        return copy

    def with_plan(index, state, stamp):
        copy = [list(r) for r in rows]
        copy[index] = [*copy[index][:2], state, stamp, "plan", copy[index][5]]
        return copy

    human = next(i for i, r in enumerate(rows) if r[4] == "#96")
    finished = next(i for i, r in enumerate(rows) if r[2] == "done")
    bad = [
        [r if i != human else [*r[:2], "done", "2026-12-29", *r[4:]] for i, r in enumerate(rows)],
        with_plan(human, "done", "2026-12-29"),
        with_plan(human, "unknown", "2026-12-29"),
        mutate(finished, 3, "2026-13-40"),
        mutate(finished, 2, "bitti"),
        mutate(finished, 5, " "),
        mutate(finished, 4, "eksik"),
        mutate(finished, 0, rows[finished - 1][0] if finished else rows[1][0]),
        [r for r in rows if not r[0].startswith("13.")],
    ]
    for rows_bad in bad:
        expect_error(atlas.catalog, rows_bad, packs)
    future = [list(r) for r in rows]
    future[finished][3] = "2027-01-05"
    expect_error(atlas.stats, atlas.catalog(future, packs), atlas.date(2026, 12, 29))
    expect_error(atlas.packages, "| D9.1 | `[x]` | Sahte | - | - |")
    expect_error(atlas.packages, "- [x] D9.1 A\n- [ ] D9.1 B")
    expect_error(atlas.packages, "Paket yok")

    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / "scripts").mkdir()
        shutil.copy2(SCRIPT, root / "scripts")
        shutil.copytree(base, root / "docs" / "atlas")
        shutil.copy2(REPO / "docs" / "DALGA_KUYRUGU.md", root / "docs")
        copy = root / "scripts" / "progress_atlas.py"
        svg = root / "docs" / "atlas" / "progress.svg"
        svg.write_text("eski", encoding="utf8")
        result = run(copy, "--check")
        assert result.returncode != 0 and "güncel değil" in result.stderr
        assert svg.read_text(encoding="utf8") == "eski"
        tsv = root / "docs" / "atlas" / "kriterler.tsv"
        tsv.write_text(tsv.read_text(encoding="utf8").replace("\tdone\t", "\tbitti\t", 1),
                       encoding="utf8")
        result = run(copy)
        assert result.returncode != 0
        assert svg.read_text(encoding="utf8") == "eski", "Hatalı katalog çıktıyı değiştirdi"
        shutil.copy2(base / "kriterler.tsv", tsv)
        result = run(copy)
        assert result.returncode == 0, result.stderr
        assert svg.read_bytes() == (base / "progress.svg").read_bytes()
        assert not [p for p in (root / "docs" / "atlas").iterdir() if p.is_dir()]
    print("progress atlas OK")


if __name__ == "__main__":
    main()
