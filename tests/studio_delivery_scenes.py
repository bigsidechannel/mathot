"""D7.17: studyo-teslim.py, studyo-coklu-sahne.py ve studyo-iki-sahne.py regresyon testi."""
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from engine_package_list import write_sdk_fixture  # noqa: E402
TESLIM_PY = ROOT / "scripts/studyo-teslim.py"
COKLU_PY = ROOT / "scripts/studyo-coklu-sahne.py"
IKI_PY = ROOT / "scripts/studyo-iki-sahne.py"
PACK_APPS_SH = ROOT / "scripts/paketle-uygulamalar.sh"
PACK_WIN_ED_PY = ROOT / "scripts/paketle-windows-editor.py"
PACK_GAME_PY = ROOT / "scripts/oyun-paketle.py"
THIRD_PARTY = ROOT / "third_party/README.md"
THIRD_PARTY_LICENSES = ROOT / "third_party/licenses"
LICENSE_FILE = ROOT / "LICENSE"

PROTECTED_DIRS = (
    "src", "include", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
PNG_SIG = b"\x89PNG\r\n\x1a\n"


def fnv1a64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def checksummed(tag: str, body: str) -> bytes:
    raw = body.encode("utf-8")
    return f"{tag}\nchecksum={fnv1a64(raw)}\n".encode("utf-8") + raw


def make_pe_bytes(machine: int = 0x8664, payload: bytes = b"mathot-pe") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", machine, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def make_png_bytes(width: int, height: int, rgba: tuple[int, int, int, int] = (20, 40, 80, 255)) -> bytes:
    def chunk(ctype: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)

    row = b"\x00" + bytes(rgba) * width
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(row * height, 1)) + chunk(b"IEND", b"")


def make_wav_bytes() -> bytes:
    data = b"\x00\x00" * 16
    fmt = struct.pack("<HHIIHH", 1, 1, 22050, 44100, 2, 16)
    riff_body = b"WAVEfmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data
    return b"RIFF" + struct.pack("<I", len(riff_body)) + riff_body


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def run_case(cmd, label, env):
    start = time.monotonic()
    try:
        return subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30, check=False)
    finally:
        if os.environ.get("MATHOT_TEST_TIMINGS") == "1":
            print(f"{time.monotonic() - start:.3f} {label}", flush=True)


