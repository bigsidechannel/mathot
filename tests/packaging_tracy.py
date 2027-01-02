"""D7.9: paketle-windows-editor.py, paketle-uygulamalar.sh ve tracy-kontrol.py regresyonu."""
import hashlib
import importlib.util
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "scripts"))
from engine_package_list import write_sdk_fixture  # noqa: E402
WIN_PACK = REPO / "scripts" / "paketle-windows-editor.py"
LINUX_PACK = REPO / "scripts" / "paketle-uygulamalar.sh"
TRACY_CHECK = REPO / "scripts" / "tracy-kontrol.py"
REPO_VERSION = (REPO / "VERSION").read_text(encoding="utf-8").strip()


def make_pe_bytes(payload: bytes = b"mathot-pe") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def make_elf_bytes(payload: bytes = b"mathot-elf") -> bytes:
    return b"\x7fELF\x02\x01\x01" + bytes(57) + payload


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as fp:
        for chunk in iter(lambda: fp.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    result: dict[str, bytes] = {}
    for item in sorted(root.rglob("*")):
        rel = item.relative_to(root).as_posix()
        if item.is_symlink():
            result[f"SYM:{rel}"] = os.readlink(item).encode("utf-8", errors="surrogateescape")
        elif item.is_file():
            result[f"FILE:{rel}"] = item.read_bytes()
        elif item.is_dir():
            result[f"DIR:{rel}"] = b""
    return result


def run_expect_fail(cmd: list[str], label: str, *, expect_text: str | None = None) -> str:
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=20)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined or "Traceback" in combined:
        raise AssertionError(f"{label} beklenen biçimde reddedilmedi (rc={res.returncode}):\n{combined}")
    if expect_text is not None and expect_text not in res.stderr:
        raise AssertionError(f"{label} stderr içinde {expect_text!r} bekleniyordu:\n{res.stderr}")
    return combined


def write_exec(path: Path, data: bytes) -> None:
    path.write_bytes(data)
    path.chmod(0o755)


