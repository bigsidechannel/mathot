"""D8.35: lisans-kontrol.py ve tüm paketleyicilerin lisans-içerik eşliği testi."""
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import warnings
import zipfile

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "scripts"))
from engine_package_list import write_sdk_fixture  # noqa: E402
AUDIT = REPO / "scripts" / "lisans-kontrol.py"
GAME_PACK = REPO / "scripts" / "oyun-paketle.py"
LINUX_PACK = REPO / "scripts" / "paketle-uygulamalar.sh"
WIN_PACK = REPO / "scripts" / "paketle-windows-editor.py"
VERSION = (REPO / "VERSION").read_text(encoding="utf-8").strip()


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def write_csum(path: Path, header: str, body: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(f"{header}\nchecksum={fnv1a_64(body)}\n".encode("ascii") + body)


def make_pe_bytes(payload: bytes = b"pe") -> bytes:
    hdr = bytearray(0x40)
    hdr[0:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, 0x40)
    return bytes(hdr) + b"PE\x00\x00" + struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 0, 0) + payload


def make_elf_bytes(payload: bytes = b"elf") -> bytes:
    return b"\x7fELF\x02\x01\x01" + bytes(57) + payload


def run_ok(cmd: list[str], label: str) -> subprocess.CompletedProcess[str]:
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=20, check=False)
    if res.returncode != 0:
        raise AssertionError(f"{label} başarısız (rc={res.returncode}):\n{res.stdout}\n{res.stderr}")
    return res


def run_fail(cmd: list[str], label: str) -> None:
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=20, check=False)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined or "Traceback" in combined:
        raise AssertionError(f"{label} reddedilmedi (rc={res.returncode}):\n{combined}")


def make_tar(path: Path, entries: dict[str, bytes]) -> Path:
    with tarfile.open(path, "w:gz") as tf:
        for name, data in entries.items():
            ti = tarfile.TarInfo(name=name)
            ti.size = len(data)
            ti.mode = 0o644
            tf.addfile(ti, io.BytesIO(data))
    return path


def make_zip(path: Path, entries: dict[str, bytes]) -> Path:
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as zf:
        for name, data in entries.items():
            zf.writestr(name, data)
    return path


def test_repo_audit(tmp: Path) -> None:
    res = run_ok([sys.executable, str(AUDIT), "--repo", "--json"], "repo audit")
    data = json.loads(res.stdout)
    if not data["ok"] or data["notices"] < 6:
        raise AssertionError(f"Beklenmeyen repo denetim raporu: {data}")

    # Bozuk depo kopyası: yetim lisans, eksik bağlantı ve eski DejaVu Sans
    bad = tmp / "bad_repo"
    (bad / "third_party/licenses").mkdir(parents=True)
    (bad / "assets/editor").mkdir(parents=True)
    (bad / "cmake").mkdir(parents=True)
    (bad / "apps/studio").mkdir(parents=True)
    shutil.copy2(REPO / "third_party/README.md", bad / "third_party/README.md")
    shutil.copy2(REPO / "third_party/windows-gpu.sha256", bad / "third_party/windows-gpu.sha256")
    shutil.copytree(REPO / "third_party/licenses", bad / "third_party/licenses", dirs_exist_ok=True)
    shutil.copy2(REPO / "assets/editor/OFL.txt", bad / "assets/editor/OFL.txt")
    shutil.copy2(REPO / "CMakeLists.txt", bad / "CMakeLists.txt")
    shutil.copy2(REPO / "cmake/Notices.cmake", bad / "cmake/Notices.cmake")
    shutil.copy2(REPO / "cmake/Install.cmake", bad / "cmake/Install.cmake")
    shutil.copy2(REPO / "apps/studio/package.c", bad / "apps/studio/package.c")

    run_ok([sys.executable, str(AUDIT), "--repo", "--root", str(bad)], "copied repo audit")

    hashes = bad / "third_party/windows-gpu.sha256"
    saved = hashes.read_bytes()
    for corrupt in (saved + saved, saved.split(b"\n", 1)[1], b"!" + saved[1:]):
        hashes.write_bytes(corrupt)
        run_fail([sys.executable, str(AUDIT), "--repo", "--root", str(bad)], "GPU digest list")
    hashes.write_bytes(saved)

    orphan = bad / "third_party/licenses/ExtraOrphan.txt"
    orphan.write_text("extra\n", encoding="utf-8")
    run_fail([sys.executable, str(AUDIT), "--repo", "--root", str(bad)], "orphan license")
    orphan.unlink()

    catalog = bad / "third_party/README.md"
    original = catalog.read_bytes()
    catalog.write_bytes(original.replace(b"](licenses/SDL3.txt)", b"](notices/SDL3.txt)"))
    run_fail([sys.executable, str(AUDIT), "--repo", "--root", str(bad)], "wrong link")
    catalog.write_bytes(original)

    pkg_c = bad / "apps/studio/package.c"
    orig_pkg_c = pkg_c.read_text(encoding="utf-8")
    pkg_c.write_text(orig_pkg_c + "// DejaVu Sans\n", encoding="utf-8")
    run_fail([sys.executable, str(AUDIT), "--repo", "--root", str(bad)], "stale DejaVu Sans")
    pkg_c.write_text(orig_pkg_c, encoding="utf-8")


