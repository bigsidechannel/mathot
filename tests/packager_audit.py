"""D7.6: oyun-paketle.py ve varlik-denetle.py paketleme, eksik varlık ve bozuk girdi regresyon testi."""
import hashlib
import json
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import zipfile

REPO = Path(__file__).resolve().parents[1]
AUDITOR = REPO / "scripts" / "varlik-denetle.py"
PACKAGER = REPO / "scripts" / "oyun-paketle.py"
VERSION = (REPO / "VERSION").read_text(encoding="utf-8").strip()


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def write_checksummed(path: Path, tag: str, body: str) -> None:
    data = body.encode("utf-8")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(f"{tag}\nchecksum={fnv1a_64(data)}\n".encode("utf-8") + data)


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    return {
        p.relative_to(root).as_posix(): p.read_bytes()
        for p in sorted(root.rglob("*"))
        if p.is_file()
    }


def node_line(node_id: int, name: str, asset: str) -> str:
    return f"{node_id}|0|00000000|00000000|00000000|3f800000|3f800000|1|{name}|{asset}\n"


def rule_line(payload: str) -> str:
    return f"rule|1|2|1|2|1.000000|0|{payload}\n"


def rule_line_effect(effect: int, payload: str) -> str:
    return f"rule|1|{effect}|1|2|1.000000|0|{payload}\n"


def run_expect_fail(cmd: list[str], label: str) -> str:
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=20)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined:
        raise AssertionError(f"{label} reddedilmedi (rc={res.returncode}):\n{combined}")
    return combined


def build_base_project(proj: Path) -> None:
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    (proj / "assets" / "hero.png").write_bytes(b"hero-bytes")
    (proj / "assets" / "hero_copy.png").write_bytes(b"hero-bytes")
    (proj / "assets" / "hit.wav").write_bytes(b"wav-bytes")
    (proj / "assets" / "unused.png").write_bytes(b"unused-bytes")
    (proj / "assets" / "Coin.png").write_bytes(b"coin-upper")
    (proj / "assets" / "coin.png").write_bytes(b"coin-lower")
    write_checksummed(
        proj / "project.mtproj",
        "mathot-project-v1",
        f"name=TestGame\nengine={VERSION}\nmain_scene=scenes/main.mtscene\n",
    )
    write_checksummed(
        proj / "scenes" / "main.mtscene",
        "mathot-scene-v1",
        node_line(1, "Hero", "assets/hero.png"),
    )
    write_checksummed(
        proj / "scenes" / "main.mtscene.rules",
        "mathot-rules-v1",
        rule_line("assets/HIT.WAV"),
    )
    write_checksummed(
        proj / "scenes" / "level2.mtscene",
        "mathot-scene-v1",
        node_line(1, "Hero2", "assets/HERO.png")
        + node_line(2, "Enemy", "assets/missing_enemy.png"),
    )