def test_windows_packager(tmp: Path) -> None:
    syn_root = tmp / "win_root"
    (syn_root / "assets" / "editor").mkdir(parents=True)
    (syn_root / "third_party" / "licenses").mkdir(parents=True)
    (syn_root / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (syn_root / "assets" / "editor" / "icon.bin").write_bytes(b"ICON")
    (syn_root / "assets" / "editor" / "OFL.txt").write_text("OFL\n", encoding="utf-8")
    (syn_root / "third_party" / "README.md").write_text("# Third Party\n", encoding="utf-8")
    for lf in ("tomlc17.txt", "stb_image.txt", "stb_truetype.txt", "miniaudio.txt", "SDL3.txt", "Tracy.txt"):
        (syn_root / "third_party" / "licenses" / lf).write_text(f"{lf} license\n", encoding="utf-8")
    (syn_root / "LICENSE").write_text("MIT\n", encoding="utf-8")

    cross = tmp / "cross"
    cross.mkdir()
    (cross / "mathot-editor.exe").write_bytes(make_pe_bytes(b"editor"))
    (cross / "mathot-player.exe").write_bytes(make_pe_bytes(b"player"))
    write_sdk_fixture(cross / "sdk")
    sdl_dll = tmp / "SDL3.dll"
    sdl_dll.write_bytes(make_pe_bytes(b"sdl3"))

    out_dir = tmp / "win_out"
    pkg_name = "mathot-1.43.0-Apps-Windows-x86_64"
    keep_dir = out_dir / pkg_name
    keep_dir.mkdir(parents=True)
    keep_file = keep_dir / "keep.txt"
    keep_file.write_text("kullanici-dosyasi\n", encoding="utf-8")

    ok = subprocess.run(
        [
            sys.executable, str(WIN_PACK),
            "--cross-dir", str(cross),
            "--sdl-dll", str(sdl_dll),
            "--out", str(out_dir),
            "--root", str(syn_root),
        ],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if "WIN_EDITOR_APP_OK" not in ok.stdout:
        raise AssertionError(f"WIN_EDITOR_APP_OK eksik:\n{ok.stdout}\n{ok.stderr}")
    if keep_file.read_text(encoding="utf-8") != "kullanici-dosyasi\n":
        raise AssertionError("Mevcut açılmış klasör korunmadı.")

    archive = out_dir / f"{pkg_name}.zip"
    sha_file = out_dir / f"{pkg_name}.zip.sha256"
    expected_sha = f"{sha256_file(archive)}  {archive.name}\n"
    if sha_file.read_text(encoding="utf-8") != expected_sha:
        raise AssertionError("Windows ZIP SHA-256 dosyası uyuşmuyor.")

    with zipfile.ZipFile(archive, "r") as zf:
        if zf.testzip() is not None:
            raise AssertionError("Windows ZIP bütünlük testi başarısız.")
        names = set(zf.namelist())
        for rel in (
            "editor.bat",
            "mathot-editor.exe",
            "mathot-player.exe",
            "SDL3.dll",
            "VERSION.txt",
            "LICENSES/third_party.md",
            "LICENSES/licenses/tomlc17.txt",
            "LICENSES/licenses/stb_image.txt",
            "LICENSES/licenses/stb_truetype.txt",
            "LICENSES/licenses/miniaudio.txt",
            "LICENSES/licenses/SDL3.txt",
            "LICENSES/licenses/OFL.txt",
            "LICENSES/LICENSE",
            "editor-data/icon.bin",
            "README.txt",
            "sdk/include/mathot/mathot.h",
            "sdk/lib/libmathot.a",
            "sdk/lib/cmake/mathot/mathotTargets.cmake",
            "sdk/share/mathot/consumer/main.c",
        ):
            if f"{pkg_name}/{rel}" not in names:
                raise AssertionError(f"ZIP içinde eksik öğe: {rel}")
        if f"{pkg_name}/LICENSES/licenses/Tracy.txt" in names:
            raise AssertionError("Release Windows ZIP içinde Tracy.txt olmamalı.")
        leaked = [name for name in names if name.rsplit("/", 1)[-1] in {"mathot-arcade.exe", "gpu-test.cmd", "CTestTestfile.cmake"}]
        if leaked:
            raise AssertionError(f"Windows ZIP içine yasak öğe girmiş: {leaked}")
        bat = zf.read(f"{pkg_name}/editor.bat")
        if b"\r\r\n" in bat or b"\n" in bat.replace(b"\r\n", b""):
            raise AssertionError(f"editor.bat CRLF biçimi bozuk: {bat!r}")
        ver_txt = zf.read(f"{pkg_name}/VERSION.txt").decode("utf-8")
        if "mathot=1.43.0" not in ver_txt:
            raise AssertionError(f"VERSION.txt hatalı: {ver_txt!r}")

    saved = snapshot(out_dir)

    # Boş/boşluklu argümanlar ve fazla konumsal argüman
    for bad_flag, bad_val in (
        ("--cross-dir", ""),
        ("--cross-dir", "   "),
        ("--sdl-dll", ""),
        ("--sdl-dll", "   "),
        ("--out", ""),
        ("--out", "   "),
    ):
        vals = {"--cross-dir": str(cross), "--sdl-dll": str(sdl_dll), "--out": str(out_dir)}
        vals[bad_flag] = bad_val
        run_expect_fail(
            [
                sys.executable, str(WIN_PACK),
                "--cross-dir", vals["--cross-dir"],
                "--sdl-dll", vals["--sdl-dll"],
                "--out", vals["--out"],
                "--root", str(syn_root),
            ],
            f"win {bad_flag}={bad_val!r}",
        )
    run_expect_fail(
        [
            sys.executable, str(WIN_PACK),
            "--cross-dir", str(cross), "--sdl-dll", str(sdl_dll),
            "--out", str(out_dir), "--root", str(syn_root), "extra",
        ],
        "win extra positional",
    )

    # Eksik, boş, PE olmayan, sembolik bağlantı ve kopya ikililer
    bad_cross = tmp / "win_bad_cross"
    bad_cross.mkdir()
    (bad_cross / "mathot-editor.exe").write_bytes(make_pe_bytes(b"editor"))
    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(bad_cross),
         "--sdl-dll", str(sdl_dll), "--out", str(out_dir), "--root", str(syn_root)],
        "win missing player",
    )

    zero_cross = tmp / "win_zero_cross"
    zero_cross.mkdir()
    (zero_cross / "mathot-editor.exe").write_bytes(b"")
    (zero_cross / "mathot-player.exe").write_bytes(make_pe_bytes(b"player"))
    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(zero_cross),
         "--sdl-dll", str(sdl_dll), "--out", str(out_dir), "--root", str(syn_root)],
        "win zero editor",
    )

    elf_dll = tmp / "bad_sdl.dll"
    elf_dll.write_bytes(make_elf_bytes())
    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(cross),
         "--sdl-dll", str(elf_dll), "--out", str(out_dir), "--root", str(syn_root)],
        "win non-PE SDL3.dll",
    )

    sym_cross = tmp / "win_sym_cross"
    sym_cross.mkdir()
    (sym_cross / "mathot-editor.exe").symlink_to(cross / "mathot-editor.exe")
    (sym_cross / "mathot-player.exe").write_bytes(make_pe_bytes(b"player"))
    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(sym_cross),
         "--sdl-dll", str(sdl_dll), "--out", str(out_dir), "--root", str(syn_root)],
        "win symlink editor.exe",
    )

    sym_dll = tmp / "sym_sdl.dll"
    sym_dll.symlink_to(sdl_dll)
    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(cross),
         "--sdl-dll", str(sym_dll), "--out", str(out_dir), "--root", str(syn_root)],
        "win symlink SDL3.dll",
    )

    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(cross),
         "--sdl-dll", str(cross / "mathot-editor.exe"),
         "--out", str(out_dir), "--root", str(syn_root)],
        "win duplicate binary",
    )

    # Bozuk VERSION, assets/editor içinde sembolik bağlantı, eksik third_party ve sembolik LICENSE
    for label, mutate in (
        ("bad VERSION traversal", lambda r: (r / "VERSION").write_text("../1.0.0\n", encoding="utf-8")),
        ("empty VERSION", lambda r: (r / "VERSION").write_text("  \n", encoding="utf-8")),
        ("symlink in assets/editor", lambda r: (r / "assets" / "editor" / "link.bin").symlink_to(sdl_dll)),
        ("missing third_party README", lambda r: (r / "third_party" / "README.md").unlink()),
        ("missing tomlc17 license", lambda r: (r / "third_party" / "licenses" / "tomlc17.txt").unlink()),
        ("symlink tomlc17 license", lambda r: ((r / "third_party" / "licenses" / "tomlc17.txt").unlink(), (r / "third_party" / "licenses" / "tomlc17.txt").symlink_to(sdl_dll))),
        ("symlink LICENSE", lambda r: ((r / "LICENSE").unlink(), (r / "LICENSE").symlink_to(sdl_dll))),
    ):
        mroot = tmp / f"win_mut_{label.replace(' ', '_')}"
        shutil.copytree(syn_root, mroot)
        mutate(mroot)
        run_expect_fail(
            [sys.executable, str(WIN_PACK), "--cross-dir", str(cross),
             "--sdl-dll", str(sdl_dll), "--out", str(out_dir), "--root", str(mroot)],
            f"win {label}",
        )

    if snapshot(out_dir) != saved:
        raise AssertionError("Başarısız Windows paketlemelerinden sonra çıktı dizini değişti!")

    # --out normal dosyaya işaret ediyorsa dosya korunmalı
    out_file = tmp / "win_out_file"
    out_file.write_bytes(b"koru-beni")
    run_expect_fail(
        [sys.executable, str(WIN_PACK), "--cross-dir", str(cross),
         "--sdl-dll", str(sdl_dll), "--out", str(out_file), "--root", str(syn_root)],
        "win --out is regular file",
    )
    if out_file.read_bytes() != b"koru-beni":
        raise AssertionError("Windows paketleyici --out dosyasını değiştirdi.")

    # Hedef .zip ve .sha256 klasör veya sembolik bağlantıysa reddedilmeli
    for name in (f"{pkg_name}.zip", f"{pkg_name}.zip.sha256"):
        for kind in ("dir", "symlink"):
            target_out = tmp / f"win_bad_target_{name}_{kind}"
            target_out.mkdir()
            target = target_out / name
            if kind == "dir":
                target.mkdir()
            else:
                target.symlink_to(out_file)
            before = snapshot(target_out)
            run_expect_fail(
                [sys.executable, str(WIN_PACK), "--cross-dir", str(cross),
                 "--sdl-dll", str(sdl_dll), "--out", str(target_out), "--root", str(syn_root)],
                f"win target {name} {kind}",
            )
            if snapshot(target_out) != before:
                raise AssertionError(f"win target {name} {kind} bozuldu.")