def make_index(names: list[str]) -> bytes:
    lines = ["# Mathot · Üçüncü taraf bildirimleri", ""]
    lines.extend(f"- [{name}](licenses/{name})" for name in names)
    return ("\n".join(lines) + "\n").encode("utf-8")


def test_sdk_packages(tmp: Path, lics: dict[str, bytes]) -> None:
    configs = [
        ("core", "", b"libcore", []),
        ("files", "MATHOT_HAS_FILES", b"libfiles", ["tomlc17.txt", "stb_image.txt"]),
        ("audio", "MATHOT_HAS_FILES;MATHOT_HAS_AUDIO", b"libaudio", ["tomlc17.txt", "stb_image.txt", "miniaudio.txt"]),
        ("gfx", "MATHOT_HAS_FILES;MATHOT_HAS_AUDIO;MATHOT_HAS_GRAPHICS", b"libgfx", ["tomlc17.txt", "stb_image.txt", "stb_truetype.txt", "miniaudio.txt"]),
        ("tracy", "MATHOT_HAS_FILES;MATHOT_HAS_DEBUG", b"a" * 65533 + b"___tracy_emit", ["tomlc17.txt", "stb_image.txt", "Tracy.txt"]),
    ]
    for name, defs, lib_data, expected in configs:
        pref = f"mathot-{VERSION}-Linux-{name}"
        entries = {
            f"{pref}/lib/cmake/mathot/mathotTargets.cmake": f'INTERFACE_COMPILE_DEFINITIONS "{defs}"\n'.encode("utf-8"),
            f"{pref}/lib/libmathot.a": lib_data,
            f"{pref}/share/mathot/third_party.md": make_index(expected),
        }
        for lf in expected:
            entries[f"{pref}/share/mathot/licenses/{lf}"] = lics[lf]
        tar_path = make_tar(tmp / f"sdk_{name}.tar.gz", entries)
        res = run_ok([sys.executable, str(AUDIT), "--package", str(tar_path)], f"sdk {name}")
        if "LICENSE_AUDIT_OK kind=sdk" not in res.stdout:
            raise AssertionError(res.stdout)

    # Negatif: core paketinde fazla VMA.txt, audio paketinde eksik miniaudio.txt, bozuk içerik, Tracy sızıntısı
    pref = f"mathot-{VERSION}-Linux-neg"
    readme = make_index(["tomlc17.txt", "stb_image.txt", "miniaudio.txt"])
    base = {
        f"{pref}/lib/cmake/mathot/mathotTargets.cmake": b'INTERFACE_COMPILE_DEFINITIONS "MATHOT_HAS_FILES;MATHOT_HAS_AUDIO"\n',
        f"{pref}/lib/libmathot.a": b"release",
        f"{pref}/share/mathot/third_party.md": readme,
        f"{pref}/share/mathot/licenses/tomlc17.txt": lics["tomlc17.txt"],
        f"{pref}/share/mathot/licenses/stb_image.txt": lics["stb_image.txt"],
        f"{pref}/share/mathot/licenses/miniaudio.txt": lics["miniaudio.txt"],
    }
    for label, mutate in (
        ("missing archive", lambda e: e.pop(f"{pref}/lib/libmathot.a")),
        ("bad link", lambda e: e.__setitem__(f"{pref}/share/mathot/third_party.md",
                                              readme.replace(b"licenses/", b"unrelated/"))),
        ("unmentioned Tracy", lambda e: e.__setitem__(f"{pref}/lib/libmathot.a", b"TracyClient")),
        ("extra SDL3", lambda e: e.__setitem__(f"{pref}/share/mathot/licenses/SDL3.txt", lics["SDL3.txt"])),
        ("extra Tracy", lambda e: e.__setitem__(f"{pref}/share/mathot/licenses/Tracy.txt", lics["Tracy.txt"])),
        ("missing miniaudio", lambda e: e.pop(f"{pref}/share/mathot/licenses/miniaudio.txt")),
        ("tampered license", lambda e: e.__setitem__(f"{pref}/share/mathot/licenses/tomlc17.txt", b"tampered")),
        ("stale DejaVu Sans", lambda e: e.__setitem__(f"{pref}/share/mathot/third_party.md", readme + b"\nDejaVu Sans\n")),
    ):
        copy = dict(base)
        mutate(copy)
        tar_path = make_tar(tmp / f"sdk_neg_{label.replace(' ', '_')}.tar.gz", copy)
        run_fail([sys.executable, str(AUDIT), "--package", str(tar_path)], f"sdk neg {label}")


