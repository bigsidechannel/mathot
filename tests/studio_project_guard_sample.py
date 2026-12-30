"""GPU istemeyen proje, koruma ve kodsuz örnek araçları regresyonu."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from unittest import mock

sys.dont_write_bytecode = True

from studio_persist_rules_repro import (
    ROOT,
    build_elf_wrapper,
    load_module,
    make_elf32_file,
    make_synthetic_repo,
    populate_editor_dir,
)

TOOLS = {"project": "proje", "guard": "koruma", "sample": "ornek"}


def checked(path: Path, tag: str, body: str) -> None:
    value = 14695981039346656037
    for byte in body.encode("utf-8"):
        value = ((value ^ byte) * 1099511628211) % (1 << 64)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(f"{tag}\nchecksum={value:016x}\n{body}", encoding="utf-8")


def write_project_tree(
    project: Path,
    name: str,
    scene_body: str,
    *,
    corrupt_scene: bool = False,
) -> None:
    checked(
        project / "project.mtproj",
        "mathot-project-v1",
        f"name={name}\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n",
    )
    scene_path = project / "scenes/main.mtscene"
    checked(scene_path, "mathot-scene-v1", scene_body)
    if corrupt_scene:
        scene_path.write_bytes(scene_path.read_bytes() + b"extra\n")


def driver(flag: str, *args: str) -> None:
    fault = os.getenv("PROJ_FAULT", "")
    if flag == "--test-project-flow":
        dir1_s, dir2_s, bad_proj_s, red_s, wav_s = args
        dir1, dir2 = Path(dir1_s), Path(dir2_s)
        bad_proj = Path(bad_proj_s)
        write_project_tree(dir1, "İlk Proje", "node asset=assets/red.png\n")
        (dir1 / "assets").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(red_s, dir1 / "assets/red.png")
        if fault == "checksum":
            scene = dir1 / "scenes/main.mtscene"
            scene.write_bytes(scene.read_bytes() + b"extra\n")
        if fault == "asset_leak":
            shutil.copyfile(wav_s, dir1 / "assets/tone.wav")
        if fault == "asset_copy":
            (dir1 / "assets/red.png").write_bytes(b"bad")
        if fault == "bad_proj_mutate":
            bad_proj.write_text("changed\n", encoding="utf-8")
        write_project_tree(dir2, "İkinci Proje", "node name=İkinci\n")
        (dir2 / "assets").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(wav_s, dir2 / "assets/tone.wav")
        line = "project_flow_ok p1=İlk Proje asset=assets/red.png"
        print(line)
        if fault == "duplicate":
            print(line)
        return

    if flag == "--test-project-reopen":
        mtproj_path = Path(args[0])
        proj_dir = mtproj_path.parent
        if fault == "reopen_mutate":
            (proj_dir / "assets/red.png").write_bytes(b"mutated")
        reported = proj_dir.parent / "Yanlış" if fault == "reopen_dir" else proj_dir
        print(f"project_reopen_ok name=İlk Proje dir={reported}")
        return

    if flag in ("--test-guard", "--test-guard-compact"):
        proj_a, proj_b = Path(args[0]), Path(args[1])
        write_project_tree(proj_b, "Proje B", "node\n")
        b_scene = proj_b / "scenes/main.mtscene"
        b_tiles = "bad-tiles-v1\n" if fault == "tiles_hdr" else "mathot-tiles-v1\ncell 136 1 2 1\n"
        b_scene.with_suffix(".mtscene.tiles").write_text(b_tiles, encoding="utf-8")
        b_anim = (
            "mathot-anim-v1\nmode=1\ncount=2\nframe 0 100000000\n"
            if fault == "anim_bad"
            else "mathot-anim-v1\nmode=1\ncount=2\nframe 1 150000000\nframe 0 100000000\n"
        )
        b_scene.with_suffix(".mtscene.anim").write_text(b_anim, encoding="utf-8")
        b_fx = (
            "mathot-fx-v1\nlife_ms=600\nvolume=2.500\nhud_h=1\nhud_v=1\n"
            if fault == "fx_bad"
            else "mathot-fx-v1\nlife_ms=600\nvolume=0.700\nhud_h=1\nhud_v=1\n"
        )
        b_scene.with_suffix(".mtscene.fx").write_text(b_fx, encoding="utf-8")

        write_project_tree(proj_a, "Proje A", "node1\nnode2\n")
        a_scene = proj_a / "scenes/main.mtscene"
        a_scene.with_suffix(".mtscene.tiles").write_text(
            "mathot-tiles-v1\ncell 136 0 0 1\n", encoding="utf-8"
        )
        rules_path = a_scene.with_suffix(".mtscene.rules")
        checked(rules_path, "mathot-rules-v1", "rule 1\nrule 2\n")
        if fault == "rules_checksum":
            rules_path.write_bytes(rules_path.read_bytes() + b"extra\n")
        a_scene.with_suffix(".mtscene.anim").write_text(
            "mathot-anim-v1\nmode=0\ncount=1\nframe 0 100000000\n", encoding="utf-8"
        )
        a_scene.with_suffix(".mtscene.fx").write_text(
            "mathot-fx-v1\nlife_ms=600\nvolume=0.800\nhud_h=0\nhud_v=0\n", encoding="utf-8"
        )
        if fault == "tmp_leftover":
            (proj_a / "scenes/leftover.tmp").write_bytes(b"tmp")
        print("guard_bundle_ok atomic=5")
        print("guard_ok rules=protected")
        if fault == "duplicate":
            print("guard_ok rules=protected")
        return

    if flag == "--test-guard-reopen":
        mtproj_path = Path(args[0])
        proj_dir = mtproj_path.parent
        if proj_dir.name == "Proje A":
            if fault == "reopen_mutate":
                (proj_dir / "scenes/main.mtscene.fx").write_text(
                    "mathot-fx-v1\nlife_ms=500\nvolume=0.800\nhud_h=0\nhud_v=0\n",
                    encoding="utf-8",
                )
            print("guard_bundle_reopen_ok nodes=2 col=1 rules=2 frames=1 life=600 play=ok")
        else:
            print("guard_settings_ok frames=2 life=600 volume=0.700")
            print("guard_tiles_ok bg=1 fg=1 col=1")
        return

    if flag in ("--test-nocode-build", "--test-nocode-build-compact"):
        proj_s, red_s, green_s, wav_s = args
        proj = Path(proj_s)
        compact = flag.endswith("-compact")
        scene_body = "node Oyuncu\nnode Hedef\n"
        if compact and fault == "compact_diff":
            scene_body = "node Oyuncu\nnode Farkli\n"
        write_project_tree(
            proj,
            "Kodsuz Örnek",
            scene_body,
            corrupt_scene=(compact and fault == "scene_checksum"),
        )
        scene = proj / "scenes/main.mtscene"
        checked(scene.with_suffix(".mtscene.rules"), "mathot-rules-v1", "rules\n")
        tiles_text = (
            "bad-tiles-v1\n" if fault == "tiles_hdr" else "mathot-tiles-v1\ncell 137 0 0 1\n"
        )
        scene.with_suffix(".mtscene.tiles").write_text(tiles_text, encoding="utf-8")
        (proj / "assets").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(red_s, proj / "assets/red.png")
        shutil.copyfile(green_s, proj / "assets/green.png")
        shutil.copyfile(wav_s, proj / "assets/tone.wav")
        if fault == "asset_copy":
            (proj / "assets/green.png").write_bytes(b"corrupt")
        mtime_ns = 2000 if compact else 1000
        green_hash = 222 if (compact and fault == "compact_meta_diff") else 111
        (proj / "project.meta").write_text(
            "mathot-assets-v1\n"
            "next=1004\n"
            f"asset=1001|0|{green_hash}|{mtime_ns}|assets/green.png\n"
            f"asset=1002|0|333|{mtime_ns}|assets/red.png\n"
            f"asset=1003|1|444|{mtime_ns}|assets/tone.wav\n",
            encoding="utf-8",
        )
        line = "nocode_build max_x=0.500 final_x=-1.500 audio=1 score=10 restarts=1"
        print(line)
        if fault == "duplicate":
            print(line)
        return

    if flag == "--test-nocode-play":
        mtproj_path = Path(args[0])
        if fault == "reopen_mutate":
            (mtproj_path.parent / "assets/red.png").write_bytes(b"mutated")
        if fault == "play_mismatch":
            print("nocode_play max_x=0.500 final_x=-1.500 audio=2 score=20 restarts=1")
        else:
            print("nocode_play max_x=0.500 final_x=-1.500 audio=1 score=10 restarts=1")
        return

    sys.exit(f"Beklenmeyen bayrak: {flag}")


def regression(root: Path) -> None:
    repo = make_synthetic_repo(root)
    img_dir = repo / "tests/fixtures/images"
    img_dir.mkdir(parents=True, exist_ok=True)
    red = img_dir / "red.png"
    green = img_dir / "green.png"
    shutil.copyfile(ROOT / "tests/fixtures/images/red.png", red)
    shutil.copyfile(ROOT / "tests/fixtures/images/green.png", green)
    wav = repo / "tests/fixtures/audio/tone.wav"
    editor = populate_editor_dir(
        root / "bin",
        build_elf_wrapper(root / "wrapper", Path(__file__).resolve()),
    )
    link = root / "link"
    link.symlink_to(editor)
    fifo = root / "fifo"
    os.mkfifo(fifo)
    bad = make_elf32_file(root / "bad")
    report = root / "summary.json"
    missing_parent_report = root / "nested/deep/report.json"

    def snapshot() -> dict[Path, bytes]:
        return {report: report.read_bytes()} if report.is_file() else {}

    def call(script: Path, *options: object, binary: object = editor, fault: str = "", fail: bool = False) -> None:
        before = snapshot()
        result = subprocess.run(
            [sys.executable, "-B", str(script), str(binary), "--repo-root", str(repo), *map(str, options)],
            env={**os.environ, "PROJ_FAULT": fault},
            capture_output=True,
            text=True,
            timeout=15,
        )
        if result.returncode != int(fail) or (fail and not result.stderr.startswith("Hata:")):
            raise AssertionError((script.name, options, fault, result.returncode, result.stdout, result.stderr))
        if fail and before != snapshot():
            raise AssertionError(f"Başarısız çalıştırma önceki JSON çıktısını değiştirdi: {script.name} {fault}")

    faults_by_mode = {
        "project": ("checksum", "asset_leak", "asset_copy", "reopen_mutate", "reopen_dir", "bad_proj_mutate", "duplicate"),
        "guard": ("rules_checksum", "tiles_hdr", "anim_bad", "fx_bad", "tmp_leftover", "reopen_mutate", "duplicate"),
        "sample": ("scene_checksum", "tiles_hdr", "asset_copy", "play_mismatch", "reopen_mutate", "compact_diff", "compact_meta_diff", "duplicate"),
    }

    for mode, name in TOOLS.items():
        script = ROOT / f"scripts/studyo-{name}.py"
        call(script)
        call(script, "--json-out", report)
        data = json.loads(report.read_text(encoding="utf-8"))
        assert data["tool"] == mode and data["version"] == "1.43.0"
        if mode == "project":
            assert data["moved_parity"] is True
            assert len(data["projects"]["first"]["project_fnv1a"]) == 16
            assert len(data["projects"]["second"]["scene_fnv1a"]) == 16
        elif mode == "guard":
            assert set(data["modes"]) == {"1360x824", "960x660"}
            assert len(data["modes"]["1360x824"]["project_a"]["rules_fnv1a"]) == 16
        else:
            assert data["cross_size_parity"] is True
            assert set(data["modes"]) == {"1360x824", "960x660"}
            assert data["modes"]["1360x824"]["score"] == 10

        report.write_bytes(b"previous")
        for fault in faults_by_mode[mode]:
            call(script, "--json-out", report, fault=fault, fail=True)
        for bad_bin in (link, fifo, bad, "/dev/null", root / "missing-editor"):
            call(script, binary=bad_bin, fail=True)
        for target in (
            fifo,
            link,
            editor,
            repo / "docs/o.json",
            repo / "missing/../docs/o.json",
            editor.parent / "out.json",
            "/dev/null",
        ):
            call(script, "--json-out", target, fail=True)
        call(script, "--unknown", fail=True)

    # Bozuk fikstür reddi
    for asset in (red, wav):
        old = asset.read_bytes()
        asset.write_bytes(b"corrupt")
        call(ROOT / "tools/mathot_cli.py", "studio", "project", "--json-out", report, fail=True)
        asset.write_bytes(old)
    for asset in (red, green, wav):
        old = asset.read_bytes()
        asset.write_bytes(b"corrupt")
        call(ROOT / "tools/mathot_cli.py", "studio", "sample", "--json-out", report, fail=True)
        asset.write_bytes(old)

    # Paketlenmiş $studio/fixtures geri dönüşü
    shutil.move(str(repo / "tests/fixtures"), str(editor.parent / "fixtures"))
    call(ROOT / "tools/mathot_cli.py", "studio", "project", "--json-out", report)
    call(ROOT / "tools/mathot_cli.py", "studio", "sample", "--json-out", report)

    # Atomik JSON yazım geri alması (mevcut dosya ve yeni üst dizinler)
    mod = load_module("studio_project_check", ROOT / "scripts/studio_project_check.py")
    original = mod.checks._write_bytes_atomic

    def fail_after_replace(path: Path, data: bytes) -> None:
        original(path, data)
        if b'"new": true' in data or b'"nested": true' in data:
            raise OSError("JSON eşitleme hatası")

    report.write_bytes(b"keep-old")
    with mock.patch.object(mod.checks, "_write_bytes_atomic", fail_after_replace):
        try:
            mod._publish_json(report, {"new": True})
        except OSError:
            assert report.read_bytes() == b"keep-old"
        else:
            raise AssertionError("Mevcut JSON için yazım hatası bekleniyordu")

        try:
            mod._publish_json(missing_parent_report, {"nested": True})
        except OSError:
            assert not missing_parent_report.exists()
            assert not (root / "nested").exists()
        else:
            raise AssertionError("İç içe JSON için yazım hatası bekleniyordu")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        driver(*sys.argv[2:])
    else:
        with tempfile.TemporaryDirectory() as tmp:
            regression(Path(tmp))