def check_auditor(root: Path) -> Path:
    proj = root / "audit_proj"
    build_base_project(proj)

    r1 = subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--json"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rep1 = json.loads(r1.stdout)
    if (
        rep1["used"] != {"assets/hero.png": ["scenes/main.mtscene"]}
        or rep1["missing"] != {"assets/missing_enemy.png": ["scenes/level2.mtscene"]}
        or rep1["duplicates"] != [["assets/hero.png", "assets/hero_copy.png"]]
        or rep1["unused"] != ["assets/Coin.png", "assets/coin.png", "assets/hero_copy.png", "assets/unused.png"]
        or len(rep1["case_conflicts"]) != 3
        or not (proj / "assets" / "unused.png").is_file()
    ):
        raise AssertionError(f"Beklenen ilk denetim raporu eşleşmedi:\n{r1.stdout}")

    kinds = [c["kind"] for c in rep1["case_conflicts"]]
    if kinds.count("disk_collision") != 1 or kinds.count("ref_case_mismatch") != 2:
        raise AssertionError(f"Beklenen harf çakışmaları eşleşmedi: {rep1['case_conflicts']}")

    chk_fail = subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, timeout=20,
    )
    if chk_fail.returncode == 0:
        raise AssertionError("--check eksik/çakışmalı projede 0 döndürdü")

    before_bad_remap = snapshot(proj)
    for bad in (
        "no_eq",
        "=assets/coin.png",
        "assets/missing_enemy.png=",
        "assets/missing_enemy.png=../outside.png",
        "assets/missing_enemy.png=assets/nope.png",
    ):
        run_expect_fail(
            [sys.executable, str(AUDITOR), str(proj), "--repair", "--remap", bad],
            f"invalid remap {bad}",
        )
        if snapshot(proj) != before_bad_remap:
            raise AssertionError(f"Geçersiz --remap projeyi değiştirdi: {bad}")

    (proj / "assets" / "Coin.png").unlink()
    r2 = subprocess.run(
        [
            sys.executable, str(AUDITOR), str(proj),
            "--repair", "--remap", "assets/missing_enemy.png=assets/coin.png", "--json",
        ],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rep2 = json.loads(r2.stdout)
    if rep2["missing"] or rep2["case_conflicts"]:
        raise AssertionError(f"Onarım sonrası hata kaldı:\n{r2.stdout}")

    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )

    # Bozuk girdi ve yol güvenliği kontrolleri (ayrı kopyalar, sıfır bayt değişimi)
    dummy_file = root / "not_a_dir.txt"
    dummy_file.write_text("file", encoding="utf-8")
    run_expect_fail([sys.executable, str(AUDITOR), str(root / "missing_dir")], "missing dir")
    run_expect_fail([sys.executable, str(AUDITOR), str(dummy_file)], "file instead of dir")

    corrupt_cases = [
        ("missing_mtproj", lambda d: (d / "project.mtproj").unlink()),
        ("bad_proj_header", lambda d: (d / "project.mtproj").write_text("bozuk\n", encoding="utf-8")),
        ("bad_proj_checksum", lambda d: (d / "project.mtproj").write_bytes(
            (d / "project.mtproj").read_bytes().replace(b"TestGame", b"Tampered")
        )),
        ("missing_main_scene_key", lambda d: write_checksummed(
            d / "project.mtproj", "mathot-project-v1", f"name=TestGame\nengine={VERSION}\n"
        )),
        ("traversal_main_scene", lambda d: write_checksummed(
            d / "project.mtproj", "mathot-project-v1",
            f"name=TestGame\nengine={VERSION}\nmain_scene=../x.mtscene\n",
        )),
        ("missing_main_scene_file", lambda d: (d / "scenes" / "main.mtscene").unlink()),
        ("scene_bad_utf8", lambda d: (d / "scenes" / "main.mtscene").write_bytes(b"\xff\xfe")),
        ("scene_bad_header", lambda d: (d / "scenes" / "main.mtscene").write_text("wrong\n", encoding="utf-8")),
        ("scene_bad_checksum", lambda d: (d / "scenes" / "main.mtscene").write_bytes(
            (d / "scenes" / "main.mtscene").read_bytes().replace(b"Hero", b"Zero")
        )),
        ("scene_short_line", lambda d: write_checksummed(
            d / "scenes" / "main.mtscene", "mathot-scene-v1", "1|0|bad\n"
        )),
        ("scene_traversal_asset", lambda d: write_checksummed(
            d / "scenes" / "main.mtscene", "mathot-scene-v1",
            node_line(1, "Bad", "assets/../x.png"),
        )),
        ("rules_bad_utf8", lambda d: (d / "scenes" / "main.mtscene.rules").write_bytes(b"\xff\xfe")),
        ("rules_bad_checksum", lambda d: (d / "scenes" / "main.mtscene.rules").write_bytes(
            (d / "scenes" / "main.mtscene.rules").read_bytes().replace(b"1.000000", b"2.000000")
        )),
        ("rules_bad_prefix", lambda d: write_checksummed(
            d / "scenes" / "main.mtscene.rules", "mathot-rules-v1", "oops|1|2|1|2|1|0|x\n"
        )),
        ("rules_traversal_asset", lambda d: write_checksummed(
            d / "scenes" / "main.mtscene.rules", "mathot-rules-v1",
            rule_line("assets/../x.wav"),
        )),
    ]
    for label, mutate in corrupt_cases:
        copy = root / f"audit_bad_{label}"
        shutil.copytree(proj, copy)
        mutate(copy)
        before = snapshot(copy)
        run_expect_fail([sys.executable, str(AUDITOR), str(copy), "--repair"], f"audit {label}")
        if snapshot(copy) != before:
            raise AssertionError(f"Bozuk girdi denetiminde dosya değişti: {label}")

    return proj