def test_linux_packager(tmp: Path) -> None:
    real_build = tmp / "linux_build"
    real_build.mkdir()
    for app in ("mathot-editor", "mathot-player", "mathot-arcade"):
        write_exec(real_build / app, make_elf_bytes(app.encode("utf-8")))
    (real_build / "editor-data").mkdir()
    (real_build / "editor-data" / "font.bin").write_bytes(b"FONT")
    write_sdk_fixture(real_build / "sdk")

    dist = tmp / "linux_dist"
    pkg_name = f"mathot-{REPO_VERSION}-Apps-Linux-x86_64"
    archive = dist / f"{pkg_name}.tar.gz"
    sha_file = dist / f"{pkg_name}.tar.gz.sha256"

    subprocess.run(["bash", str(LINUX_PACK), str(real_build), str(dist)], check=True, timeout=20)
    expected_sha = f"{sha256_file(archive)}  {archive.name}\n"
    if sha_file.read_text(encoding="utf-8") != expected_sha:
        raise AssertionError("Linux arşiv SHA-256 uyuşmuyor.")

    with tarfile.open(archive, "r:gz") as tf:
        members = {m.name: m for m in tf.getmembers()}
        for rel in (
            "editor.sh",
            "mathot-editor",
            "mathot-player",
            "sdk/include/mathot/mathot.h",
            "sdk/lib/libmathot.a",
            "sdk/share/mathot/consumer/main.c",
            "editor-data/font.bin",
            "VERSION.txt",
            "README.txt",
            "LICENSES/third_party.md",
            "LICENSES/licenses/tomlc17.txt",
            "LICENSES/licenses/stb_image.txt",
            "LICENSES/licenses/stb_truetype.txt",
            "LICENSES/licenses/miniaudio.txt",
        ):
            key = f"{pkg_name}/{rel}"
            if key not in members or not members[key].isfile():
                raise AssertionError(f"Linux arşivinde eksik/dosya değil: {rel}")
        for forbidden in ("LICENSES/licenses/Tracy.txt", "LICENSES/licenses/SDL3.txt"):
            if f"{pkg_name}/{forbidden}" in members:
                raise AssertionError(f"Linux arşivinde olmaması gereken lisans: {forbidden}")
        for app in ("editor.sh", "mathot-editor", "mathot-player"):
            if not (members[f"{pkg_name}/{app}"].mode & stat.S_IXUSR):
                raise AssertionError(f"Çalıştırma izni eksik: {app}")
        if f"{pkg_name}/mathot-arcade" in members:
            raise AssertionError("Linux motor paketinde mathot-arcade olmamalı.")
        if (REPO / "LICENSE").exists() and f"{pkg_name}/LICENSES/LICENSE" not in members:
            raise AssertionError("LICENSE Linux arşivinde eksik.")

    # Sembolik bağlantılı derleme girdileri (studyo-teslim.py uyumluluğu): gerçek dosya olarak paketlenmeli
    sym_build = tmp / "linux_sym_build"
    sym_build.mkdir()
    for app in ("mathot-editor",):
        (sym_build / app).symlink_to(real_build / app)
    write_exec(sym_build / "mathot-player", make_elf_bytes(b"player"))
    (sym_build / "editor-data").symlink_to(real_build / "editor-data")
    (sym_build / "sdk").symlink_to(real_build / "sdk")

    sym_dist = tmp / "linux_sym_dist"
    subprocess.run(["bash", str(LINUX_PACK), str(sym_build), str(sym_dist)], check=True, timeout=20)
    with tarfile.open(sym_dist / f"{pkg_name}.tar.gz", "r:gz") as tf:
        for m in tf.getmembers():
            if m.issym() or m.islnk():
                raise AssertionError(f"Linux arşivine sembolik bağlantı sızdı: {m.name}")
        if f"{pkg_name}/editor-data/font.bin" not in tf.getnames():
            raise AssertionError("Sembolik bağlı editor-data içeriği arşivde yok.")

    saved = snapshot(dist)

    # Geçersiz argümanlar
    run_expect_fail(["bash", str(LINUX_PACK), "", str(dist)], "linux empty build arg")
    run_expect_fail(["bash", str(LINUX_PACK), "   ", str(dist)], "linux whitespace build arg")
    run_expect_fail(["bash", str(LINUX_PACK), str(real_build), ""], "linux empty out arg")
    run_expect_fail(["bash", str(LINUX_PACK), str(real_build), "   "], "linux whitespace out arg")
    run_expect_fail(["bash", str(LINUX_PACK), "--bad", str(dist)], "linux option build arg")
    run_expect_fail(["bash", str(LINUX_PACK), str(real_build), "--bad"], "linux option out arg")
    run_expect_fail(["bash", str(LINUX_PACK), str(real_build), str(dist), "extra"], "linux 3 args")
    run_expect_fail(["bash", str(LINUX_PACK), str(tmp / "nonexistent"), str(dist)], "linux missing build dir")

    # Eksik ve çalıştırılamaz mathot-player (studyo-teslim.py stderr sözleşmesi)
    inc = tmp / "linux_incomplete"
    inc.mkdir()
    for name in ("mathot-editor", "mathot-arcade", "editor-data"):
        (inc / name).symlink_to(real_build / name)
    run_expect_fail(
        ["bash", str(LINUX_PACK), str(inc), str(dist)],
        "linux missing player",
        expect_text="mathot-player",
    )
    (inc / "mathot-player").write_bytes(make_elf_bytes(b"p"))
    (inc / "mathot-player").chmod(0o644)
    run_expect_fail(
        ["bash", str(LINUX_PACK), str(inc), str(dist)],
        "linux non-exec player",
        expect_text="mathot-player",
    )

    # ELF olmayan çalıştırılabilir dosyalar (kabuk betiği / PE .exe)
    for label, content in (("shell script", b"#!/bin/sh\necho hi\n"), ("PE exe", make_pe_bytes())):
        bad_elf = tmp / f"linux_bad_elf_{label.replace(' ', '_')}"
        shutil.copytree(real_build, bad_elf)
        write_exec(bad_elf / "mathot-editor", content)
        run_expect_fail(["bash", str(LINUX_PACK), str(bad_elf), str(dist)], f"linux {label}")

    # Eksik, boş ve kırık sembolik bağlantılı editor-data
    no_data = tmp / "linux_no_data"
    shutil.copytree(real_build, no_data)
    shutil.rmtree(no_data / "editor-data")
    run_expect_fail(["bash", str(LINUX_PACK), str(no_data), str(dist)], "linux missing editor-data")

    empty_data = tmp / "linux_empty_data"
    shutil.copytree(real_build, empty_data)
    (empty_data / "editor-data" / "font.bin").unlink()
    run_expect_fail(["bash", str(LINUX_PACK), str(empty_data), str(dist)], "linux empty editor-data")

    broken_data = tmp / "linux_broken_data"
    shutil.copytree(real_build, broken_data)
    (broken_data / "editor-data" / "dangling").symlink_to(tmp / "olmayan_dosya")
    run_expect_fail(["bash", str(LINUX_PACK), str(broken_data), str(dist)], "linux broken symlink in editor-data")

    if snapshot(dist) != saved:
        raise AssertionError("Başarısız Linux paketlemelerinden sonra çıktı dizini değişti!")

    # OUT_DIR normal dosyaya işaret ediyorsa dosya korunmalı
    out_file = tmp / "linux_out_file"
    out_file.write_bytes(b"dosyayi-koru")
    run_expect_fail(["bash", str(LINUX_PACK), str(real_build), str(out_file)], "linux out is file")
    if out_file.read_bytes() != b"dosyayi-koru":
        raise AssertionError("Linux paketleyici çıktı dosyasını değiştirdi.")

    # Hedef arşiv veya .sha256 klasör/sembolik bağlantıysa reddedilmeli
    for name in (f"{pkg_name}.tar.gz", f"{pkg_name}.tar.gz.sha256"):
        for kind in ("dir", "symlink"):
            tdist = tmp / f"linux_bad_target_{name}_{kind}"
            tdist.mkdir()
            target = tdist / name
            if kind == "dir":
                target.mkdir()
            else:
                target.symlink_to(out_file)
            before = snapshot(tdist)
            run_expect_fail(["bash", str(LINUX_PACK), str(real_build), str(tdist)], f"linux {name} {kind}")
            if snapshot(tdist) != before:
                raise AssertionError(f"linux {name} {kind} bozuldu.")