def test_real_packagers(tmp: Path, lics: dict[str, bytes], ofl: bytes) -> None:
    # 1. Linux Apps
    lbuild = tmp / "lbuild"
    lbuild.mkdir()
    for app in ("mathot-editor", "mathot-player", "mathot-arcade"):
        p = lbuild / app
        p.write_bytes(make_elf_bytes(app.encode("utf-8")))
        p.chmod(0o755)
    (lbuild / "editor-data").mkdir()
    (lbuild / "editor-data/OFL.txt").write_bytes(ofl)
    (lbuild / "editor-data/type.png").write_bytes(b"png")
    write_sdk_fixture(lbuild / "sdk")
    ldist = tmp / "ldist"
    run_ok(["bash", str(LINUX_PACK), str(lbuild), str(ldist)], "linux apps pack")
    l_tar = next(ldist.glob("*.tar.gz"))
    run_ok([sys.executable, str(AUDIT), "--package", str(l_tar)], "audit linux apps")

    run_fail([sys.executable, str(AUDIT), "--package", str(l_tar), "--kind", "game"], "wrong kind")
    l_original = l_tar.read_bytes()
    (lbuild / "editor-data/OFL.txt").unlink()
    run_fail(["bash", str(LINUX_PACK), str(lbuild), str(ldist)], "missing OFL at source")
    if l_tar.read_bytes() != l_original:
        raise AssertionError("Eksik yazı bildirimi önceki arşivi değiştirdi.")
    (lbuild / "editor-data/OFL.txt").write_bytes(ofl)

    # 2. Windows Apps
    cross = tmp / "cross"
    cross.mkdir()
    (cross / "mathot-editor.exe").write_bytes(make_pe_bytes(b"ed"))
    (cross / "mathot-player.exe").write_bytes(make_pe_bytes(b"pl"))
    write_sdk_fixture(cross / "sdk")
    sdl_dll = tmp / "vc/lib/x64/SDL3.dll"
    sdl_dll.parent.mkdir(parents=True)
    (tmp / "vc/LICENSE.txt").write_bytes(b"unrelated license")
    sdl_dll.write_bytes(make_pe_bytes(b"sdl"))
    wdist = tmp / "wdist"
    run_ok([sys.executable, str(WIN_PACK), "--cross-dir", str(cross), "--sdl-dll", str(sdl_dll), "--out", str(wdist)], "win apps pack")
    w_zip = next(wdist.glob("*.zip"))
    run_ok([sys.executable, str(AUDIT), "--package", str(w_zip)], "audit win apps")

    # 3. Game packages (Linux + Windows + extracted dir)
    proj = tmp / "proj"
    (proj / "assets").mkdir(parents=True)
    (proj / "assets/hero.png").write_bytes(b"img")
    write_csum(proj / "project.mtproj", "mathot-project-v1", f"name=Demo\nengine={VERSION}\nmain_scene=scenes/main.mtscene\n".encode("utf-8"))
    write_csum(proj / "scenes/main.mtscene", "mathot-scene-v1", b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Hero|assets/hero.png\n")
    gdist = tmp / "gdist"
    run_ok(
        [sys.executable, str(GAME_PACK), "--target", "linux", "--project", str(proj), "--player", str(lbuild / "mathot-player"), "--editor-data", str(lbuild / "editor-data"), "--out", str(gdist), "--name", "demo"],
        "game linux pack",
    )
    g_tar = next(gdist.glob("*.tar.gz"))
    run_ok([sys.executable, str(AUDIT), "--package", str(g_tar)], "audit game linux")
    run_ok(
        [sys.executable, str(GAME_PACK), "--target", "windows", "--project", str(proj), "--player", str(cross / "mathot-player.exe"), "--editor-data", str(lbuild / "editor-data"), "--sdl-dll", str(sdl_dll), "--out", str(gdist), "--name", "demo"],
        "game win pack",
    )
    g_zip = next(gdist.glob("*.zip"))
    run_ok([sys.executable, str(AUDIT), "--package", str(g_zip)], "audit game win")

    # Açılmış klasörden oyun denetimi + OFL eksik reddi + SDL3 eksik reddi
    ext_dir = tmp / "game_dir"
    with tarfile.open(g_tar, "r:gz") as tf:
        tf.extractall(ext_dir, filter="data") if hasattr(tarfile, "data_filter") else tf.extractall(ext_dir)
    inner = next(ext_dir.iterdir())
    run_ok([sys.executable, str(AUDIT), "--package", str(inner), "--kind", "game"], "audit game dir")
    (inner / "editor-data/OFL.txt").write_bytes(b"corrupt")
    run_fail([sys.executable, str(AUDIT), "--package", str(inner)], "tampered editor-data OFL")
    (inner / "editor-data/OFL.txt").write_bytes(ofl)
    (inner / "LICENSES/licenses/OFL.txt").unlink()
    run_fail([sys.executable, str(AUDIT), "--package", str(inner), "--kind", "game"], "missing OFL with type.png")
    (inner / "LICENSES/licenses/OFL.txt").write_bytes(ofl)
    (inner / "SDL3.dll").write_bytes(make_pe_bytes(b"sdl"))
    run_fail([sys.executable, str(AUDIT), "--package", str(inner), "--kind", "game"], "missing SDL3.txt with SDL3.dll")
    (inner / "LICENSES/licenses/SDL3.txt").write_bytes(lics["SDL3.txt"])
    run_fail([sys.executable, str(AUDIT), "--package", str(inner)], "stale license index")
    (inner / "LICENSES/third_party.md").write_bytes(make_index([
        "tomlc17.txt", "stb_image.txt", "stb_truetype.txt", "miniaudio.txt", "SDL3.txt", "OFL.txt"]))
    run_ok([sys.executable, str(AUDIT), "--package", str(inner), "--kind", "game"], "game dir with SDL3")
    (inner / "LICENSES/licenses/link.txt").symlink_to(sdl_dll)
    run_fail([sys.executable, str(AUDIT), "--package", str(inner), "--kind", "game"], "symlink inside package dir")

    # 4. Windows GPU kit positive + duplicate/Tracy negative
    gpu_entries = {
        "CTestTestfile.cmake": b"add_test(a ./a.exe)\n",
        "gpu-test.cmd": b"@echo off\n",
        "SDL3.dll": make_pe_bytes(b"sdl"),
        "licenses/tomlc17.txt": lics["tomlc17.txt"],
        "licenses/stb_image.txt": lics["stb_image.txt"],
        "licenses/stb_truetype.txt": lics["stb_truetype.txt"],
        "licenses/miniaudio.txt": lics["miniaudio.txt"],
        "licenses/SDL3.txt": lics["SDL3.txt"],
        "licenses/LLVM.txt": b"LLVM\n",
        "licenses/Vulkan.md": b"Vulkan\n",
        "licenses/vulkan-1.def": b"EXPORTS\n",
        "licenses/LICENSES/Apache-2.0.txt": b"Apache\n",
        "licenses/LICENSES/MIT.txt": b"MIT\n",
        "doc/cmake/LICENSE.rst": b"CMake\n",
    }
    # Yapay araç metinlerini bağımsız bir kaynak dizinindeki özetlerle denetle.
    gpu_root = tmp / "gpu_root"
    shutil.copytree(REPO / "third_party/licenses", gpu_root / "third_party/licenses")
    (gpu_root / "assets/editor").mkdir(parents=True)
    (gpu_root / "assets/editor/OFL.txt").write_bytes(ofl)
    external = [row.split("  ")[1] for row in
                (REPO / "third_party/windows-gpu.sha256").read_text(encoding="ascii").splitlines()]
    (gpu_root / "third_party/windows-gpu.sha256").write_text(
        "".join(f"{hashlib.sha256(gpu_entries[name]).hexdigest()}  {name}\n" for name in external),
        encoding="ascii",
    )
    gpu_cmd = [sys.executable, str(AUDIT), "--root", str(gpu_root), "--package"]
    gpu_zip = make_zip(tmp / "gpu_ok.zip", gpu_entries)
    run_ok([*gpu_cmd, str(gpu_zip)], "audit windows-gpu")

    for path in external:
        for variant in ("tamper", "omit"):
            mutated = dict(gpu_entries)
            original = mutated.pop(path)
            if variant == "tamper":
                mutated[path] = b"!" + original[1:]
            bad = make_zip(tmp / "gpu_bad.zip", mutated)
            run_fail([*gpu_cmd, str(bad)], f"{variant} {path}")
    gpu_tracy = dict(gpu_entries)
    gpu_tracy["licenses/Tracy.txt"] = lics["Tracy.txt"]
    run_fail([*gpu_cmd, str(make_zip(tmp / "gpu_tracy.zip", gpu_tracy))], "windows-gpu extra Tracy")

    dup_zip = tmp / "gpu_dup.zip"
    with zipfile.ZipFile(dup_zip, "w", zipfile.ZIP_DEFLATED) as zf:
        for k, v in gpu_entries.items():
            zf.writestr(k, v)
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", UserWarning)
            zf.writestr("licenses/SDL3.txt", lics["SDL3.txt"])
    run_fail([*gpu_cmd, str(dup_zip)], "windows-gpu duplicate entry")

    trav_zip = tmp / "bad_trav.zip"
    with zipfile.ZipFile(trav_zip, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("../escape.txt", b"x")
    run_fail([*gpu_cmd, str(trav_zip)], "zip traversal")

    run_fail([*gpu_cmd, "/dev/null"], "/dev/null package")
    nested = {f"kit/{name}": data for name, data in gpu_entries.items()}
    run_ok([*gpu_cmd, str(make_zip(tmp / "wrapped.zip", nested))],
           "wrapped Windows GPU kit")
    for bad_name in ("kit/CON", "kit/./a", "kit/../a", "kit/x:y", "kit/a//b",
                     "kit/LICENSES/sdl3.TXT", "kit/licenses", "kit/SDL3.dll/extra"):
        bad = make_zip(tmp / "bad.zip", {**nested, bad_name: b"bad"})
        run_fail([*gpu_cmd, str(bad)], bad_name)
    for ext, pack in (("zip", make_zip), ("tgz", make_tar)):
        shadow = pack(tmp / f"shadow.{ext}", {"doc": b"bad", **gpu_entries})
        run_fail([*gpu_cmd, str(shadow)], f"{ext} parent is file")
        oversized = pack(tmp / f"large.{ext}", {**gpu_entries, "licenses/tomlc17.txt": b"x" * (1024**2 + 1)})
        run_fail([*gpu_cmd, str(oversized)], f"{ext} oversize")
        broken = pack(tmp / f"broken.{ext}", gpu_entries)
        broken.write_bytes(broken.read_bytes()[:-5])
        run_fail([*gpu_cmd, str(broken)], f"{ext} truncated")


def main() -> int:
    lics = {p.name: p.read_bytes() for p in (REPO / "third_party/licenses").glob("*.txt")}
    ofl = (REPO / "assets/editor/OFL.txt").read_bytes()
    with tempfile.TemporaryDirectory(prefix="mathot_lic_audit_") as tmp_str:
        tmp = Path(tmp_str)
        test_repo_audit(tmp)
        test_sdk_packages(tmp, lics)
        test_real_packagers(tmp, lics, ofl)
    print("LICENSE_AUDIT_TEST_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
