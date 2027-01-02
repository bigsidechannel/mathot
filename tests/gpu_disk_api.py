"""D7.10: gpu-paketi.py, windows-test-diski.sh ve api-belgesi.py regresyonu."""
import importlib.util
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile

sys.dont_write_bytecode = True
REPO = Path(__file__).resolve().parents[1]
GPU_PACK = REPO / "scripts" / "gpu-paketi.py"
DISK_SCRIPT = REPO / "scripts" / "windows-test-diski.sh"
API_TOOL = REPO / "scripts" / "api-belgesi.py"

EXPECTED_TESTS = sorted([
    "renderer.device", "renderer.window_config", "renderer.texture", "renderer.shader", "renderer.sprites",
    "renderer.render_target", "renderer.lines", "renderer.curves", "ui.ui_text",
    "renderer.resize", "renderer.present", "example.sprites", "scene.pixels",
    "resources.pixels", "example.media", "example.scenes",
])
COMMIT_A = "a" * 40
COMMIT_B = "b" * 40


def make_pe_bytes(payload: bytes = b"mathot-pe") -> bytes:
    header = bytearray(0x40)
    header[0:2] = b"MZ"
    struct.pack_into("<I", header, 0x3C, 0x40)
    coff = b"PE\x00\x00" + struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, 0, 0)
    return bytes(header) + coff + payload


def make_elf_bytes(payload: bytes = b"mathot-elf") -> bytes:
    return b"\x7fELF\x02\x01\x01" + bytes(57) + payload


def write_exec(path: Path, text: str) -> None:
    path.write_text(text, encoding="utf-8")
    path.chmod(0o755)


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


def run_expect_fail(
    cmd: list[str], label: str, *, env: dict[str, str] | None = None, cwd: Path | None = None
) -> str:
    res = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, timeout=20)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined or "Traceback" in combined:
        raise AssertionError(
            f"{label} beklenen biçimde reddedilmedi (rc={res.returncode}):\n{combined}"
        )
    return combined


def make_cmake_zip(path: Path, ctest_bytes: bytes, *, include_license: bool = True) -> None:
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("cmake-4.2.3/bin/ctest.exe", ctest_bytes)
        if include_license:
            zf.writestr("cmake-4.2.3/doc/cmake/LICENSE.rst", "CMake License\n")