def run_expect_ok(cmd: list[str], label: str, env: dict[str, str] | None = None) -> subprocess.CompletedProcess[str]:
    res = run_case(cmd, label, env)
    if res.returncode != 0:
        raise AssertionError(
            f"{label} beklenmeyen hata (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def run_expect_fail(cmd: list[str], label: str, env: dict[str, str] | None = None) -> subprocess.CompletedProcess[str]:
    res = run_case(cmd, label, env)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined or "Traceback" in combined:
        raise AssertionError(
            f"{label} beklenen biçimde reddedilmedi (rc={res.returncode})\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res


def write_fixtures(fix_dir: Path) -> None:
    (fix_dir / "images").mkdir(parents=True, exist_ok=True)
    (fix_dir / "audio").mkdir(parents=True, exist_ok=True)
    (fix_dir / "images/red.png").write_bytes(make_png_bytes(8, 8, (255, 0, 0, 255)))
    (fix_dir / "images/green.png").write_bytes(make_png_bytes(8, 8, (0, 255, 0, 255)))
    (fix_dir / "audio/tone.wav").write_bytes(make_wav_bytes())


def make_synthetic_repo(base: Path) -> Path:
    repo = base / "syn_repo"
    for d in PROTECTED_DIRS:
        (repo / d).mkdir(parents=True, exist_ok=True)
    (repo / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    shutil.copy2(THIRD_PARTY, repo / "third_party/README.md")
    shutil.copytree(THIRD_PARTY_LICENSES, repo / "third_party/licenses", dirs_exist_ok=True)
    if LICENSE_FILE.is_file():
        shutil.copy2(LICENSE_FILE, repo / "LICENSE")
    shutil.copy2(PACK_APPS_SH, repo / "scripts/paketle-uygulamalar.sh")
    (repo / "scripts/paketle-uygulamalar.sh").chmod(0o755)
    shutil.copy2(PACK_WIN_ED_PY, repo / "scripts/paketle-windows-editor.py")
    shutil.copy2(PACK_GAME_PY, repo / "scripts/oyun-paketle.py")
    shutil.copy2(ROOT / "scripts/package_notices.py", repo / "scripts/package_notices.py")
    shutil.copy2(ROOT / "scripts/engine_package_list.py", repo / "scripts/engine_package_list.py")
    (repo / "scripts/studyo-olcek.py").write_text(
        "import os, sys\n"
        "if os.environ.get('FAKE_SCALE_MODE') == 'fail':\n"
        "    sys.stderr.write('scale boom\\n')\n"
        "    raise SystemExit(1)\n"
        "print('scale_ok')\n",
        encoding="utf-8",
    )
    (repo / "assets/editor").mkdir(parents=True, exist_ok=True)
    (repo / "assets/editor/icon.bin").write_bytes(b"ICON")
    write_fixtures(repo / "tests/fixtures")
    return repo


FAKE_DRIVER_SRC = r'''import os
from pathlib import Path
import shutil
import struct
import sys
import zlib

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def fnv1a64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def checksummed(tag: str, body: str) -> bytes:
    raw = body.encode("utf-8")
    return f"{tag}\nchecksum={fnv1a64(raw)}\n".encode("utf-8") + raw


def png_chunk(ctype: bytes, payload: bytes) -> bytes:
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def write_png(path: Path, width: int, height: int, pixels: dict[tuple[int, int], tuple[int, int, int, int]] | None = None, bad_crc: bool = False) -> None:
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        row = bytearray(b"\x10\x10\x18\xff" * width)
        if pixels:
            for (px, py), rgba in pixels.items():
                if py == y and 0 <= px < width:
                    row[px * 4 : px * 4 + 4] = bytes(rgba)
        raw.extend(row)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    data = PNG_SIG + png_chunk(b"IHDR", ihdr) + png_chunk(b"IDAT", zlib.compress(bytes(raw), 1)) + png_chunk(b"IEND", b"")
    if bad_crc:
        buf = bytearray(data)
        buf[-5] ^= 0xFF
        data = bytes(buf)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def write_anim_trace(path: Path) -> None:
    lines = []
    for f in range(24):
        cur = "1" if 12 <= f <= 22 else "0"
        png_rel = "assets/png_b.png" if cur == "1" else "assets/png_a.png"
        atlas_ref = "assets/atlas_hero.atlas.json#pose_b" if cur == "1" else "assets/atlas_hero.atlas.json#pose_a"
        lines.append(f"frame={f} node=1 current={cur} finished=0 asset={png_rel}")
        lines.append(f"frame={f} node=2 current={cur} finished=0 atlas={atlas_ref}")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_nocode_project(proj: Path, mode: str) -> None:
    (proj / "scenes").mkdir(parents=True, exist_ok=True)
    (proj / "assets").mkdir(parents=True, exist_ok=True)
    proj_bytes = checksummed("mathot-project-v1", "name=Demo\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n")
    if mode == "bad_proj_checksum":
        proj_bytes = proj_bytes.replace(b"checksum=", b"checksum=0", 1)[:-1]
    (proj / "project.mtproj").write_bytes(proj_bytes)
    node_body = (
        "1|0|0.0|0.0|0.0|1.0|1.0|1|Hero|assets/red.png\n"
        "2|0|0.5|0.0|0.0|1.0|1.0|1|Goal|assets/green.png\n"
    )
    (proj / "scenes/main.mtscene").write_bytes(checksummed("mathot-scene-v1", node_body))
    (proj / "scenes/main.mtscene.rules").write_bytes(
        checksummed("mathot-rules-v1", "rule|1|timer|1|0.0|1|play_sound|assets/tone.wav\n")
    )
    (proj / "scenes/main.mtscene.selection").write_text("1\n", encoding="utf-8")
    (proj / "assets/red.png").write_bytes(b"RED")
    (proj / "assets/green.png").write_bytes(b"GREEN")
    (proj / "assets/tone.wav").write_bytes(b"WAV")


def main() -> int:
    exe_arg = sys.argv[1]
    args = sys.argv[2:]
    exe_path = Path(exe_arg)
    mode = os.environ.get("FAKE_STUDIO_MODE", "ok")

    if not args:
        return 2

    flag = args[0]

    # --- Player flags ---
    if flag == "--project":
        proj = Path(args[1])
        frames = int(args[args.index("--smoke-frames") + 1])
        if mode == "bad_player_rc":
            sys.stderr.write("player failed\n")
            return 1
        if "--anim-trace" in args:
            ti = args.index("--anim-trace")
            trace_path = Path(args[ti + 1])
            write_anim_trace(trace_path)
            s0, s1, s2 = Path(args[ti + 2]), Path(args[ti + 3]), Path(args[ti + 4])
            # 160x90 -> zoom=10; (0,0)->(80,45), (0.5,0)->(85,45), (0,2.5)->(80,20)
            for sp, hc, bc in [
                (s0, (255, 0, 0, 255), (0, 0, 255, 255)),
                (s1, (0, 255, 0, 255), (255, 255, 0, 255)),
                (s2, (255, 0, 0, 255), (0, 0, 255, 255)),
            ]:
                write_png(sp, 160, 90, {(80, 45): hc, (85, 45): bc, (80, 20): (0, 220, 220, 255)})
            for i in range(1, 25):
                print(f"project_frame={i} x=0.000")
            print("PLAYER_PROJECT_OK nodes=3 rules=3 frames=24 score=10")
            print("PLAYER_AUDIO_STREAM active=1 fires=1")
            print("nocode_player max_x=0.500 final_x=0.000 audio=1 score=10 restarts=0")
            return 0
        if "--test-right" in args or "--test-right-paced" in args:
            slow = not (proj / "fast.flag").exists()
            exp = "max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1" if slow else "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"
            score = 0 if slow else 10
            for i in range(frames):
                tick = i + 1 if frames == 60 else 6 * (i // 4) + (0, 3, 5, 6)[i % 4]
                print(f"project_frame={tick} x=0.000")
            print(f"nocode_player {exp}")
            print(f"PLAYER_PROJECT_OK nodes=2 rules=4 frames={frames} score={score}")
            return 0
        # Multi-scene or two-scene player
        if (proj / "scenes/scene2.mtscene").is_file() and not (proj / "scenes/level2.mtscene").is_file():
            if mode == "bad_player_switch":
                print("PLAYER_PROJECT_OK nodes=2 rules=0 frames=20 score=0")
                return 0
            print(f"PLAYER_PROJECT_OK nodes=2 rules=0 frames={frames} score=0")
            sw_count = 2 if frames == 30 else 1
            print(f"PLAYER_SCENE_SWITCH target=scenes/scene2.mtscene count={sw_count} nodes=2")
            return 0
        print(f"PLAYER_PROJECT_OK nodes=2 rules=4 frames={frames} score=0")
        return 0

    # --- Editor flags ---
    if flag == "--test-nocode-build":
        proj = Path(args[1])
        slow = "--slow" in args
        write_nocode_project(proj, mode)
        if not slow:
            (proj / "fast.flag").write_text("1\n", encoding="utf-8")
        exp = "max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1" if slow else "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"
        for i in range(1, 61):
            print(f"project_frame={i} x=0.000")
        print(f"nocode_build {exp}")
        return 0

    if flag in ("--test-nocode-play", "--test-nocode-paced"):
        slow = "--slow" in args
        count = 60 if flag == "--test-nocode-play" else 40
        exp = "max_x=-1.717 final_x=-2.300 audio=0 score=0 restarts=1" if slow else "max_x=0.500 final_x=-1.700 audio=1 score=10 restarts=1"
        for i in range(count):
            tick = i + 1 if count == 60 else 6 * (i // 4) + (0, 3, 5, 6)[i % 4]
            print(f"project_frame={tick} x=0.000")
        print(f"nocode_play {exp}")
        return 0

    if flag in ("--test-delivery-build", "--test-delivery-build-compact"):
        proj = Path(args[1])
        shot = Path(args[7])
        compact = 1 if flag == "--test-delivery-build-compact" else 0
        w, h = (960, 660) if compact else (1360, 824)
        (proj / "scenes").mkdir(parents=True, exist_ok=True)
        (proj / "assets").mkdir(parents=True, exist_ok=True)
        (proj / "project.mtproj").write_bytes(checksummed("mathot-project-v1", "name=Del\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n"))
        (proj / "scenes/main.mtscene").write_bytes(checksummed("mathot-scene-v1", "1|0|0.0|0.0|0.0|1.0|1.0|1|Hero|assets/prop.png\n"))
        (proj / "scenes/scene2.mtscene").write_bytes(checksummed("mathot-scene-v1", "1|0|0.0|0.0|0.0|1.0|1.0|1|S2|assets/prop.png\n"))
        (proj / "scenes/main.mtscene.anim").write_text(
            "mathot-anim-v2\nclip|1|png|assets/png_a.png\nclip|2|atlas|assets/atlas_hero.atlas.json|pose_a\n",
            encoding="utf-8",
        )
        (proj / "scenes/main.mtscene.rules").write_text("mathot-rules-v1\n", encoding="utf-8")
        for name in ("prop.png", "png_a.png", "png_b.png", "atlas_sheet.png", "hit.wav"):
            (proj / "assets" / name).write_text("data", encoding="utf-8")
        shutil.copy2(args[5], proj / "assets/atlas_hero.atlas.json")
        if mode == "bad_shot_dims":
            write_png(shot, 100, 100)
        elif mode == "bad_shot_crc":
            write_png(shot, w, h, bad_crc=True)
        else:
            write_png(shot, w, h)
        print(f"DELIVERY_BUILD_OK compact={compact} size={w}x{h} scenes=2 nodes=3 clips=2 rules=3 tab=rules rules_hits_ok=1 clipped=0")
        return 0

    if flag == "--test-delivery-reopen":
        proj_file = Path(args[1])
        out_dir = Path(args[2])
        proj = proj_file.parent
        shutil.copytree(proj, out_dir / "project")
        (out_dir / "editor-data").mkdir(parents=True, exist_ok=True)
        (out_dir / "editor-data/item.dat").write_text("ed", encoding="utf-8")
        (out_dir / "LICENSES").mkdir(parents=True, exist_ok=True)
        (out_dir / "LICENSES/third_party.md").write_text("# 3p\n", encoding="utf-8")
        (out_dir / "VERSION.txt").write_text("app=demo\n", encoding="utf-8")
        sibling_player = exe_path.resolve().parent / "mathot-player"
        shutil.copy2(sibling_player, out_dir / "mathot-player")
        (out_dir / "mathot-player").chmod(0o755)
        launcher = out_dir / "oyna.sh"
        launcher.write_text(
            '#!/usr/bin/env sh\n'
            'DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"\n'
            'exec "$DIR/mathot-player" --project "$DIR/project" "$@"\n',
            encoding="utf-8",
        )
        launcher.chmod(0o755)
        print("DELIVERY_REOPEN_EXPORT_OK scenes=2 nodes=3 clips=2 rules=3 file_export=1 tools_guard=1")
        return 0

    if flag == "--test-delivery-parity":
        trace_path = Path(args[2])
        write_anim_trace(trace_path)
        for i in range(1, 25):
            print(f"project_frame={i} x=0.000")
        if mode == "bad_parity":
            print("DELIVERY_PARITY_EDITOR_OK frames=24 clips=2 audio_fires=0 audio_stream=0 score=0 colors_ok=0")
        else:
            print("DELIVERY_PARITY_EDITOR_OK frames=24 clips=2 audio_fires=1 audio_stream=1 score=10 colors_ok=1")
        return 0

    if flag == "--test-delivery-missing":
        needle = args[2]
        if mode == "bad_missing":
            print("DELIVERY_MISSING_WRONG")
        else:
            print(f"DELIVERY_MISSING_OK needle={needle} found=1")
        return 0

    if flag == "--test-delivery-save-fail":
        if mode == "bad_save_fail":
            print("DELIVERY_SAVE_FAIL_BAD")
        else:
            print("DELIVERY_SAVE_FAIL_OK anim_preserved=1 rules_preserved=1 scene_preserved=1 dirty_kept=1")
        return 0

    if flag == "--test-multi-scene":
        proj = Path(args[1])
        (proj / "scenes").mkdir(parents=True, exist_ok=True)
        proj_bytes = checksummed("mathot-project-v1", "name=Multi\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n")
        if mode == "bad_proj_checksum":
            proj_bytes = b"mathot-project-v1\nchecksum=0000000000000000\nname=Multi\n"
        (proj / "project.mtproj").write_bytes(proj_bytes)
        (proj / "scenes/main.mtscene").write_bytes(checksummed("mathot-scene-v1", "1|0|0.0|0.0|0.0|1.0|1.0|1|Hero|\n"))
        (proj / "scenes/scene2.mtscene").write_bytes(
            checksummed("mathot-scene-v1", "1|0|0.0|0.0|0.0|1.0|1.0|1|A|\n2|0|1.0|0.0|0.0|1.0|1.0|1|B|\n")
        )
        (proj / "scenes/main.mtscene.rules").write_bytes(
            checksummed("mathot-rules-v1", "rule|1|timer|1|0.0|1|goto_scene|scenes/scene2.mtscene\n")
        )
        print("multi_scene_ok scenes=2 s1_nodes=1 s2_nodes=2 switch=scene2")
        return 0

    if flag == "--test-multi-scene-reopen":
        if os.environ.get("MATHOT_TEST_MANY_SCENES") == "1":
            if mode == "bad_growth":
                print("multi_scene_growth_ok scenes=2")
                return 0
            print("multi_scene_growth_ok scenes=66")
            return 0
        del_dir = os.environ.get("MATHOT_TEST_SCENE_DELETE")
        if del_dir:
            copy = Path(del_dir)
            s2_rules = copy / "scenes/scene2.mtscene.rules"
            s3_rules = copy / "scenes/scene3.mtscene.rules"
            if s2_rules.is_file():
                body = s2_rules.read_bytes()
                if b"main.mtscene" in body or b"goto_scene|main\n" in body:
                    print("Delete blocked: change rule #1 in scene2.mtscene")
                    print("scene_delete_ok deleted=0")
                    return 0
            if os.path.lexists(s3_rules):
                if s3_rules.is_dir():
                    print("Delete blocked: check rules in scene3.mtscene")
                    print("scene_delete_ok deleted=0")
                    return 0
                raw3 = s3_rules.read_bytes()
                if raw3 == b"corrupt" or len(raw3.splitlines()) > 32:
                    print("Delete blocked: check rules in scene3.mtscene")
                    print("scene_delete_ok deleted=0")
                    return 0
                if b"goto_scene|main\n" in raw3:
                    print("Delete blocked: change rule #2 in scene3.mtscene")
                    print("scene_delete_ok deleted=0")
                    return 0
            if (
                (copy / "scenes/scene2.mtscene").read_bytes() == b"corrupt"
                or ((copy / "scenes/scene2.mtscene.layers").is_file() and (copy / "scenes/scene2.mtscene.layers").read_bytes() == b"corrupt")
                or (copy / "scenes/main.mtscene.nav").is_dir()
                or os.path.lexists(copy / "project.mtproj.tmp")
            ):
                print("scene_delete_ok deleted=0")
                return 0
            for item in list((copy / "scenes").iterdir()):
                if item.name.startswith("main.mtscene") and not item.name.endswith(".bak"):
                    item.unlink()
            (copy / "project.mtproj").write_bytes(
                checksummed("mathot-project-v1", "name=Multi\nengine=1.43.0\nmain_scene=scenes/scene2.mtscene\n")
            )
            print("scene_delete_ok deleted=1")
            return 0
        print("multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2")
        return 0

    return 2


if __name__ == "__main__":
    raise SystemExit(main())
'''


def build_elf_wrapper(dest: Path, driver_py: Path) -> Path:
    cc = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
    if not cc:
        raise RuntimeError("ELF64 sarmalayıcı derlemek için C derleyicisi bulunamadı.")
    # Yapay editör ve oyuncu yalnız standart kitaplık kullanır.
    src = (
        "#include <stdlib.h>\n"
        "#include <unistd.h>\n"
        "int main(int argc, char **argv) {\n"
        "  char **nargv = calloc((size_t)argc + 4, sizeof(char *));\n"
        "  if (!nargv) return 127;\n"
        f'  nargv[0] = "{sys.executable}";\n'
        '  nargv[1] = "-S";\n'
        f'  nargv[2] = "{driver_py}";\n'
        "  for (int i = 0; i < argc; ++i) nargv[i + 3] = argv[i];\n"
        "  nargv[argc + 3] = NULL;\n"
        f'  execv("{sys.executable}", nargv);\n'
        "  return 127;\n"
        "}\n"
    )
    res = subprocess.run(
        [cc, "-O0", "-x", "c", "-", "-o", str(dest)],
        input=src,
        capture_output=True,
        text=True,
        timeout=30,
        check=False,
    )
    if res.returncode != 0 or not dest.is_file():
        raise RuntimeError(f"ELF64 sarmalayıcı derlenemedi:\n{res.stdout}\n{res.stderr}")
    dest.chmod(0o755)
    return dest


def write_tamper_pack_apps(repo: Path, real_pack_apps: Path) -> None:
    target = repo / "scripts/paketle-uygulamalar.sh"
    shutil.copy2(real_pack_apps, target)
    wrapper = repo / "scripts/paketle-uygulamalar.sh"
    real_copy = repo / "scripts/paketle-uygulamalar.real.sh"
    shutil.copy2(target, real_copy)
    real_copy.chmod(0o755)
    wrapper.write_text(
        "#!/usr/bin/env bash\n"
        "set -euo pipefail\n"
        f'bash "{real_copy}" "$@"\n'
        'MODE="${FAKE_TAR_MODE:-ok}"\n'
        'if [[ "$MODE" == "ok" ]]; then exit 0; fi\n'
        f'"{sys.executable}" - "$2" "$MODE" <<\'PY\'\n'
        "import io, pathlib, sys, tarfile, hashlib\n"
        "out = pathlib.Path(sys.argv[1])\n"
        "mode = sys.argv[2]\n"
        "arc = sorted(out.glob('*.tar.gz'))[-1]\n"
        "sha = out / (arc.name + '.sha256')\n"
        "if mode == 'bad_sha':\n"
        "    sha.write_text('0' * 64 + f'  {arc.name}\\n', encoding='utf-8')\n"
        "    raise SystemExit(0)\n"
        "prefix = arc.name[:-len('.tar.gz')]\n"
        "with tarfile.open(arc, 'r:gz') as src:\n"
        "    items = [(m, src.extractfile(m).read() if m.isfile() else None) for m in src.getmembers()]\n"
        "with tarfile.open(arc, 'w:gz') as dst:\n"
        "    for m, data in items:\n"
        "        dst.addfile(m, io.BytesIO(data) if data is not None else None)\n"
        "    if mode == 'traversal':\n"
        "        ti = tarfile.TarInfo('../evil')\n"
        "        ti.size = 1\n"
        "        dst.addfile(ti, io.BytesIO(b'x'))\n"
        "    elif mode == 'symlink':\n"
        "        ti = tarfile.TarInfo(f'{prefix}/evil_sym')\n"
        "        ti.type = tarfile.SYMTYPE\n"
        "        ti.linkname = '/etc/passwd'\n"
        "        dst.addfile(ti)\n"
        "    elif mode == 'hardlink':\n"
        "        ti = tarfile.TarInfo(f'{prefix}/evil_lnk')\n"
        "        ti.type = tarfile.LNKTYPE\n"
        "        ti.linkname = f'{prefix}/VERSION.txt'\n"
        "        dst.addfile(ti)\n"
        "    elif mode == 'fifo':\n"
        "        ti = tarfile.TarInfo(f'{prefix}/evil_fifo')\n"
        "        ti.type = tarfile.FIFOTYPE\n"
        "        dst.addfile(ti)\n"
        "h = hashlib.sha256(arc.read_bytes()).hexdigest()\n"
        "sha.write_text(f'{h}  {arc.name}\\n', encoding='utf-8')\n"
        "PY\n",
        encoding="utf-8",
    )
    wrapper.chmod(0o755)


def write_tamper_win_apps(repo: Path) -> None:
    real_copy = repo / "scripts/paketle-windows-editor.real.py"
    target = repo / "scripts/paketle-windows-editor.py"
    shutil.copy2(PACK_WIN_ED_PY, real_copy)
    target.write_text(
        "import hashlib, os, pathlib, stat, subprocess, sys, zipfile\n"
        f'rc = subprocess.run([sys.executable, "{real_copy}", *sys.argv[1:]]).returncode\nif rc: raise SystemExit(rc)\n'
        'mode = os.environ.get("FAKE_WIN_ZIP_MODE", "ok")\n'
        'if mode == "ok": raise SystemExit(0)\n'
        'out = pathlib.Path(sys.argv[sys.argv.index("--out") + 1])\n'
        'arc = sorted(out.glob("*.zip"))[-1]\n'
        'sha = out / (arc.name + ".sha256")\n'
        'prefix = arc.name[:-len(".zip")]\n'
        'if mode == "bad_sha":\n'
        '    sha.write_text("0" * 64 + f"  {arc.name}\\n", encoding="utf-8")\n'
        '    raise SystemExit(0)\n'
        'if mode == "bad_crc":\n'
        '    buf = bytearray(arc.read_bytes())\n'
        '    idx = buf.find(b"app=mathot-editor")\n'
        '    if idx == -1:\n'
        '        buf[len(buf) // 3] ^= 0xFF\n'
        '    else:\n'
        '        buf[idx] ^= 0x01\n'
        '    arc.write_bytes(bytes(buf))\n'
        '    sha.write_text(f"{hashlib.sha256(arc.read_bytes()).hexdigest()}  {arc.name}\\n", encoding="utf-8")\n'
        '    raise SystemExit(0)\n'
        'with zipfile.ZipFile(arc, "r") as zf:\n'
        '    entries = [(zi, zf.read(zi.filename)) for zi in zf.infolist()]\n'
        'with zipfile.ZipFile(arc, "w", zipfile.ZIP_DEFLATED) as zf:\n'
        '    for zi, data in entries:\n'
        '        if mode == "bad_pe" and zi.filename == f"{prefix}/mathot-editor.exe":\n'
        '            data = b"NOT_PE64"\n'
        '        zf.writestr(zi, data)\n'
        '    if mode == "symlink":\n'
        '        zi = zipfile.ZipInfo(f"{prefix}/evil_sym")\n'
        '        zi.external_attr = (stat.S_IFLNK | 0o777) << 16\n'
        '        zf.writestr(zi, b"/etc/passwd")\n'
        'sha.write_text(f"{hashlib.sha256(arc.read_bytes()).hexdigest()}  {arc.name}\\n", encoding="utf-8")\n',
        encoding="utf-8",
    )


def write_tamper_game_packager(repo: Path) -> None:
    real_copy = repo / "scripts/oyun-paketle.real.py"
    target = repo / "scripts/oyun-paketle.py"
    shutil.copy2(PACK_GAME_PY, real_copy)
    target.write_text(
        "import hashlib, io, os, pathlib, stat, subprocess, sys, tarfile, zipfile\n"
        f'rc = subprocess.run([sys.executable, "{real_copy}", *sys.argv[1:]]).returncode\nif rc: raise SystemExit(rc)\n'
        'out = pathlib.Path(sys.argv[sys.argv.index("--out") + 1])\n'
        'target = sys.argv[sys.argv.index("--target") + 1]\n'
        'if target == "linux":\n'
        '    mode = os.environ.get("FAKE_GAME_TAR_MODE", "ok")\n'
        '    if mode == "ok": raise SystemExit(0)\n'
        '    arc = sorted(out.glob("*.tar.gz"))[-1]\n'
        '    sha = out / (arc.name + ".sha256")\n'
        '    if mode == "bad_sha":\n'
        '        sha.write_text("0" * 64 + f"  {arc.name}\\n", encoding="utf-8")\n'
        '        raise SystemExit(0)\n'
        '    prefix = arc.name[:-len(".tar.gz")]\n'
        '    with tarfile.open(arc, "r:gz") as src:\n'
        '        items = [(m, src.extractfile(m).read() if m.isfile() else None) for m in src.getmembers()]\n'
        '    with tarfile.open(arc, "w:gz") as dst:\n'
        '        for m, data in items:\n'
        '            dst.addfile(m, io.BytesIO(data) if data is not None else None)\n'
        '        if mode == "traversal":\n'
        '            ti = tarfile.TarInfo("../evil")\n'
        '            ti.size = 1\n'
        '            dst.addfile(ti, io.BytesIO(b"x"))\n'
        '        elif mode == "symlink":\n'
        '            ti = tarfile.TarInfo(f"{prefix}/evil_sym")\n'
        '            ti.type = tarfile.SYMTYPE\n'
        '            ti.linkname = "/etc/passwd"\n'
        '            dst.addfile(ti)\n'
        '        elif mode == "fifo":\n'
        '            ti = tarfile.TarInfo(f"{prefix}/evil_fifo")\n'
        '            ti.type = tarfile.FIFOTYPE\n'
        '            dst.addfile(ti)\n'
        '    sha.write_text(f"{hashlib.sha256(arc.read_bytes()).hexdigest()}  {arc.name}\\n", encoding="utf-8")\n'
        'else:\n'
        '    mode = os.environ.get("FAKE_GAME_ZIP_MODE", "ok")\n'
        '    if mode == "ok": raise SystemExit(0)\n'
        '    arc = sorted(out.glob("*.zip"))[-1]\n'
        '    sha = out / (arc.name + ".sha256")\n'
        '    if mode == "bad_sha":\n'
        '        sha.write_text("0" * 64 + f"  {arc.name}\\n", encoding="utf-8")\n'
        '        raise SystemExit(0)\n'
        '    if mode == "bad_crc":\n'
        '        buf = bytearray(arc.read_bytes())\n'
        '        buf[len(buf) // 3] ^= 0xFF\n'
        '        arc.write_bytes(bytes(buf))\n'
        '        sha.write_text(f"{hashlib.sha256(arc.read_bytes()).hexdigest()}  {arc.name}\\n", encoding="utf-8")\n'
        '        raise SystemExit(0)\n'
        '    prefix = arc.name[:-len(".zip")]\n'
        '    with zipfile.ZipFile(arc, "r") as zf:\n'
        '        entries = [(zi, zf.read(zi.filename)) for zi in zf.infolist()]\n'
        '    with zipfile.ZipFile(arc, "w", zipfile.ZIP_DEFLATED) as zf:\n'
        '        for zi, data in entries:\n'
        '            if mode == "drop_level2" and zi.filename.endswith("project/scenes/level2.mtscene"):\n'
        '                continue\n'
        '            zf.writestr(zi, data)\n'
        '        if mode == "symlink":\n'
        '            zi = zipfile.ZipInfo(f"{prefix}/evil_sym")\n'
        '            zi.external_attr = (stat.S_IFLNK | 0o777) << 16\n'
        '            zf.writestr(zi, b"/etc/passwd")\n'
        '    sha.write_text(f"{hashlib.sha256(arc.read_bytes()).hexdigest()}  {arc.name}\\n", encoding="utf-8")\n',
        encoding="utf-8",
    )


def populate_build_dir(build_dir: Path, wrapper: Path) -> None:
    build_dir.mkdir(parents=True, exist_ok=True)
    for app in ("mathot-editor", "mathot-player", "mathot-arcade"):
        shutil.copy2(wrapper, build_dir / app)
        (build_dir / app).chmod(0o755)
    (build_dir / "editor-data").mkdir(parents=True, exist_ok=True)
    (build_dir / "editor-data/sample.dat").write_bytes(b"ed")
    sdk = build_dir / "sdk"
    if not sdk.exists():
        write_sdk_fixture(sdk)


def test_studyo_teslim(tmp: Path, wrapper: Path) -> None:
    base = tmp / "teslim"
    base.mkdir()
    syn = make_synthetic_repo(base)
    write_tamper_pack_apps(syn, PACK_APPS_SH)
    write_tamper_win_apps(syn)

    bdir = base / "build"
    populate_build_dir(bdir, wrapper)

    cross = base / "cross"
    cross.mkdir()
    (cross / "mathot-editor.exe").write_bytes(make_pe_bytes(payload=b"ed"))
    (cross / "mathot-player.exe").write_bytes(make_pe_bytes(payload=b"pl"))
    write_sdk_fixture(cross / "sdk")
    win_sdl = base / "SDL3.dll"
    win_sdl.write_bytes(make_pe_bytes(payload=b"sdl"))

    shots = base / "shots"
    shots.mkdir()
    stale = shots / "stale.png"
    stale.write_bytes(make_png_bytes(4, 4))
    jout = base / "teslim.json"

    ok = run_expect_ok(
        [
            sys.executable, str(TESLIM_PY), str(bdir),
            "--win-cross-dir", str(cross), "--win-sdl-dll", str(win_sdl),
            "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn),
        ],
        "studyo-teslim happy path",
    )
    assert "DELIVERY_SHOTS_OK count=4" in ok.stdout
    assert "delivery_ok linux_app=mathot-1.43.0-Apps-Linux-x86_64.tar.gz nocode=matched integrated=ok two_scales=ok win_app=mathot-1.43.0-Apps-Windows-x86_64.zip" in ok.stdout
    assert not stale.exists()
    data = json.loads(jout.read_text(encoding="utf-8"))
    assert data["version"] == "1.43.0"
    assert data["two_scales"] is True
    assert data["integrated"]["parity_frames"] == 24
    assert len(data["shots"]) == 4
    for sname in data["shots"]:
        assert (shots / sname).is_file()

    # Failure preservation: prior JSON and prior shots/*.png must remain untouched
    guard_json_bytes = b'{"keep":"teslim"}\n'
    jout.write_bytes(guard_json_bytes)
    guard_png_bytes = make_png_bytes(6, 6, (9, 8, 7, 255))
    guard_png = shots / "keep.png"
    guard_png.write_bytes(guard_png_bytes)
    missing_shots = base / "never_created_shots"
    missing_json = base / "never_created_dir" / "out.json"

    fail_envs = [
        ("scale fail", {"FAKE_SCALE_MODE": "fail"}),
        ("bad_parity", {"FAKE_STUDIO_MODE": "bad_parity"}),
        ("bad_save_fail", {"FAKE_STUDIO_MODE": "bad_save_fail"}),
        ("bad_missing", {"FAKE_STUDIO_MODE": "bad_missing"}),
        ("bad_shot_dims", {"FAKE_STUDIO_MODE": "bad_shot_dims"}),
        ("bad_shot_crc", {"FAKE_STUDIO_MODE": "bad_shot_crc"}),
        ("tar bad_sha", {"FAKE_TAR_MODE": "bad_sha"}),
        ("tar traversal", {"FAKE_TAR_MODE": "traversal"}),
        ("tar symlink", {"FAKE_TAR_MODE": "symlink"}),
        ("tar hardlink", {"FAKE_TAR_MODE": "hardlink"}),
        ("tar fifo", {"FAKE_TAR_MODE": "fifo"}),
        ("win bad_sha", {"FAKE_WIN_ZIP_MODE": "bad_sha"}),
        ("win bad_crc", {"FAKE_WIN_ZIP_MODE": "bad_crc"}),
        ("win symlink", {"FAKE_WIN_ZIP_MODE": "symlink"}),
        ("win bad_pe", {"FAKE_WIN_ZIP_MODE": "bad_pe"}),
    ]
    for label, extra_env in fail_envs:
        env = {**os.environ, **extra_env}
        run_expect_fail(
            [
                sys.executable, str(TESLIM_PY), str(bdir),
                "--win-cross-dir", str(cross), "--win-sdl-dll", str(win_sdl),
                "--shots-dir", str(shots), "--json-out", str(jout), "--repo-root", str(syn),
            ],
            f"teslim {label}",
            env=env,
        )
        assert jout.read_bytes() == guard_json_bytes, f"{label} JSON bozuldu"
        assert guard_png.read_bytes() == guard_png_bytes, f"{label} PNG bozuldu"

    run_expect_fail(
        [
            sys.executable, str(TESLIM_PY), str(bdir),
            "--shots-dir", str(missing_shots), "--json-out", str(missing_json), "--repo-root", str(syn),
        ],
        "teslim nonexistent output rollback",
        env={**os.environ, "FAKE_SCALE_MODE": "fail"},
    )
    assert not missing_shots.exists()
    assert not missing_json.parent.exists()

    # Input validation rejections
    sym_bdir = base / "sym_build"
    sym_bdir.symlink_to(bdir)
    non_elf_bdir = base / "non_elf_build"
    populate_build_dir(non_elf_bdir, wrapper)
    (non_elf_bdir / "mathot-editor").write_text("#!/bin/sh\n", encoding="utf-8")
    (non_elf_bdir / "mathot-editor").chmod(0o755)
    no_arcade_bdir = base / "no_arcade"
    populate_build_dir(no_arcade_bdir, wrapper)
    (no_arcade_bdir / "mathot-arcade").unlink()
    empty_ed_bdir = base / "empty_ed"
    populate_build_dir(empty_ed_bdir, wrapper)
    (empty_ed_bdir / "editor-data/sample.dat").unlink()
    sym_ed_bdir = base / "sym_ed_data"
    populate_build_dir(sym_ed_bdir, wrapper)
    (sym_ed_bdir / "editor-data/bad_sym").symlink_to(win_sdl)

    bad_png_repo = base / "bad_png_repo"
    shutil.copytree(syn, bad_png_repo)
    (bad_png_repo / "tests/fixtures/images/red.png").write_bytes(b"NOT_PNG")
    bad_wav_repo = base / "bad_wav_repo"
    shutil.copytree(syn, bad_wav_repo)
    (bad_wav_repo / "tests/fixtures/audio/tone.wav").write_bytes(b"NOT_WAV")

    pe32_sdl = base / "SDL3_32.dll"
    pe32_sdl.write_bytes(make_pe_bytes(machine=0x014C))
    sym_shots = base / "sym_shots"
    sym_shots.symlink_to(shots)
    fifo_path = base / "fifo_node"
    os.mkfifo(fifo_path)
    file_as_shots = base / "file_as_shots"
    file_as_shots.write_text("x", encoding="utf-8")
    sym_png_shots = base / "sym_png_shots"
    sym_png_shots.mkdir()
    (sym_png_shots / "bad.png").symlink_to(guard_png)
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    dir_json = base / "dir_json"
    dir_json.mkdir()

    for cmd, label in [
        ([sys.executable, str(TESLIM_PY)], "missing args"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--unknown"], "unknown flag"),
        ([sys.executable, str(TESLIM_PY), "", "--repo-root", str(syn)], "empty build_dir"),
        ([sys.executable, str(TESLIM_PY), "  ", "--repo-root", str(syn)], "blank build_dir"),
        ([sys.executable, str(TESLIM_PY), "bad\npath", "--repo-root", str(syn)], "control char"),
        ([sys.executable, str(TESLIM_PY), str(base / "NUL"), "--repo-root", str(syn)], "NUL device"),
        ([sys.executable, str(TESLIM_PY), "/dev/null", "--repo-root", str(syn)], "/dev/null"),
        ([sys.executable, str(TESLIM_PY), str(sym_bdir), "--repo-root", str(syn)], "symlink build_dir"),
        ([sys.executable, str(TESLIM_PY), str(non_elf_bdir), "--repo-root", str(syn)], "non-ELF binary"),
        ([sys.executable, str(TESLIM_PY), str(no_arcade_bdir), "--repo-root", str(syn)], "missing mathot-arcade"),
        ([sys.executable, str(TESLIM_PY), str(empty_ed_bdir), "--repo-root", str(syn)], "empty editor-data"),
        ([sys.executable, str(TESLIM_PY), str(sym_ed_bdir), "--repo-root", str(syn)], "symlink in editor-data"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--repo-root", str(bad_png_repo)], "corrupt PNG fixture"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--repo-root", str(bad_wav_repo)], "corrupt WAV fixture"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--win-cross-dir", str(cross), "--repo-root", str(syn)], "unpaired win-cross-dir"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--win-sdl-dll", str(win_sdl), "--repo-root", str(syn)], "unpaired win-sdl-dll"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--win-cross-dir", str(cross), "--win-sdl-dll", str(pe32_sdl), "--repo-root", str(syn)], "32-bit PE sdl"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--shots-dir", str(sym_shots), "--repo-root", str(syn)], "symlink shots-dir"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--shots-dir", str(fifo_path), "--repo-root", str(syn)], "fifo shots-dir"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--shots-dir", str(file_as_shots), "--repo-root", str(syn)], "file shots-dir"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--shots-dir", str(syn / "docs"), "--repo-root", str(syn)], "protected shots-dir"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--shots-dir", str(sym_png_shots), "--repo-root", str(syn)], "symlink png in shots-dir"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json-out"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--json-out", str(fifo_path), "--repo-root", str(syn)], "fifo json-out"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--json-out", str(dir_json), "--repo-root", str(syn)], "dir json-out"),
        ([sys.executable, str(TESLIM_PY), str(bdir), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json-out"),
    ]:
        run_expect_fail(cmd, f"teslim {label}")


def test_studyo_coklu_sahne(tmp: Path, wrapper: Path) -> None:
    base = tmp / "coklu"
    base.mkdir()
    syn = make_synthetic_repo(base)
    write_tamper_game_packager(syn)
    bdir = base / "build"
    populate_build_dir(bdir, wrapper)
    jout = base / "coklu.json"

    ok = run_expect_ok(
        [sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-coklu-sahne happy path",
    )
    assert "packaged_two_scene_ok" in ok.stdout
    assert "multi_scene_growth_ok scenes=66" in ok.stdout
    d1 = json.loads(jout.read_text(encoding="utf-8"))
    assert d1["growth_scenes"] == 66
    assert d1["packaged_two_scene"] is True
    assert len(d1["delete_cases"]) == 11

    # $studio layout (windows-gpu.yml compatibility)
    studio = base / "studio"
    (studio / "scripts").mkdir(parents=True)
    (studio / "third_party").mkdir(parents=True)
    (studio / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    shutil.copy2(THIRD_PARTY, studio / "third_party/README.md")
    shutil.copytree(THIRD_PARTY_LICENSES, studio / "third_party/licenses", dirs_exist_ok=True)
    shutil.copy2(PACK_GAME_PY, studio / "scripts/oyun-paketle.py")
    shutil.copy2(ROOT / "scripts/package_notices.py", studio / "scripts/package_notices.py")
    studio_script = studio / "scripts/studyo-coklu-sahne.py"
    shutil.copy2(COKLU_PY, studio_script)
    populate_build_dir(studio, wrapper)
    j2 = base / "coklu_studio.json"
    run_expect_ok(
        [sys.executable, str(studio_script), str(studio / "mathot-editor"), "--json-out", str(j2)],
        "studyo-coklu-sahne $studio layout",
    )
    assert json.loads(j2.read_text(encoding="utf-8"))["packaged_two_scene"] is True

    # Failure preservation
    guard_bytes = b'{"keep":"coklu"}\n'
    jout.write_bytes(guard_bytes)
    for label, extra_env in [
        ("tar bad_sha", {"FAKE_GAME_TAR_MODE": "bad_sha"}),
        ("tar traversal", {"FAKE_GAME_TAR_MODE": "traversal"}),
        ("tar symlink", {"FAKE_GAME_TAR_MODE": "symlink"}),
        ("tar fifo", {"FAKE_GAME_TAR_MODE": "fifo"}),
        ("bad_proj_checksum", {"FAKE_STUDIO_MODE": "bad_proj_checksum"}),
        ("bad_player_switch", {"FAKE_STUDIO_MODE": "bad_player_switch"}),
        ("bad_growth", {"FAKE_STUDIO_MODE": "bad_growth"}),
    ]:
        run_expect_fail(
            [sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(jout), "--repo-root", str(syn)],
            f"coklu {label}",
            env={**os.environ, **extra_env},
        )
        assert jout.read_bytes() == guard_bytes, f"{label} JSON bozuldu"

    # Input validation rejections
    no_player = base / "no_player"
    populate_build_dir(no_player, wrapper)
    (no_player / "mathot-player").unlink()
    sym_ed_data = base / "sym_ed_data"
    populate_build_dir(sym_ed_data, wrapper)
    (sym_ed_data / "editor-data/bad").symlink_to(bdir / "mathot-player")
    sym_ed = base / "sym_ed"
    sym_ed.symlink_to(bdir / "mathot-editor")
    fifo_ed = base / "fifo_ed"
    os.mkfifo(fifo_ed)
    non_exec = base / "non_exec"
    non_exec.write_bytes(b"#!/bin/sh\n")
    empty_exec = base / "empty_exec"
    empty_exec.write_bytes(b"")
    empty_exec.chmod(0o755)
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    dir_json = base / "dir_json"
    dir_json.mkdir()

    for cmd, label in [
        ([sys.executable, str(COKLU_PY)], "missing args"),
        ([sys.executable, str(COKLU_PY), str(no_player / "mathot-editor"), "--repo-root", str(syn)], "missing sibling player"),
        ([sys.executable, str(COKLU_PY), str(sym_ed_data / "mathot-editor"), "--repo-root", str(syn)], "symlink in editor-data"),
        ([sys.executable, str(COKLU_PY), str(sym_ed), "--repo-root", str(syn)], "symlink editor"),
        ([sys.executable, str(COKLU_PY), str(fifo_ed), "--repo-root", str(syn)], "fifo editor"),
        ([sys.executable, str(COKLU_PY), "/dev/null", "--repo-root", str(syn)], "/dev/null editor"),
        ([sys.executable, str(COKLU_PY), str(base / "NUL"), "--repo-root", str(syn)], "NUL editor"),
        ([sys.executable, str(COKLU_PY), str(non_exec), "--repo-root", str(syn)], "non-exec editor"),
        ([sys.executable, str(COKLU_PY), str(empty_exec), "--repo-root", str(syn)], "empty editor"),
        ([sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(fifo_ed), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(dir_json), "--repo-root", str(syn)], "dir json"),
        ([sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
        ([sys.executable, str(COKLU_PY), str(bdir / "mathot-editor"), "--json-out", str(bdir / "mathot-editor"), "--repo-root", str(syn)], "colliding json"),
    ]:
        run_expect_fail(cmd, f"coklu {label}")


def test_studyo_iki_sahne(tmp: Path, wrapper: Path) -> None:
    base = tmp / "iki"
    base.mkdir()
    syn = make_synthetic_repo(base)
    write_tamper_game_packager(syn)
    bdir = base / "build"
    populate_build_dir(bdir, wrapper)
    ed = bdir / "mathot-editor"
    pl = bdir / "mathot-player"
    win_pl = base / "mathot-player.exe"
    win_pl.write_bytes(make_pe_bytes(payload=b"winpl"))
    win_sdl = base / "SDL3.dll"
    win_sdl.write_bytes(make_pe_bytes(payload=b"winsdl"))
    jout = base / "iki.json"

    # Happy path 1: positional args + win_player + win_sdl
    ok1 = run_expect_ok(
        [sys.executable, str(IKI_PY), str(ed), str(pl), str(win_pl), str(win_sdl), "--json-out", str(jout), "--repo-root", str(syn)],
        "studyo-iki-sahne positional",
    )
    assert "two_scene_prep_ok PLAYER_PROJECT_OK" in ok1.stdout
    assert "win_zip=iki-sahneli-ornek-1.43.0-windows-x86_64.zip" in ok1.stdout
    d1 = json.loads(jout.read_text(encoding="utf-8"))
    assert d1["scenes"] == ["scenes/main.mtscene", "scenes/level2.mtscene"]
    assert d1["windows_archive"] == "iki-sahneli-ornek-1.43.0-windows-x86_64.zip"

    # Happy path 2: --win-player without SDL3.dll + $studio/fixtures layout
    studio = base / "studio"
    (studio / "scripts").mkdir(parents=True)
    (studio / "third_party").mkdir(parents=True)
    (studio / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    shutil.copy2(THIRD_PARTY, studio / "third_party/README.md")
    shutil.copytree(THIRD_PARTY_LICENSES, studio / "third_party/licenses", dirs_exist_ok=True)
    shutil.copy2(PACK_GAME_PY, studio / "scripts/oyun-paketle.py")
    shutil.copy2(ROOT / "scripts/package_notices.py", studio / "scripts/package_notices.py")
    write_fixtures(studio / "fixtures")
    j2 = base / "iki_studio.json"
    ok2 = run_expect_ok(
        [sys.executable, str(IKI_PY), str(ed), str(pl), "--win-player", str(win_pl), "--json-out", str(j2), "--repo-root", str(studio)],
        "studyo-iki-sahne flags + $studio/fixtures",
    )
    assert "two_scene_prep_ok" in ok2.stdout
    assert json.loads(j2.read_text(encoding="utf-8"))["windows_sha256"]

    # Failure preservation
    guard_bytes = b'{"keep":"iki"}\n'
    jout.write_bytes(guard_bytes)
    for label, extra_env in [
        ("tar bad_sha", {"FAKE_GAME_TAR_MODE": "bad_sha"}),
        ("tar traversal", {"FAKE_GAME_TAR_MODE": "traversal"}),
        ("tar symlink", {"FAKE_GAME_TAR_MODE": "symlink"}),
        ("tar fifo", {"FAKE_GAME_TAR_MODE": "fifo"}),
        ("zip bad_sha", {"FAKE_GAME_ZIP_MODE": "bad_sha"}),
        ("zip bad_crc", {"FAKE_GAME_ZIP_MODE": "bad_crc"}),
        ("zip symlink", {"FAKE_GAME_ZIP_MODE": "symlink"}),
        ("zip drop_level2", {"FAKE_GAME_ZIP_MODE": "drop_level2"}),
        ("bad_player_rc", {"FAKE_STUDIO_MODE": "bad_player_rc"}),
    ]:
        run_expect_fail(
            [sys.executable, str(IKI_PY), str(ed), str(pl), str(win_pl), str(win_sdl), "--json-out", str(jout), "--repo-root", str(syn)],
            f"iki {label}",
            env={**os.environ, **extra_env},
        )
        assert jout.read_bytes() == guard_bytes, f"{label} JSON bozuldu"

    # Input validation rejections
    pe32 = base / "pe32.exe"
    pe32.write_bytes(make_pe_bytes(machine=0x014C))
    not_pe = base / "not_pe.exe"
    not_pe.write_bytes(b"NOT_A_PE_BINARY")
    bad_png_repo = base / "bad_png_repo"
    shutil.copytree(syn, bad_png_repo)
    (bad_png_repo / "tests/fixtures/images/green.png").write_bytes(b"BAD")
    bad_wav_repo = base / "bad_wav_repo"
    shutil.copytree(syn, bad_wav_repo)
    (bad_wav_repo / "tests/fixtures/audio/tone.wav").write_bytes(b"BAD")
    sym_json = base / "sym.json"
    sym_json.symlink_to(jout)
    fifo_path = base / "fifo_node"
    os.mkfifo(fifo_path)

    for cmd, label in [
        ([sys.executable, str(IKI_PY), str(ed), str(pl), str(base / "missing.exe"), "--repo-root", str(syn)], "nonexistent win_player"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), str(win_pl), "--win-player", str(win_pl), "--repo-root", str(syn)], "duplicate win_player"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--win-sdl-dll", str(win_sdl), "--repo-root", str(syn)], "sdl without win_player"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--win-player", str(pe32), "--repo-root", str(syn)], "32-bit PE win_player"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--win-player", str(win_pl), "--win-sdl-dll", str(not_pe), "--repo-root", str(syn)], "non-PE sdl"),
        ([sys.executable, str(IKI_PY), str(ed), str(ed), "--repo-root", str(syn)], "editor equals player"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--repo-root", str(bad_png_repo)], "corrupt PNG fixture"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--repo-root", str(bad_wav_repo)], "corrupt WAV fixture"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--json-out", str(sym_json), "--repo-root", str(syn)], "symlink json"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--json-out", str(fifo_path), "--repo-root", str(syn)], "fifo json"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--json-out", "/dev/null", "--repo-root", str(syn)], "/dev/null json"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--json-out", str(base / "NUL"), "--repo-root", str(syn)], "NUL json"),
        ([sys.executable, str(IKI_PY), str(ed), str(pl), "--json-out", str(syn / "docs/out.json"), "--repo-root", str(syn)], "protected json"),
    ]:
        run_expect_fail(cmd, f"iki {label}")


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str).resolve()
        driver_py = tmp / "fake_studio_driver.py"
        driver_py.write_text(FAKE_DRIVER_SRC, encoding="utf-8")
        wrapper = build_elf_wrapper(tmp / "fake_elf_wrapper", driver_py)
        test_studyo_teslim(tmp, wrapper)
        test_studyo_coklu_sahne(tmp, wrapper)
        test_studyo_iki_sahne(tmp, wrapper)
    print("STUDIO_DELIVERY_SCENES_OK")


if __name__ == "__main__":
    main()