def check_packager(root: Path, valid_proj: Path) -> None:
    tools_dir = root / "tools"
    tools_dir.mkdir()
    lin_player = tools_dir / "mathot-player"
    lin_player.write_text("#!/usr/bin/env sh\nexit 0\n", encoding="utf-8")
    lin_player.chmod(0o755)
    noexec_player = tools_dir / "mathot-player-noexec"
    noexec_player.write_text("#!/usr/bin/env sh\nexit 0\n", encoding="utf-8")
    noexec_player.chmod(0o644)
    win_player = tools_dir / "mathot-player.exe"
    win_player.write_bytes(b"MZ-stub")
    sdl_dll = tools_dir / "SDL3.dll"
    sdl_dll.write_bytes(b"SDL3-stub")
    editor_data = tools_dir / "editor-data"
    editor_data.mkdir()
    (editor_data / "font.ttf").write_bytes(b"font-stub")

    (valid_proj / "scenes" / "main.mtscene.selection").write_text("1\n", encoding="utf-8")
    (valid_proj / "scenes" / "main.mtscene.autosave").write_bytes(
        (valid_proj / "scenes" / "main.mtscene").read_bytes()
    )
    (valid_proj / "assets" / "keep.mtscene.selection").write_bytes(b"asset-keep")
    (valid_proj / "dist").mkdir()
    (valid_proj / "dist/old.tar.gz").write_bytes(b"old")
    (valid_proj / "game.so.hot.1").write_bytes(b"temporary")
    (valid_proj / "game.dll.hot.2").write_bytes(b"temporary")
    excluded = ("project/scenes/main.mtscene.selection", "project/scenes/main.mtscene.autosave",
                "project/dist/old.tar.gz", "project/game.so.hot.1", "project/game.dll.hot.2")
    dist = root / "dist"
    name = "deneme-oyun"

    # Linux paketi
    res_lin = subprocess.run(
        [
            sys.executable, str(PACKAGER), "--target", "linux",
            "--project", str(valid_proj), "--player", str(lin_player),
            "--editor-data", str(editor_data), "--out", str(dist), "--name", name,
        ],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if "PAKET_OK" not in res_lin.stdout:
        raise AssertionError(res_lin.stdout + res_lin.stderr)
    lin_pkg = f"{name}-{VERSION}-linux-x86_64"
    lin_tar = dist / f"{lin_pkg}.tar.gz"
    lin_sha = (dist / f"{lin_pkg}.tar.gz.sha256").read_text(encoding="utf-8").split()[0]
    if hashlib.sha256(lin_tar.read_bytes()).hexdigest() != lin_sha:
        raise AssertionError("Linux paketi SHA-256 uyuşmuyor")
    with tarfile.open(lin_tar, "r:gz") as tf:
        members = {m.name: m for m in tf.getmembers()}
    for rel in (
        "oyna.sh", "mathot-player", "VERSION.txt", "LICENSES/third_party.md",
        "LICENSES/licenses/tomlc17.txt",
        "LICENSES/licenses/stb_image.txt", "LICENSES/licenses/stb_truetype.txt", "LICENSES/licenses/miniaudio.txt",
        "editor-data/font.ttf", "project/project.mtproj", "project/scenes/main.mtscene",
        "project/scenes/level2.mtscene", "project/assets/keep.mtscene.selection",
    ):
        if f"{lin_pkg}/{rel}" not in members:
            raise AssertionError(f"Linux paketinde eksik öğe: {rel}")
    for forbidden_lic in ("LICENSES/licenses/Tracy.txt", "LICENSES/licenses/SDL3.txt"):
        if f"{lin_pkg}/{forbidden_lic}" in members:
            raise AssertionError(f"Linux paketinde beklenmeyen lisans: {forbidden_lic}")
    if not (members[f"{lin_pkg}/oyna.sh"].mode & stat.S_IXUSR):
        raise AssertionError("Linux paketinde oyna.sh çalıştırılabilir değil")
    for forbidden in excluded:
        if f"{lin_pkg}/{forbidden}" in members:
            raise AssertionError(f"Linux paketine editör durumu sızdı: {forbidden}")

    # Windows paketi
    res_win = subprocess.run(
        [
            sys.executable, str(PACKAGER), "--target", "windows",
            "--project", str(valid_proj), "--player", str(win_player),
            "--editor-data", str(editor_data), "--sdl-dll", str(sdl_dll),
            "--out", str(dist), "--name", name,
        ],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if "PAKET_OK" not in res_win.stdout:
        raise AssertionError(res_win.stdout + res_win.stderr)
    win_pkg = f"{name}-{VERSION}-windows-x86_64"
    win_zip = dist / f"{win_pkg}.zip"
    win_sha = (dist / f"{win_pkg}.zip.sha256").read_text(encoding="utf-8").split()[0]
    if hashlib.sha256(win_zip.read_bytes()).hexdigest() != win_sha:
        raise AssertionError("Windows paketi SHA-256 uyuşmuyor")
    with zipfile.ZipFile(win_zip, "r") as zf:
        wnames = set(zf.namelist())
    for rel in (
        "oyna.bat", "mathot-player.exe", "SDL3.dll", "VERSION.txt", "LICENSES/third_party.md",
        "LICENSES/licenses/tomlc17.txt",
        "LICENSES/licenses/stb_image.txt", "LICENSES/licenses/stb_truetype.txt", "LICENSES/licenses/miniaudio.txt",
        "LICENSES/licenses/SDL3.txt",
        "editor-data/font.ttf", "project/project.mtproj", "project/scenes/main.mtscene",
        "project/scenes/level2.mtscene", "project/assets/keep.mtscene.selection",
    ):
        if f"{win_pkg}/{rel}" not in wnames:
            raise AssertionError(f"Windows paketinde eksik öğe: {rel}")
    if f"{win_pkg}/LICENSES/licenses/Tracy.txt" in wnames:
        raise AssertionError("Windows paketinde Tracy.txt olmamalı")
    for forbidden in excluded:
        if f"{win_pkg}/{forbidden}" in wnames:
            raise AssertionError(f"Windows paketine editör durumu sızdı: {forbidden}")

    if not (valid_proj / "scenes" / "main.mtscene.selection").is_file():
        raise AssertionError("Kaynak .selection dosyası silindi")
    if not (valid_proj / "scenes" / "main.mtscene.autosave").is_file():
        raise AssertionError("Kaynak .autosave dosyası silindi")

    dist_before = snapshot(dist)
    cmd = [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(valid_proj),
           "--player", str(lin_player), "--editor-data", str(editor_data), "--name", name, "--out"]
    for out in (valid_proj, valid_proj / "assets/tmp", editor_data / "out"):
        run_expect_fail([*cmd, str(out)], "recursive output")
    nested = valid_proj / "dist"
    for _ in range(2):
        subprocess.run([*cmd, str(nested)], capture_output=True, check=True, timeout=20)
    with tarfile.open(nested / lin_tar.name, "r:gz") as tf:
        if any(m.name.startswith(f"{lin_pkg}/project/dist") for m in tf):
            raise AssertionError("Eski çıktılar veya geçici dosyalar paketlendi.")
    for link in (valid_proj / "assets/outside", editor_data / "outside"):
        link.symlink_to(tools_dir)
        run_expect_fail([*cmd, str(dist)], "linked directory")
        link.unlink()
    sha_target = nested / (lin_tar.name + ".sha256")
    sha_target.unlink()
    sha_target.mkdir()
    before = snapshot(nested)
    run_expect_fail([*cmd, str(nested)], "sha target is directory")
    if snapshot(nested) != before or snapshot(dist) != dist_before:
        raise AssertionError("Geçersiz bir çıktı eski paketi değiştirdi.")

    def make_bad_copy(label: str, mutate) -> Path:
        copy = root / f"pkg_bad_{label}"
        shutil.copytree(valid_proj, copy)
        mutate(copy)
        return copy

    missing_proj_dir = root / "pkg_missing_dir"
    bad_mtproj = make_bad_copy("no_mtproj", lambda d: (d / "project.mtproj").unlink())
    bad_proj_sum = make_bad_copy("bad_proj_sum", lambda d: (d / "project.mtproj").write_bytes(
        (d / "project.mtproj").read_bytes().replace(b"TestGame", b"Corrupt!")
    ))
    bad_main_missing = make_bad_copy("no_main_scene", lambda d: (d / "scenes" / "main.mtscene").unlink())
    bad_scene_sum = make_bad_copy("bad_scene_sum", lambda d: (d / "scenes" / "main.mtscene").write_bytes(
        (d / "scenes" / "main.mtscene").read_bytes().replace(b"Hero", b"Fake")
    ))
    bad_rules_sum = make_bad_copy("bad_rules_sum", lambda d: (d / "scenes" / "main.mtscene.rules").write_bytes(
        (d / "scenes" / "main.mtscene.rules").read_bytes().replace(b"1.000000", b"9.000000")
    ))
    bad_scene_asset = make_bad_copy("missing_scene_asset", lambda d: write_checksummed(
        d / "scenes" / "main.mtscene", "mathot-scene-v1", node_line(1, "Ghost", "assets/ghost.png")
    ))
    bad_rules_asset = make_bad_copy("missing_rules_asset", lambda d: write_checksummed(
        d / "scenes" / "main.mtscene.rules", "mathot-rules-v1", rule_line("assets/ghost.wav")
    ))
    bad_case_asset = make_bad_copy("case_asset", lambda d: write_checksummed(
        d / "scenes" / "main.mtscene", "mathot-scene-v1", node_line(1, "Hero", "assets/HERO.png")
    ))

    bad_calls = [
        ("missing_proj", ["--target", "linux", "--project", str(missing_proj_dir), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("no_mtproj", ["--target", "linux", "--project", str(bad_mtproj), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("bad_proj_sum", ["--target", "linux", "--project", str(bad_proj_sum), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("no_main_scene", ["--target", "linux", "--project", str(bad_main_missing), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("bad_scene_sum", ["--target", "linux", "--project", str(bad_scene_sum), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("bad_rules_sum", ["--target", "linux", "--project", str(bad_rules_sum), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("missing_scene_asset", ["--target", "linux", "--project", str(bad_scene_asset), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("missing_rules_asset", ["--target", "linux", "--project", str(bad_rules_asset), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("case_asset", ["--target", "linux", "--project", str(bad_case_asset), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("missing_player", ["--target", "linux", "--project", str(valid_proj), "--player", str(tools_dir / "nope"), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("dir_player", ["--target", "linux", "--project", str(valid_proj), "--player", str(editor_data), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("noexec_player", ["--target", "linux", "--project", str(valid_proj), "--player", str(noexec_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", name]),
        ("missing_editor_data", ["--target", "linux", "--project", str(valid_proj), "--player", str(lin_player), "--editor-data", str(tools_dir / "no_data"), "--out", str(dist), "--name", name]),
        ("file_editor_data", ["--target", "linux", "--project", str(valid_proj), "--player", str(lin_player), "--editor-data", str(lin_player), "--out", str(dist), "--name", name]),
        ("missing_sdl_dll", ["--target", "windows", "--project", str(valid_proj), "--player", str(win_player), "--editor-data", str(editor_data), "--sdl-dll", str(tools_dir / "missing.dll"), "--out", str(dist), "--name", name]),
        ("empty_name", ["--target", "linux", "--project", str(valid_proj), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", ""]),
        ("traversal_name", ["--target", "linux", "--project", str(valid_proj), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", "../evil"]),
        ("slash_name", ["--target", "linux", "--project", str(valid_proj), "--player", str(lin_player), "--editor-data", str(editor_data), "--out", str(dist), "--name", "a/b"]),
    ]
    for label, cli in bad_calls:
        run_expect_fail([sys.executable, str(PACKAGER), *cli], f"package {label}")
        if snapshot(dist) != dist_before:
            raise AssertionError(f"Başarısız paketleme önceki çıktıyı bozdu: {label}")
    if any(p.name.startswith(".") for p in dist.iterdir()):
        raise AssertionError(f"Geçici dizin temizlenmedi: {list(dist.iterdir())}")


def build_v2_project(proj: Path) -> None:
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    (proj / "assets" / "hero.png").write_bytes(b"hero-bytes")
    (proj / "assets" / "coin.png").write_bytes(b"coin-bytes")
    (proj / "assets" / "hit.wav").write_bytes(b"wav-bytes")
    (proj / "assets" / "hit2.wav").write_bytes(b"wav2-bytes")
    (proj / "scripts").mkdir(parents=True, exist_ok=True)
    (proj / "scripts" / "main.mt2").write_text(
        "fn on_hit(dmg: int, crit: bool, score: int) -> int {\n"
        "  return dmg + score;\n"
        "}\n",
        encoding="utf-8",
    )
    write_checksummed(
        proj / "project.mtproj",
        "mathot-project-v1",
        f"name=TestGame\nengine={VERSION}\nmain_scene=scenes/main.mtscene\n",
    )
    write_checksummed(
        proj / "scenes" / "main.mtscene",
        "mathot-scene-v1",
        node_line(1, "Hero", "assets/hero.png") + node_line(2, "Coin", "assets/coin.png"),
    )
    write_checksummed(
        proj / "scenes" / "main.mtscene.rules",
        "mathot-rules-v2",
        rule_line_effect(2, "assets/hit.wav")
        + rule_line_effect(8, "scripts/main.mt2#on_hit(10, true, $score)"),
    )


def check_rules_v2(root: Path) -> None:
    proj = root / "rules_v2_proj"
    build_v2_project(proj)

    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )

    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--repair",
         "--remap", "assets/hit.wav=assets/hit2.wav"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rules_bytes = (proj / "scenes" / "main.mtscene.rules").read_bytes()
    if not rules_bytes.startswith(b"mathot-rules-v2\nchecksum="):
        raise AssertionError("--repair mathot-rules-v2 başlığını korumadı")
    if b"assets/hit2.wav" not in rules_bytes:
        raise AssertionError("--repair kural varlık yolunu güncellemedi")
    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )

    tools_dir = root / "v2_tools"
    tools_dir.mkdir()
    lin_player = tools_dir / "mathot-player"
    lin_player.write_text("#!/usr/bin/env sh\nexit 0\n", encoding="utf-8")
    lin_player.chmod(0o755)
    win_player = tools_dir / "mathot-player.exe"
    win_player.write_bytes(b"MZ-stub")
    sdl_dll = tools_dir / "SDL3.dll"
    sdl_dll.write_bytes(b"SDL3-stub")
    editor_data = tools_dir / "editor-data"
    editor_data.mkdir()
    (editor_data / "font.ttf").write_bytes(b"font-stub")
    dist = root / "v2_dist"
    name = "kural-oyun"

    for target, extra in (
        ("linux", ["--player", str(lin_player)]),
        ("windows", ["--player", str(win_player), "--sdl-dll", str(sdl_dll)]),
    ):
        res = subprocess.run(
            [sys.executable, str(PACKAGER), "--target", target, "--project", str(proj),
             *extra, "--editor-data", str(editor_data), "--out", str(dist), "--name", name],
            capture_output=True, text=True, timeout=20,
        )
        if res.returncode != 0 or "PAKET_OK" not in res.stdout:
            raise AssertionError(
                f"mathot-rules-v2 {target} paketi başarısız:\n{res.stdout}{res.stderr}"
            )

    def make_bad(label: str, tag: str, body: str) -> Path:
        copy = root / f"v2_bad_{label}"
        shutil.copytree(proj, copy)
        write_checksummed(copy / "scenes" / "main.mtscene.rules", tag, body)
        return copy

    bad_cases = [
        ("missing_script", "mathot-rules-v2",
         rule_line_effect(8, "scripts/ghost.mt2#on_hit(1, true, 2)"), False),
        ("traversal_script", "mathot-rules-v2",
         rule_line_effect(8, "../evil.mt2#f()"), True),
        ("malformed_call", "mathot-rules-v2",
         rule_line_effect(8, "scripts/main.mt2#bad("), True),
        ("v1_effect8", "mathot-rules-v1",
         rule_line_effect(8, "scripts/main.mt2#on_hit(10, true, $score)"), True),
    ]
    for label, tag, body, audit_rejects in bad_cases:
        copy = make_bad(label, tag, body)
        before = snapshot(copy)
        if audit_rejects:
            run_expect_fail([sys.executable, str(AUDITOR), str(copy), "--repair"],
                            f"audit v2 {label}")
            if snapshot(copy) != before:
                raise AssertionError(
                    f"Bozuk v2 kuralı denetimde dosya değiştirdi: {label}")
        run_expect_fail(
            [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(copy),
             "--player", str(lin_player), "--editor-data", str(editor_data),
             "--out", str(dist), "--name", name],
            f"package v2 {label}",
        )
        if snapshot(copy) != before:
            raise AssertionError(f"Bozuk v2 kuralı paketlemede dosya değiştirdi: {label}")


def rule_line_v3(trigger: int, effect: int, cond: str, payload: str) -> str:
    return f"rule|{trigger}|{effect}|1|2|0.0000|0|{cond}|{payload}\n"


def check_rules_v3(root: Path) -> None:
    proj = root / "rules_v3_proj"
    build_v2_project(proj)
    write_checksummed(
        proj / "scenes" / "main.mtscene.rules",
        "mathot-rules-v3",
        rule_line_v3(1, 1, "var:alive:bool==true", "assets/hit.wav")
        + rule_line_v3(3, 3, "var:keys#2:int>=1", "")
        + rule_line_v3(1, 8, "var:phase:str==ready",
                       "scripts/main.mt2#on_hit(10, true, $score)"),
    )

    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--repair",
         "--remap", "assets/hit.wav=assets/hit2.wav"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rules_bytes = (proj / "scenes" / "main.mtscene.rules").read_bytes()
    if not rules_bytes.startswith(b"mathot-rules-v3\nchecksum="):
        raise AssertionError("--repair mathot-rules-v3 başlığını korumadı")
    if b"|var:alive:bool==true|assets/hit2.wav\n" not in rules_bytes:
        raise AssertionError("--repair v3 koşul ve varlık yolunu korumadı")
    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )

    tools_dir = root / "v3_tools"
    tools_dir.mkdir()
    lin_player = tools_dir / "mathot-player"
    lin_player.write_text("#!/usr/bin/env sh\nexit 0\n", encoding="utf-8")
    lin_player.chmod(0o755)
    win_player = tools_dir / "mathot-player.exe"
    win_player.write_bytes(b"MZ-stub")
    sdl_dll = tools_dir / "SDL3.dll"
    sdl_dll.write_bytes(b"SDL3-stub")
    editor_data = tools_dir / "editor-data"
    editor_data.mkdir()
    (editor_data / "font.ttf").write_bytes(b"font-stub")
    dist = root / "v3_dist"
    name = "kural-v3"

    for target, extra in (
        ("linux", ["--player", str(lin_player)]),
        ("windows", ["--player", str(win_player), "--sdl-dll", str(sdl_dll)]),
    ):
        res = subprocess.run(
            [sys.executable, str(PACKAGER), "--target", target, "--project", str(proj),
             *extra, "--editor-data", str(editor_data), "--out", str(dist), "--name", name],
            capture_output=True, text=True, timeout=20,
        )
        if res.returncode != 0 or "PAKET_OK" not in res.stdout:
            raise AssertionError(
                f"mathot-rules-v3 {target} paketi başarısız:\n{res.stdout}{res.stderr}"
            )

    def make_bad(label: str, body: str) -> Path:
        copy = root / f"v3_bad_{label}"
        shutil.copytree(proj, copy)
        write_checksummed(copy / "scenes" / "main.mtscene.rules",
                          "mathot-rules-v3", body)
        return copy

    bad_cases = [
        ("v3_8cols", "rule|1|3|1|2|0.0000|0|\n", True),
        ("bad_cond", rule_line_v3(1, 3, "var:alive:bool<true", ""), True),
        ("var_changed_always", rule_line_v3(3, 3, "always", ""), True),
        ("double_cond", rule_line_v3(1, 6, "var:keys:int>=1", "keys>=1:restart"), True),
        ("bad_set_var", rule_line_v3(1, 5, "always", "bad_expr"), True),
        ("missing_script", rule_line_v3(1, 8, "always", "scripts/ghost.mt2#on_hit(1, true, 2)"), False),
        ("trav_asset", rule_line_v3(1, 1, "always", "../evil.wav"), True),
    ]
    for label, body, audit_rejects in bad_cases:
        copy = make_bad(label, body)
        before = snapshot(copy)
        if audit_rejects:
            run_expect_fail([sys.executable, str(AUDITOR), str(copy), "--repair"],
                            f"audit v3 {label}")
            if snapshot(copy) != before:
                raise AssertionError(f"Bozuk v3 kuralı denetimde dosya değiştirdi: {label}")
        run_expect_fail(
            [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(copy),
             "--player", str(lin_player), "--editor-data", str(editor_data),
             "--out", str(dist), "--name", name],
            f"package v3 {label}",
        )
        if snapshot(copy) != before:
            raise AssertionError(f"Bozuk v3 kuralı paketlemede dosya değiştirdi: {label}")


def check_legacy_ui_and_rules_d157(root: Path) -> None:
    proj = root / "legacy_d157_proj"
    (proj / "assets").mkdir(parents=True)
    (proj / "scenes").mkdir(parents=True)
    (proj / "assets" / "hero.png").write_bytes(b"hero-png")
    (proj / "assets" / "icon.png").write_bytes(b"icon-png")
    write_checksummed(
        proj / "project.mtproj",
        "mathot-project-v1",
        "name=LegacyD157\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n",
    )
    write_checksummed(
        proj / "scenes" / "main.mtscene",
        "mathot-scene-v1",
        node_line(1, "Hero", "assets/hero.png"),
    )
    # Valid legacy v1 rules (SET_VAR + IF_VAR_SCENE) and v1 .ui (bind:score + image).
    write_checksummed(
        proj / "scenes" / "main.mtscene.rules",
        "mathot-rules-v1",
        "rule|1|5|1|2|0.0000|0|keys+=1\n"
        "rule|1|6|1|2|0.0000|0|keys>=1:restart\n",
    )
    (proj / "scenes" / "main.mtscene.ui").write_text(
        "mathot-ui-v1\ncount=2\nlocale=en\ntext_scale=1.00\n"
        "widget=1|0|1|0|10.00|10.00|120.00|24.00|0.00|100.00|"
        "141A26|E6EDF7|1|0|ScoreLbl|bind:score|Score 0\n"
        "widget=2|0|4|0|10.00|40.00|24.00|24.00|0.00|100.00|"
        "141A26|E6EDF7|1|0|Icon||assets/icon.png\n",
        encoding="utf-8",
    )

    before_valid = snapshot(proj)
    res_aud = subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check", "--json"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rep = json.loads(res_aud.stdout)
    if rep["missing"] or "assets/icon.png" not in rep["used"]:
        raise AssertionError(f"Eski v1 UI varlığı denetimde görülmedi: {rep}")
    if snapshot(proj) != before_valid:
        raise AssertionError("Geçerli eski proje denetiminde dosya değişti")

    tools_dir = root / "d157_tools"
    tools_dir.mkdir()
    lin_player = tools_dir / "mathot-player"
    lin_player.write_text("#!/usr/bin/env sh\nexit 0\n", encoding="utf-8")
    lin_player.chmod(0o755)
    editor_data = tools_dir / "editor-data"
    editor_data.mkdir()
    (editor_data / "font.ttf").write_bytes(b"font-stub")
    dist = root / "d157_dist"
    res_pkg = subprocess.run(
        [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(proj),
         "--player", str(lin_player), "--editor-data", str(editor_data),
         "--out", str(dist), "--name", "legacy-d157"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if "PAKET_OK" not in res_pkg.stdout or snapshot(proj) != before_valid:
        raise AssertionError("Eski v1 proje paketlemesinde hata veya dosya değişimi")

    bad_mutators = [
        ("v1_bad_set_var", lambda d: write_checksummed(
            d / "scenes" / "main.mtscene.rules", "mathot-rules-v1",
            "rule|1|5|1|2|0.0000|0|bad_expr\n",
        )),
        ("v1_bad_if_scene", lambda d: write_checksummed(
            d / "scenes" / "main.mtscene.rules", "mathot-rules-v1",
            "rule|1|6|1|2|0.0000|0|keys>=1:../evil.mtscene\n",
        )),
        ("ui_v1_with_bind", lambda d: (d / "scenes" / "main.mtscene.ui").write_text(
            "mathot-ui-v1\ncount=1\n"
            "widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A||B\n"
            "bind=1|text|1|score|0|Score {value}\n",
            encoding="utf-8",
        )),
        ("ui_v1_bad_legacy_bind", lambda d: (d / "scenes" / "main.mtscene.ui").write_text(
            "mathot-ui-v1\ncount=1\n"
            "widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A|bind:123bad|B\n",
            encoding="utf-8",
        )),
        ("ui_v2_orphan_bind", lambda d: (d / "scenes" / "main.mtscene.ui").write_text(
            "mathot-ui-v2\ncount=1\n"
            "widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A||B\n"
            "bind=99|text|1|score|0|Score {value}\n",
            encoding="utf-8",
        )),
        ("ui_dup_id", lambda d: (d / "scenes" / "main.mtscene.ui").write_text(
            "mathot-ui-v1\ncount=2\n"
            "widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A||B\n"
            "widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|C||D\n",
            encoding="utf-8",
        )),
        ("ui_v9_hdr", lambda d: (d / "scenes" / "main.mtscene.ui").write_text(
            "mathot-ui-v9\ncount=0\n", encoding="utf-8",
        )),
    ]
    for label, mutate in bad_mutators:
        copy = root / f"d157_bad_{label}"
        shutil.copytree(proj, copy)
        mutate(copy)
        before = snapshot(copy)
        run_expect_fail([sys.executable, str(AUDITOR), str(copy), "--repair"],
                        f"audit d157 {label}")
        if snapshot(copy) != before:
            raise AssertionError(f"Bozuk D15.7 girdisi denetimde dosya değiştirdi: {label}")
        run_expect_fail(
            [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(copy),
             "--player", str(lin_player), "--editor-data", str(editor_data),
             "--out", str(dist), "--name", "legacy-d157"],
            f"package d157 {label}",
        )
        if snapshot(copy) != before:
            raise AssertionError(f"Bozuk D15.7 girdisi paketlemede dosya değiştirdi: {label}")


def check_asset_import_meta_d161(root: Path) -> None:
    proj = root / "asset_meta_d161_proj"
    (proj / "assets").mkdir(parents=True)
    (proj / "scenes").mkdir(parents=True)
    (proj / "assets" / "hero.png").write_bytes(b"hero-png-d161")
    (proj / "assets" / "tile.png").write_bytes(b"tile-png-d161")
    (proj / "assets" / "sfx.wav").write_bytes(b"sfx-wav-d161")
    write_checksummed(
        proj / "project.mtproj",
        "mathot-project-v1",
        f"name=AssetMetaD161\nengine={VERSION}\nmain_scene=scenes/main.mtscene\n",
    )
    write_checksummed(
        proj / "scenes" / "main.mtscene",
        "mathot-scene-v1",
        node_line(1, "Hero", "assets/hero.png")
        + node_line(2, "Tile", "assets/tile.png"),
    )
    (proj / "project.meta").write_text(
        "mathot-assets-v1\n"
        "next=1004\n"
        "asset=1001|0|111|1000|assets/hero.png\n"
        "asset=1002|0|222|1000|assets/tile.png\n"
        "asset=1003|1|333|1000|assets/sfx.wav\n"
        "import=1001|smooth_2d|srgb|straight|on\n"
        "import=1002|pixel_art|linear|premultiplied|off\n",
        encoding="utf-8",
    )

    tools_dir = root / "d161_tools"
    tools_dir.mkdir()
    lin_player = tools_dir / "mathot-player"
    lin_player.write_text("#!/usr/bin/env sh\nexit 0\n", encoding="utf-8")
    lin_player.chmod(0o755)
    editor_data = tools_dir / "editor-data"
    editor_data.mkdir()
    (editor_data / "font.ttf").write_bytes(b"font-stub")
    dist = root / "d161_dist"

    before_valid = snapshot(proj)
    subprocess.run(
        [sys.executable, str(AUDITOR), str(proj), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    res_pkg = subprocess.run(
        [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(proj),
         "--player", str(lin_player), "--editor-data", str(editor_data),
         "--out", str(dist), "--name", "asset-meta-d161"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if "PAKET_OK" not in res_pkg.stdout or snapshot(proj) != before_valid:
        raise AssertionError("D16.1 geçerli project.meta paketlemesi başarısız veya proje değişti")

    # Legacy project.meta without import= lines must also pass untouched.
    legacy_copy = root / "asset_meta_d161_legacy"
    shutil.copytree(proj, legacy_copy)
    (legacy_copy / "project.meta").write_text(
        "mathot-assets-v1\n"
        "next=1003\n"
        "asset=1001|0|111|1000|assets/hero.png\n"
        "asset=1002|0|222|1000|assets/tile.png\n",
        encoding="utf-8",
    )
    before_legacy = snapshot(legacy_copy)
    subprocess.run(
        [sys.executable, str(AUDITOR), str(legacy_copy), "--check"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    subprocess.run(
        [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(legacy_copy),
         "--player", str(lin_player), "--editor-data", str(editor_data),
         "--out", str(dist), "--name", "asset-meta-d161-legacy"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if snapshot(legacy_copy) != before_legacy:
        raise AssertionError("D16.1 eski project.meta doğrulamada değişti")

    dist_before = snapshot(dist)
    bad_metas = [
        ("bad_header", b"mathot-assets-v2\nnext=1001\n"),
        ("nul_byte", b"mathot-assets-v1\n\x00next=1001\n"),
        ("bad_profile",
         b"mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/hero.png\n"
         b"import=1001|bogus|srgb|straight|on\n"),
        ("bad_color",
         b"mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/hero.png\n"
         b"import=1001|smooth_2d|rec2020|straight|on\n"),
        ("bad_alpha",
         b"mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/hero.png\n"
         b"import=1001|smooth_2d|srgb|opaque|on\n"),
        ("bad_mips",
         b"mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/hero.png\n"
         b"import=1001|smooth_2d|srgb|straight|maybe\n"),
        ("orphan_import",
         b"mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/hero.png\n"
         b"import=9999|smooth_2d|srgb|straight|on\n"),
        ("dup_import",
         b"mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/hero.png\n"
         b"import=1001|smooth_2d|srgb|straight|on\n"
         b"import=1001|pixel_art|srgb|straight|off\n"),
        ("audio_import",
         b"mathot-assets-v1\nnext=1004\nasset=1003|1|1|1|assets/sfx.wav\n"
         b"import=1003|smooth_2d|srgb|straight|on\n"),
    ]
    for label, raw_meta in bad_metas:
        copy = root / f"d161_bad_{label}"
        shutil.copytree(proj, copy)
        (copy / "project.meta").write_bytes(raw_meta)
        before = snapshot(copy)
        run_expect_fail(
            [sys.executable, str(AUDITOR), str(copy), "--repair"],
            f"audit d161 {label}",
        )
        if snapshot(copy) != before:
            raise AssertionError(f"Bozuk D16.1 project.meta denetimde dosya değiştirdi: {label}")
        run_expect_fail(
            [sys.executable, str(PACKAGER), "--target", "linux", "--project", str(copy),
             "--player", str(lin_player), "--editor-data", str(editor_data),
             "--out", str(dist), "--name", "asset-meta-d161"],
            f"package d161 {label}",
        )
        if snapshot(copy) != before or snapshot(dist) != dist_before:
            raise AssertionError(f"Bozuk D16.1 project.meta paketlemede dosya değiştirdi: {label}")


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="mathot_pkg_audit_") as tmp:
        root = Path(tmp)
        valid_proj = check_auditor(root)
        check_packager(root, valid_proj)
        check_rules_v2(root)
        check_rules_v3(root)
        check_legacy_ui_and_rules_d157(root)
        check_asset_import_meta_d161(root)
    print("PACKAGER_AUDIT_OK auditor=1 packager=1 preserved_outputs=1 rules_v2=1 rules_v3=1 legacy_d157=1 asset_meta_d161=1")


if __name__ == "__main__":
    main()