def test_gpu_packager(tmp: Path) -> None:
    spec = importlib.util.spec_from_file_location("gpu_paketi", GPU_PACK)
    mod = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(mod)

    syn_root = tmp / "gpu_root"
    (syn_root / "tests" / "fixtures").mkdir(parents=True)
    (syn_root / "docs").mkdir(parents=True)
    (syn_root / "scripts").mkdir(parents=True)
    (syn_root / "tools").mkdir(parents=True)
    (syn_root / "third_party" / "licenses").mkdir(parents=True)
    (syn_root / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (syn_root / "docs" / "WINDOWS_GPU.md").write_text("# GPU\n", encoding="utf-8")
    (syn_root / "scripts" / "gpu-test.cmd").write_text("@echo off\necho ok\n", encoding="ascii")
    shutil.copy2(REPO / "tools" / "pack.py", syn_root / "tools" / "pack.py")
    (syn_root / "third_party" / "licenses" / "stb.txt").write_text("MIT\n", encoding="utf-8")
    (syn_root / "tests" / "fixtures" / "sample.bin").write_bytes(b"FIX")

    git_env = {
        **os.environ,
        "GIT_AUTHOR_NAME": "Test",
        "GIT_AUTHOR_EMAIL": "t@example.invalid",
        "GIT_COMMITTER_NAME": "Test",
        "GIT_COMMITTER_EMAIL": "t@example.invalid",
    }
    subprocess.run(["git", "init", "-q"], cwd=syn_root, env=git_env, check=True)
    subprocess.run(["git", "add", "."], cwd=syn_root, env=git_env, check=True)
    subprocess.run(
        ["git", "-c", "commit.gpgsign=false", "commit", "-q", "-m", "init"],
        cwd=syn_root, env=git_env, check=True,
    )

    work = tmp / "gpu_work"
    cross = work / "cross"
    llvm = work / "llvm"
    headers = work / "headers"
    sdl_lib = work / "SDL3-3.4.22" / "lib" / "x64"
    (llvm / "bin").mkdir(parents=True)
    (headers / "LICENSES").mkdir(parents=True)
    sdl_lib.mkdir(parents=True)
    cross.mkdir(parents=True)

    (llvm / "LICENSE.TXT").write_text("LLVM\n", encoding="utf-8")
    write_exec(llvm / "bin" / "clang-wrapper", "#!/bin/sh\necho 21.1.0\n")
    (llvm / "bin" / "x86_64-w64-mingw32-clang").symlink_to("clang-wrapper")
    (headers / "LICENSE.md").write_text("Vulkan\n", encoding="utf-8")
    (headers / "LICENSES" / "Apache-2.0.txt").write_text("Apache\n", encoding="utf-8")
    (sdl_lib / "SDL3.dll").write_bytes(make_pe_bytes(b"sdl"))
    (work / "SDL3-3.4.22" / "LICENSE.txt").write_text("SDL3\n", encoding="utf-8")
    (work / "vulkan-1.def").write_text("EXPORTS\nvkCreateInstance\n", encoding="utf-8")
    make_cmake_zip(work / "cmake.zip", make_pe_bytes(b"ctest"))
    (cross / "CTestTestfile.cmake").write_text("# stub\n", encoding="utf-8")

    # Tüm benzersiz ikilileri üret
    fixtures_resolved = (syn_root / "tests" / "fixtures").resolve()
    cross_resolved = cross.resolve()
    manifest_tests = []
    for name in EXPECTED_TESTS:
        exe_name = "window_test.exe" if name in ("renderer.resize", "renderer.present") else f"{name.replace('.', '_')}.exe"
        exe_path = cross_resolved / exe_name
        if not exe_path.exists():
            exe_path.write_bytes(make_pe_bytes(exe_name.encode("utf-8")))
        if name == "example.media":
            cmd = ["python3", "tests/package.py", "pkg.exe", str(exe_path)]
        elif name in ("renderer.device", "renderer.window_config"):
            cmd = [str(exe_path)]
        else:
            cmd = [str(exe_path), str(fixtures_resolved), "--gpu"]
        manifest_tests.append({
            "name": name,
            "command": cmd,
            "properties": [
                {"name": "TIMEOUT", "value": 30.0},
                {"name": "FAIL_REGULAR_EXPRESSION", "value": ["VUID-|Validation Error|SYNC-HAZARD"]},
            ],
        })

    stub_bin = tmp / "gpu_stub_bin"
    stub_bin.mkdir()
    ctest_stub = stub_bin / "ctest"
    write_exec(
        ctest_stub,
        """#!/usr/bin/env python3
import json, os, sys
tests = json.loads(os.environ["FAKE_CTEST_JSON"])
print(json.dumps({"tests": tests}))
""",
    )
    base_env = {
        **os.environ,
        "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}",
        "FAKE_CTEST_JSON": json.dumps(manifest_tests),
    }

    # --check-list geçerli
    ok_list = subprocess.run(
        [sys.executable, str(GPU_PACK), "--check-list", str(cross)],
        env=base_env, capture_output=True, text=True, check=True, timeout=20,
    )
    if f"GPU test listesi doğrulandı ({len(EXPECTED_TESTS)} test)." not in ok_list.stdout:
        raise AssertionError(f"Beklenmeyen --check-list çıktısı: {ok_list.stdout}")

    # --check-list hataları
    no_cmake_dir = tmp / "gpu_no_cmake"
    no_cmake_dir.mkdir()
    run_expect_fail([sys.executable, str(GPU_PACK), "--check-list", str(no_cmake_dir)], "missing CTestTestfile", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), "--check-list", str(tmp / "olmayan")], "nonexistent check-list", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), "--check-list", str(syn_root / "VERSION")], "file check-list", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), "--check-list", ""], "empty check-list", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), "--check-list", str(cross), "extra"], "extra check-list arg", env=base_env)

    missing_one = [t for t in manifest_tests if t["name"] != "renderer.window_config"]
    extra_one = manifest_tests + [{**manifest_tests[0], "name": "extra.gpu"}]
    dup_one = manifest_tests + [manifest_tests[0]]
    bad_re = [dict(t) for t in manifest_tests]
    bad_re[0] = {
        **bad_re[0],
        "properties": [
            {"name": "TIMEOUT", "value": 30.0},
            {"name": "FAIL_REGULAR_EXPRESSION", "value": ['bad"quote']},
        ],
    }
    for label, payload in (
        ("missing gpu test", missing_one),
        ("extra gpu test", extra_one),
        ("duplicate gpu test", dup_one),
        ("unsafe fail regex", bad_re),
    ):
        run_expect_fail(
            [sys.executable, str(GPU_PACK), "--check-list", str(cross)],
            label,
            env={**base_env, "FAKE_CTEST_JSON": json.dumps(payload)},
        )

    # Geçerli tam paketleme
    subprocess.run(
        [
            sys.executable, str(GPU_PACK),
            str(llvm), str(headers),
            "--work-dir", str(work), "--root", str(syn_root),
        ],
        env=base_env, capture_output=True, text=True, check=True, timeout=20,
    )
    out_zip = work / "mathot-windows-gpu.zip"
    with zipfile.ZipFile(out_zip, "r") as zf:
        if zf.testzip() is not None:
            raise AssertionError("mathot-windows-gpu.zip bozuk.")
        names = set(zf.namelist())
        for req in (
            "CTestTestfile.cmake", "fixtures.pak", "gpu-test.cmd", "WINDOWS_GPU.md",
            "VERSION", "COMMIT", "COMPILER", "SDL3.dll", "bin/ctest.exe",
            "doc/cmake/LICENSE.rst",
        ):
            if req not in names:
                raise AssertionError(f"GPU paketinde eksik: {req}")
        cmd_bytes = zf.read("gpu-test.cmd")
        if b"\r\r\n" in cmd_bytes or b"\n" in cmd_bytes.replace(b"\r\n", b""):
            raise AssertionError(f"gpu-test.cmd CRLF bozuk: {cmd_bytes!r}")
        if b"Clang 21.1.0" not in zf.read("COMPILER"):
            raise AssertionError("COMPILER çıktısı beklenmeyen.")
        if b"sample.bin" not in zf.read("fixtures.pak"):
            raise AssertionError("fixtures.pak içeriği eksik.")

    saved = snapshot(work)

    # Argüman hataları
    run_expect_fail([sys.executable, str(GPU_PACK)], "gpu no args", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), str(llvm)], "gpu 1 arg", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), str(llvm), str(headers), "extra"], "gpu 3 args", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), "", str(headers), "--work-dir", str(work), "--root", str(syn_root)], "gpu empty llvm", env=base_env)
    run_expect_fail([sys.executable, str(GPU_PACK), str(llvm), "   ", "--work-dir", str(work), "--root", str(syn_root)], "gpu whitespace headers", env=base_env)

    # Sembolik bağlantı reddi (llvm, headers, cross, fixtures, headers/LICENSES, dışa kaçan clang)
    sym_llvm = tmp / "sym_llvm"
    sym_llvm.symlink_to(llvm)
    run_expect_fail([sys.executable, str(GPU_PACK), str(sym_llvm), str(headers), "--work-dir", str(work), "--root", str(syn_root)], "gpu sym llvm", env=base_env)
    sym_hdr = tmp / "sym_hdr"
    sym_hdr.symlink_to(headers)
    run_expect_fail([sys.executable, str(GPU_PACK), str(llvm), str(sym_hdr), "--work-dir", str(work), "--root", str(syn_root)], "gpu sym headers", env=base_env)

    if snapshot(work) != saved:
        raise AssertionError("Başarısız GPU paketlemesinden sonra work değişti!")

    # İzole mutasyonlu kopyalar
    def clone_work(tag: str) -> Path:
        dst = tmp / f"gpu_mut_{tag}"
        shutil.copytree(work, dst, symlinks=True)
        return dst

    # cross symlink
    w_sym_cross = tmp / "gpu_sym_cross_work"
    w_sym_cross.mkdir()
    for item in work.iterdir():
        if item.name == "cross":
            (w_sym_cross / "cross").symlink_to(cross)
        elif item.is_dir():
            shutil.copytree(item, w_sym_cross / item.name, symlinks=True)
        else:
            shutil.copy2(item, w_sym_cross / item.name)
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_sym_cross), "--root", str(syn_root)], "gpu sym cross", env=base_env)

    # ELF .exe in cross
    w_elf_exe = clone_work("elf_exe")
    (w_elf_exe / "cross" / "renderer_texture.exe").write_bytes(make_elf_bytes())
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_elf_exe), "--root", str(syn_root)], "gpu non-PE exe", env=base_env)

    # Symlink .exe in cross
    w_sym_exe = clone_work("sym_exe")
    (w_sym_exe / "cross" / "renderer_texture.exe").unlink()
    (w_sym_exe / "cross" / "renderer_texture.exe").symlink_to(cross / "renderer_texture.exe")
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_sym_exe), "--root", str(syn_root)], "gpu sym exe", env=base_env)

    # ELF SDL3.dll
    w_elf_sdl = clone_work("elf_sdl")
    (w_elf_sdl / "SDL3-3.4.22" / "lib" / "x64" / "SDL3.dll").write_bytes(make_elf_bytes())
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_elf_sdl), "--root", str(syn_root)], "gpu non-PE SDL3.dll", env=base_env)

    # ELF ctest.exe inside cmake.zip & missing LICENSE.rst
    w_bad_ctest = clone_work("bad_ctest")
    make_cmake_zip(w_bad_ctest / "cmake.zip", make_elf_bytes())
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_bad_ctest), "--root", str(syn_root)], "gpu non-PE ctest.exe", env=base_env)
    w_no_lic = clone_work("no_cmake_lic")
    make_cmake_zip(w_no_lic / "cmake.zip", make_pe_bytes(), include_license=False)
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_no_lic), "--root", str(syn_root)], "gpu cmake missing license", env=base_env)

    # Escaping clang symlink & symlink in headers/LICENSES
    w_esc_clang = clone_work("esc_clang")
    outside_clang = tmp / "outside_clang"
    write_exec(outside_clang, "#!/bin/sh\necho 21.1.0\n")
    (w_esc_clang / "llvm" / "bin" / "x86_64-w64-mingw32-clang").unlink()
    (w_esc_clang / "llvm" / "bin" / "x86_64-w64-mingw32-clang").symlink_to(outside_clang)
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_esc_clang), "--root", str(syn_root)], "gpu escaping clang symlink", env=base_env)

    w_hdr_sym = clone_work("hdr_lic_sym")
    (w_hdr_sym / "headers" / "LICENSES" / "link.txt").symlink_to(outside_clang)
    run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(w_hdr_sym), "--root", str(syn_root)], "gpu symlink in headers/LICENSES", env=base_env)

    # Symlink in fixtures
    r_fix_sym = tmp / "gpu_root_fix_sym"
    shutil.copytree(syn_root, r_fix_sym)
    (r_fix_sym / "tests" / "fixtures" / "bad_link").symlink_to(outside_clang)
    run_expect_fail([sys.executable, str(GPU_PACK), str(llvm), str(headers), "--work-dir", str(work), "--root", str(r_fix_sym)], "gpu symlink in fixtures", env=base_env)

    # Target zip is directory or symlink
    for kind in ("dir", "symlink"):
        wt = clone_work(f"target_{kind}")
        target = wt / "mathot-windows-gpu.zip"
        target.unlink()
        if kind == "dir":
            target.mkdir()
        else:
            target.symlink_to(outside_clang)
        before = snapshot(wt)
        run_expect_fail([sys.executable, str(GPU_PACK), "llvm", "headers", "--work-dir", str(wt), "--root", str(syn_root)], f"gpu target {kind}", env=base_env)
        if snapshot(wt) != before:
            raise AssertionError(f"gpu target {kind} bozuldu.")