def test_tracy_checker(tmp: Path) -> None:
    # İçe aktarma sırasında CLI çalışmamalı
    spec = importlib.util.spec_from_file_location("tracy_kontrol", TRACY_CHECK)
    mod = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(mod)

    header = "name,src_file,src_line,ns_since_start,exec_time_ns,thread,value\n"
    valid_csv = tmp / "valid.csv"
    valid_csv.write_text(
        header
        + "mathot CPU frame,examples/scenes.c,10,100,-1,1,\n"
        + "mathot CPU frame,examples/scenes.c,10,1000,5000000,1,\n"
        + "mathot CPU frame,examples/scenes.c,10,6000,8000000,1,\n"
        + "mathot CPU frame,examples/scenes.c,10,14000,10000000,1,\n"
        + "other zone,examples/scenes.c,20,15000,200,1,\n"
        + "mathot FPS,,,1000,,,200.0\n"
        + "mathot FPS,,,6000,,,125.0\n"
        + "mathot FPS,,,14000,,,100.0\n"
        + "mathot frame ms,,,1000,,,5.0\n"
        + "mathot frame ms,,,6000,,,8.0\n"
        + "mathot frame ms,,,14000,,,10.0\n"
        + "mathot draw calls,,,1000,,,2\n"
        + "mathot draw calls,,,6000,,,2\n"
        + "mathot draw calls,,,14000,,,2\n",
        encoding="utf-8",
    )
    stats = mod.inspect_tracy_csv(valid_csv)
    if stats["zones"] != 3 or stats["partial_zones"] != 1 or stats["samples"] != 3:
        raise AssertionError(f"Beklenmeyen tracy istatistikleri: {stats}")

    ok = subprocess.run(
        [sys.executable, str(TRACY_CHECK), str(valid_csv)],
        capture_output=True, text=True, check=True, timeout=20,
    )
    expected_line = "3 CPU bölgesi, 3 ölçüm, ortanca 8.000 ms, 125.00 FPS, her karede 2 çizim."
    if expected_line not in ok.stdout:
        raise AssertionError(f"Tracy özeti beklenen değil:\n{ok.stdout}\n{ok.stderr}")

    # CLI argüman/dosya hataları
    run_expect_fail([sys.executable, str(TRACY_CHECK)], "tracy missing arg")
    run_expect_fail([sys.executable, str(TRACY_CHECK), str(valid_csv), "extra"], "tracy extra arg")
    run_expect_fail([sys.executable, str(TRACY_CHECK), ""], "tracy empty path")
    run_expect_fail([sys.executable, str(TRACY_CHECK), str(tmp / "yok.csv")], "tracy nonexistent")
    run_expect_fail([sys.executable, str(TRACY_CHECK), str(tmp)], "tracy directory")

    bad_cases: list[tuple[str, bytes]] = [
        ("empty file", b""),
        ("invalid utf8", b"\xff\xfe"),
        ("nul byte", (header + "mathot CPU frame,,,0,10,1,\x00\n").encode("utf-8")),
        ("missing value/exec cols", b"name,src_file,src_line,total_ns,counts\nmathot CPU frame,a.c,1,100,1\n"),
        ("duplicate header", b"name,value,exec_time_ns,name\nmathot CPU frame,,10,x\n"),
        ("empty header col", b"name,,exec_time_ns,value\nmathot CPU frame,,10,\n"),
        ("header only", header.encode("utf-8")),
        ("blank line", (header + "\nmathot CPU frame,,,0,10,1,\n").encode("utf-8")),
        ("truncated row", (header + "mathot CPU frame,,,0,10\n").encode("utf-8")),
        ("extra comma row", (header + "mathot CPU frame,,,0,10,1,,extra\n").encode("utf-8")),
        ("plot NaN", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,NaN\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("plot Inf", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,Inf\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("plot -Inf", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,-Inf\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("plot non-numeric", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,abc\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("plot empty val", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("plot with exec_time_ns", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,99,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("float ns_since_start", (header + "mathot CPU frame,,,12.3,10,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("decreasing ns_since_start", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,20,,,100\nmathot FPS,,,10,,,100\nmathot frame ms,,,10,,,10\nmathot frame ms,,,20,,,10\nmathot draw calls,,,10,,,2\nmathot draw calls,,,20,,,2\n").encode("utf-8")),
        ("zone empty exec_time_ns", (header + "mathot CPU frame,,,0,,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("zone float exec_time_ns", (header + "mathot CPU frame,,,0,1.5,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("zone alpha exec_time_ns", (header + "mathot CPU frame,,,0,abc,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("zero positive zones", (header + "mathot CPU frame,,,0,-1,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("too many partial zones", (header + "mathot CPU frame,,,0,0,1,\nmathot CPU frame,,,1,-1,1,\nmathot CPU frame,,,2,-2,1,\nmathot CPU frame,,,3,10,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("mismatched series", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,100\nmathot FPS,,,2,,,100\nmathot frame ms,,,1,,,10\nmathot frame ms,,,2,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("draw calls 3", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,3\n").encode("utf-8")),
        ("draw calls 2.5", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2.5\n").encode("utf-8")),
        ("ms <= 0", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,100\nmathot frame ms,,,1,,,0\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
        ("inconsistent ms*FPS", (header + "mathot CPU frame,,,0,10,1,\nmathot FPS,,,1,,,120\nmathot frame ms,,,1,,,10\nmathot draw calls,,,1,,,2\n").encode("utf-8")),
    ]

    for idx, (label, raw) in enumerate(bad_cases):
        bad_file = tmp / f"bad_{idx}.csv"
        bad_file.write_bytes(raw)
        run_expect_fail([sys.executable, str(TRACY_CHECK), str(bad_file)], f"tracy {label}")


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str)
        test_windows_packager(tmp)
        test_linux_packager(tmp)
        test_tracy_checker(tmp)
    print("PACKAGING_TRACY_D79_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