def test_windows_test_disk(tmp: Path) -> None:
    # gh run download dizinleri .zip ile bitebilir
    studio = tmp / "mathot-windows-studio.zip"
    gpu = tmp / "mathot-windows-gpu.zip"
    runtime = tmp / "vm-runtime"
    (studio / "editor-data").mkdir(parents=True)
    (studio / "fixtures").mkdir(parents=True)
    gpu.mkdir(parents=True)
    runtime.mkdir(parents=True)

    (studio / "COMMIT").write_text(COMMIT_A + "\n", encoding="utf-8")
    (gpu / "COMMIT").write_text(COMMIT_A + "\n", encoding="utf-8")
    (studio / "studyo-windows.cmd").write_text("@echo off\r\n", encoding="utf-8")
    (studio / "mathot-editor.exe").write_bytes(make_pe_bytes(b"ed"))
    (studio / "mathot-player.exe").write_bytes(make_pe_bytes(b"pl"))
    (studio / "SDL3.dll").write_bytes(make_pe_bytes(b"sdl"))
    (studio / "editor-data" / "font.bin").write_bytes(b"FONT")
    (studio / "fixtures" / "a.txt").write_bytes(b"A")
    (gpu / "mathot_device_test.exe").write_bytes(make_pe_bytes(b"dev"))
    (runtime / "lvp_icd.x86_64.json").write_text("{}\n", encoding="utf-8")
    (runtime / "vulkan-1.dll").write_bytes(make_pe_bytes(b"vk1"))
    (runtime / "vulkan_lvp.dll").write_bytes(make_pe_bytes(b"lvp"))

    stub_bin = tmp / "disk_stub_bin"
    stub_bin.mkdir()
    write_exec(stub_bin / "sfdisk", "#!/bin/sh\ncat >/dev/null\nexit 0\n")
    write_exec(stub_bin / "mkfs.fat", "#!/bin/sh\nexit 0\n")
    write_exec(
        stub_bin / "mcopy",
        """#!/bin/sh
if [ "${FAKE_MCOPY_FAIL:-0}" = "1" ]; then
  echo "simulated mcopy failure" >&2
  exit 1
fi
exit 0
""",
    )
    stub_env = {**os.environ, "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}"}
    stub_env.pop("MATHOT_VM_DISK", None)

    out_dir = tmp / "disk_out"
    out_dir.mkdir()
    out_img = out_dir / "test.img"

    ok_exp = subprocess.run(
        ["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), str(out_img)],
        env=stub_env, capture_output=True, text=True, check=True, timeout=20,
    )
    if ok_exp.stdout.strip() != str(out_img) or f"Commit {COMMIT_A}" not in ok_exp.stderr or not out_img.is_file():
        raise AssertionError(f"Beklenmeyen açık çıktı sonucu: {ok_exp.stdout!r} {ok_exp.stderr!r}")

    ok_tmp = subprocess.run(
        ["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime)],
        env=stub_env, capture_output=True, text=True, check=True, timeout=20,
    )
    tmp_created = Path(ok_tmp.stdout.strip())
    if not tmp_created.is_file():
        raise AssertionError("Varsayılan geçici disk görüntüsü oluşmadı.")
    tmp_created.unlink()

    # Önceden var olan sağlam görüntünün korunması
    out_img.write_bytes(b"SAGLAM_DISK_VERISI")
    saved_out = snapshot(out_dir)

    # mcopy hatasında eski çıktı korunmalı ve .tmp artığı kalmamalı
    run_expect_fail(
        ["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), str(out_img)],
        "disk mcopy failure",
        env={**stub_env, "FAKE_MCOPY_FAIL": "1"},
    )

    # Argüman ve MATHOT_VM_DISK hataları
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu)], "disk 2 args", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), str(out_img), "extra"], "disk 5 args", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), "", str(gpu), str(runtime), str(out_img)], "disk empty studio", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), "   ", str(runtime), str(out_img)], "disk ws gpu", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), "", str(out_img)], "disk empty runtime", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), ""], "disk empty 4th arg", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), "   "], "disk ws 4th arg", env=stub_env)
    run_expect_fail(["bash", str(DISK_SCRIPT), "--bad", str(gpu), str(runtime), str(out_img)], "disk option arg", env=stub_env)
    run_expect_fail(
        ["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime)],
        "disk ws MATHOT_VM_DISK",
        env={**stub_env, "MATHOT_VM_DISK": "   "},
    )

    # Aygıt, sanal dosya sistemi, sembolik bağlantı, FIFO, klasör ve girdi içi yol reddi
    victim = tmp / "victim.txt"
    victim.write_bytes(b"DOKUNMA")
    sym_dev = tmp / "sym_dev.img"
    sym_dev.symlink_to("/dev/null")
    sym_vic = tmp / "sym_vic.img"
    sym_vic.symlink_to(victim)
    fifo_path = tmp / "pipe.img"
    os.mkfifo(fifo_path)
    dir_out = tmp / "dir_out.img"
    dir_out.mkdir()

    for label, target in (
        ("dev null", "/dev/null"),
        ("dev sda", "/dev/sda"),
        ("traversal dev null", "/tmp/../dev/null"),
        ("proc fd", "/proc/self/fd/1"),
        ("sys kernel", "/sys/kernel"),
        ("symlink to dev null", str(sym_dev)),
        ("symlink to victim", str(sym_vic)),
        ("fifo", str(fifo_path)),
        ("dir output", str(dir_out)),
        ("inside studio", str(studio / "bad.img")),
    ):
        run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), target], f"disk {label}", env=stub_env)
    if victim.read_bytes() != b"DOKUNMA":
        raise AssertionError("Sembolik bağlantı hedefi değişti!")

    # Girdi kiti hataları
    bad_commit_gpu = tmp / "bad_commit_gpu"
    shutil.copytree(gpu, bad_commit_gpu)
    (bad_commit_gpu / "COMMIT").write_text(COMMIT_B + "\n", encoding="utf-8")
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(bad_commit_gpu), str(runtime), str(out_img)], "disk commit mismatch", env=stub_env)

    hex_bad_gpu = tmp / "hex_bad_gpu"
    shutil.copytree(gpu, hex_bad_gpu)
    (hex_bad_gpu / "COMMIT").write_text("not-a-commit\n", encoding="utf-8")
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(hex_bad_gpu), str(runtime), str(out_img)], "disk bad commit hex", env=stub_env)

    sym_studio = tmp / "sym_studio"
    sym_studio.symlink_to(studio)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(sym_studio), str(gpu), str(runtime), str(out_img)], "disk sym studio", env=stub_env)

    sym_commit_studio = tmp / "sym_commit_studio"
    shutil.copytree(studio, sym_commit_studio)
    (sym_commit_studio / "COMMIT").unlink()
    (sym_commit_studio / "COMMIT").symlink_to(studio / "COMMIT")
    run_expect_fail(["bash", str(DISK_SCRIPT), str(sym_commit_studio), str(gpu), str(runtime), str(out_img)], "disk sym COMMIT", env=stub_env)

    sym_rt = tmp / "sym_rt"
    shutil.copytree(runtime, sym_rt)
    (sym_rt / "vulkan_lvp.dll").unlink()
    (sym_rt / "vulkan_lvp.dll").symlink_to(runtime / "vulkan_lvp.dll")
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(sym_rt), str(out_img)], "disk sym dll", env=stub_env)

    elf_studio = tmp / "elf_studio"
    shutil.copytree(studio, elf_studio)
    (elf_studio / "SDL3.dll").write_bytes(make_elf_bytes())
    run_expect_fail(["bash", str(DISK_SCRIPT), str(elf_studio), str(gpu), str(runtime), str(out_img)], "disk elf SDL3.dll", env=stub_env)

    elf_rt = tmp / "elf_rt"
    shutil.copytree(runtime, elf_rt)
    (elf_rt / "vulkan_lvp.dll").write_bytes(make_elf_bytes())
    run_expect_fail(["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(elf_rt), str(out_img)], "disk elf vulkan_lvp.dll", env=stub_env)

    empty_ed_studio = tmp / "empty_ed_studio"
    shutil.copytree(studio, empty_ed_studio)
    (empty_ed_studio / "editor-data" / "font.bin").unlink()
    run_expect_fail(["bash", str(DISK_SCRIPT), str(empty_ed_studio), str(gpu), str(runtime), str(out_img)], "disk empty editor-data", env=stub_env)

    sym_fix_studio = tmp / "sym_fix_studio"
    shutil.copytree(studio, sym_fix_studio)
    (sym_fix_studio / "fixtures" / "link.txt").symlink_to(victim)
    run_expect_fail(["bash", str(DISK_SCRIPT), str(sym_fix_studio), str(gpu), str(runtime), str(out_img)], "disk sym in fixtures", env=stub_env)

    if snapshot(out_dir) != saved_out:
        raise AssertionError("Başarısız test diski işlemlerinden sonra çıktı dizini değişti!")

    # Gerçek host araçları varsa seyrek FAT32 görüntüsünü de doğrula
    if all(shutil.which(cmd) for cmd in ("sfdisk", "mkfs.fat", "mcopy")):
        real_img = tmp / "real_host.img"
        real_env = {k: v for k, v in os.environ.items() if k != "MATHOT_VM_DISK"}
        real_res = subprocess.run(
            ["bash", str(DISK_SCRIPT), str(studio), str(gpu), str(runtime), str(real_img)],
            env=real_env, capture_output=True, text=True, check=True, timeout=30,
        )
        if real_res.stdout.strip() != str(real_img) or not real_img.is_file():
            raise AssertionError("Gerçek host FAT32 disk görüntüsü doğrulanamadı.")
        real_img.unlink()


def test_api_docs(tmp: Path) -> None:
    spec = importlib.util.spec_from_file_location("api_belgesi", API_TOOL)
    mod = importlib.util.module_from_spec(spec)
    assert spec.loader is not None
    spec.loader.exec_module(mod)

    syn_root = tmp / "api_root"
    (syn_root / "include" / "mathot").mkdir(parents=True)
    (syn_root / "VERSION").write_text("1.43.0\n", encoding="utf-8")
    (syn_root / "Doxyfile").write_text("PROJECT_NAME = mathot\n", encoding="utf-8")
    (syn_root / "include" / "mathot" / "my_mod.h").write_text(
        "int mt_alpha(void);\nconst char *mt_beta(int x);\n", encoding="utf-8"
    )

    stub_bin = tmp / "api_stub_bin"
    stub_bin.mkdir()
    write_exec(
        stub_bin / "doxygen",
        """#!/usr/bin/env python3
import os, re, sys
from pathlib import Path

cfg = sys.stdin.read()
ver = re.search(r"PROJECT_NUMBER\\s*=\\s*(\\S+)", cfg).group(1)
out_dir = Path(re.search(r'OUTPUT_DIRECTORY\\s*=\\s*"([^"]+)"', cfg).group(1))
html = out_dir / "html"
html.mkdir(parents=True, exist_ok=True)
mode = os.environ.get("FAKE_DOXYGEN_MODE", "ok")
if mode == "fail":
    (html / "index.html").write_text("partial", encoding="utf-8")
    sys.stderr.write("doxygen error\\n")
    sys.exit(1)
(html / "index.html").write_text(
    f"<html>{'0.0.0' if mode == 'wrong_ver' else ver}</html>", encoding="utf-8"
)
if mode == "symlink":
    (html / "evil_link").symlink_to("/etc/hosts")
for header in sorted((Path.cwd() / "include" / "mathot").glob("*.h")):
    code = re.sub(r"/\\*.*?\\*/", "", header.read_text(encoding="utf-8"), flags=re.S)
    names = sorted(set(re.findall(r"^(?:const\\s+)?\\w+\\s+\\**(mt_\\w+)\\(", code, re.M)))
    if mode == "omit_fn" and names:
        names = names[1:]
    escaped = header.stem.replace("_", "__")
    body = "".join(f"<span>>{n}<</span>" for n in names)
    (html / f"{escaped}_8h.html").write_text(body, encoding="utf-8")
""",
    )
    stub_env = {**os.environ, "PATH": f"{stub_bin}{os.pathsep}{os.environ['PATH']}"}

    api_out = tmp / "api_out"
    ok = subprocess.run(
        [sys.executable, str(API_TOOL), str(api_out), "--root", str(syn_root)],
        env=stub_env, capture_output=True, text=True, check=True, timeout=20,
    )
    if "mathot 1.43.0 · 2 işlev" not in ok.stdout or not (api_out / "html" / "index.html").is_file():
        raise AssertionError(f"Beklenmeyen api-belgesi çıktısı: {ok.stdout!r}")

    sentinel = api_out / "html" / "keep_check.txt"
    sentinel.write_text("KORUNMALI\n", encoding="utf-8")
    saved_api = snapshot(api_out)

    for mode in ("fail", "omit_fn", "wrong_ver", "symlink"):
        run_expect_fail(
            [sys.executable, str(API_TOOL), str(api_out), "--root", str(syn_root)],
            f"api doxygen {mode}",
            env={**stub_env, "FAKE_DOXYGEN_MODE": mode},
        )

    for label, bad_out in (
        ("empty", ""),
        ("whitespace", "   "),
        ("quote", 'bad"out'),
        ("newline", "bad\nout"),
        ("dev null", "/dev/null"),
        ("traversal dev null", "/tmp/../dev/null"),
        ("proc self", "/proc/self"),
        ("root overlap", str(syn_root)),
        ("include overlap", str(syn_root / "include" / "mathot")),
    ):
        run_expect_fail(
            [sys.executable, str(API_TOOL), bad_out, "--root", str(syn_root)],
            f"api bad output {label}",
            env=stub_env,
        )
    run_expect_fail(
        [sys.executable, str(API_TOOL), str(api_out), "extra", "--root", str(syn_root)],
        "api extra arg",
        env=stub_env,
    )

    # Sembolik bağlantı veya normal dosya çıktıları reddedilmeli ve korunmalı
    sym_out = tmp / "api_sym_out"
    sym_out.symlink_to(api_out)
    run_expect_fail([sys.executable, str(API_TOOL), str(sym_out), "--root", str(syn_root)], "api symlink out", env=stub_env)

    reg_out = tmp / "api_reg_out"
    reg_out.write_bytes(b"API_FILE_KEEP")
    run_expect_fail([sys.executable, str(API_TOOL), str(reg_out), "--root", str(syn_root)], "api file out", env=stub_env)
    if reg_out.read_bytes() != b"API_FILE_KEEP":
        raise AssertionError("api-belgesi normal dosyayı değiştirdi.")

    bad_html_parent = tmp / "api_bad_html_parent"
    bad_html_parent.mkdir()
    (bad_html_parent / "html").symlink_to(api_out / "html")
    run_expect_fail([sys.executable, str(API_TOOL), str(bad_html_parent), "--root", str(syn_root)], "api symlink html", env=stub_env)

    bad_html_file = tmp / "api_bad_html_file"
    bad_html_file.mkdir()
    (bad_html_file / "html").write_bytes(b"FILE")
    run_expect_fail([sys.executable, str(API_TOOL), str(bad_html_file), "--root", str(syn_root)], "api file html", env=stub_env)

    # Kaynak hataları: bozuk VERSION, eksik Doxyfile, include/mathot içinde sembolik bağlantı
    for label, mutate in (
        ("bad version", lambda r: (r / "VERSION").write_text("../1.0.0\n", encoding="utf-8")),
        ("missing doxyfile", lambda r: (r / "Doxyfile").unlink()),
        ("symlink header", lambda r: (r / "include" / "mathot" / "sym.h").symlink_to(reg_out)),
    ):
        mroot = tmp / f"api_mut_{label.replace(' ', '_')}"
        shutil.copytree(syn_root, mroot)
        mutate(mroot)
        run_expect_fail(
            [sys.executable, str(API_TOOL), str(api_out), "--root", str(mroot)],
            f"api {label}",
            env=stub_env,
        )

    if snapshot(api_out) != saved_api:
        raise AssertionError("Başarısız API belgesi üretiminden sonra önceki html/ korunmadı!")


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp_str:
        tmp = Path(tmp_str)
        test_gpu_packager(tmp)
        test_windows_test_disk(tmp)
        test_api_docs(tmp)
    print("GPU_DISK_API_D710_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
