"""windows-gpu.sh için CTest listesini taşınabilir Windows test paketine dönüştür."""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
from zipfile import BadZipFile, ZIP_DEFLATED, ZipFile, ZipInfo

FIXED_ZIP_TIME = (2026, 1, 1, 0, 0, 0)

EXPECTED_GPU_TESTS = frozenset({
    "renderer.device", "renderer.window_config", "renderer.texture", "renderer.shader", "renderer.sprites",
    "renderer.render_target", "renderer.lines", "renderer.curves", "ui.ui_text",
    "renderer.resize", "renderer.present", "example.sprites", "scene.pixels",
    "resources.pixels", "example.media", "example.scenes",
})
VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
CLANG_VER_RE = re.compile(r"^[0-9]+(?:\.[0-9]+)+$")
SAFE_TOKEN_RE = re.compile(r"^[A-Za-z0-9_.-]+$")
HEX40_RE = re.compile(r"^[0-9a-f]{40}$")
REQUIRED_ZIP_ENTRIES = frozenset({
    "CTestTestfile.cmake", "fixtures.pak", "gpu-test.cmd", "WINDOWS_GPU.md",
    "VERSION", "COMMIT", "COMPILER", "SDL3.dll", "bin/ctest.exe",
    "doc/cmake/LICENSE.rst",
})


def _zip_add_bytes(archive: ZipFile, arcname: str, data: bytes | str) -> None:
    payload = data.encode("utf-8") if isinstance(data, str) else data
    info = ZipInfo(filename=arcname, date_time=FIXED_ZIP_TIME)
    info.compress_type = ZIP_DEFLATED
    info.create_system = 3
    mode = 0o755 if arcname.endswith((".exe", ".dll", ".cmd")) else 0o644
    info.external_attr = ((0o100000 | mode) & 0xFFFF) << 16
    archive.writestr(info, payload)


def _zip_add_file(archive: ZipFile, path: Path, arcname: str) -> None:
    _zip_add_bytes(archive, arcname, path.read_bytes())


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _require_path_str(raw: Path | str, label: str) -> Path:
    text = os.fspath(raw)
    if not isinstance(text, str) or "\x00" in text or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    return Path(text)


def _validate_regular_nonempty_file(path: Path, label: str) -> None:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists() or not path.is_file() or path.stat().st_size <= 0:
        raise ValueError(f"{label} eksik, boş veya normal dosya değil: {path}")


def _validate_real_dir(path: Path, label: str) -> None:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists() or not path.is_dir():
        raise ValueError(f"{label} bulunamadı veya klasör değil: {path}")


def validate_pe_bytes(data: bytes, label: str) -> None:
    if len(data) < 68 or data[:2] != b"MZ":
        raise ValueError(f"{label} geçerli bir PE ikilisi değil (MZ imzası yok veya çok küçük).")
    (pe_off,) = struct.unpack_from("<I", data, 0x3C)
    if pe_off < 64 or pe_off > len(data) - 6:
        raise ValueError(f"{label} geçerli bir PE ikilisi değil (bozuk PE ofseti).")
    if data[pe_off:pe_off + 4] != b"PE\x00\x00":
        raise ValueError(f"{label} geçerli bir PE ikilisi değil (PE imzası yok).")


def validate_pe_file(path: Path, label: str) -> None:
    _validate_regular_nonempty_file(path, label)
    size = path.stat().st_size
    if size < 68:
        raise ValueError(f"{label} geçerli bir PE ikilisi değil (çok küçük): {path}")
    with path.open("rb") as fp:
        header = fp.read(64)
        if len(header) < 64 or header[:2] != b"MZ":
            raise ValueError(f"{label} geçerli bir PE ikilisi değil (MZ imzası yok): {path}")
        (pe_off,) = struct.unpack_from("<I", header, 0x3C)
        if pe_off < 64 or pe_off > size - 6:
            raise ValueError(f"{label} geçerli bir PE ikilisi değil (bozuk PE ofseti): {path}")
        fp.seek(pe_off)
        if fp.read(4) != b"PE\x00\x00":
            raise ValueError(f"{label} geçerli bir PE ikilisi değil (PE imzası yok): {path}")


def checked_tests(directory: Path | str) -> list[dict]:
    dir_path = _require_path_str(directory, "Test dizini")
    if not dir_path.exists() or not dir_path.is_dir():
        raise ValueError(f"Test dizini bulunamadı veya klasör değil: {dir_path}")
    if not (dir_path / "CTestTestfile.cmake").is_file():
        raise ValueError(f"CTestTestfile.cmake bulunamadı: {dir_path}")

    try:
        manifest = subprocess.check_output(
            ["ctest", "--test-dir", str(dir_path), "-L", "^gpu$", "--show-only=json-v1"],
            stderr=subprocess.PIPE,
            text=True,
        )
    except (OSError, subprocess.SubprocessError) as exc:
        raise ValueError(f"CTest listesi okunamadı ({dir_path}): {exc}") from exc

    try:
        payload = json.loads(manifest)
    except json.JSONDecodeError as exc:
        raise ValueError(f"CTest JSON çıktısı geçersiz: {exc}") from exc

    tests = payload.get("tests") if isinstance(payload, dict) else None
    if not isinstance(tests, list):
        raise ValueError("CTest JSON çıktısında 'tests' listesi bulunamadı.")

    names: set[str] = set()
    for test in tests:
        if not isinstance(test, dict):
            raise ValueError("CTest test kaydı nesne değil.")
        name = test.get("name")
        if not isinstance(name, str) or not name.strip():
            raise ValueError("CTest test kaydında geçersiz ad.")
        names.add(name)
        command = test.get("command")
        if not isinstance(command, list) or not command or not all(
            isinstance(part, str) and part and "\x00" not in part for part in command
        ):
            raise ValueError(f"CTest test komutu geçersiz: {name}")
        props_raw = test.get("properties")
        if not isinstance(props_raw, list):
            raise ValueError(f"CTest özellikleri geçersiz: {name}")
        props = {
            item["name"]: item["value"]
            for item in props_raw
            if isinstance(item, dict) and isinstance(item.get("name"), str) and "value" in item
        }
        timeout = props.get("TIMEOUT")
        if isinstance(timeout, bool) or not isinstance(timeout, (int, float, str)) or not re.fullmatch(r"[1-9][0-9]*(?:\.0+)?", str(timeout)):
            raise ValueError(f"CTest TIMEOUT özelliği geçersiz ({name}): {timeout!r}")
        fail_re = props.get("FAIL_REGULAR_EXPRESSION")
        if (
            not isinstance(fail_re, list)
            or len(fail_re) != 1
            or not isinstance(fail_re[0], str)
            or not fail_re[0]
            or any(ch in fail_re[0] for ch in ('"', "\r", "\n", "\\"))
        ):
            raise ValueError(f"CTest FAIL_REGULAR_EXPRESSION geçersiz ({name}).")

    if names != EXPECTED_GPU_TESTS or len(tests) != len(EXPECTED_GPU_TESTS):
        raise ValueError(
            f"GPU test listesi değişti. Eksik {sorted(EXPECTED_GPU_TESTS - names)}, "
            f"fazla {sorted(names - EXPECTED_GPU_TESTS)}, tekrar {len(tests) - len(names)}."
        )
    return tests


def _validate_license_dir(path: Path, label: str) -> list[Path]:
    _validate_real_dir(path, label)
    for entry in path.rglob("*"):
        if entry.is_symlink():
            raise ValueError(f"{label} içinde sembolik bağlantı kabul edilmez: {entry}")
    txts = sorted(p for p in path.glob("*.txt") if p.is_file() and p.stat().st_size > 0)
    if not txts:
        raise ValueError(f"{label} içinde boş olmayan .txt lisans dosyası yok.")
    return txts


def _write_gpu_tests(
    archive: ZipFile,
    build_resolved: Path,
    fixtures_dir: Path,
    fixtures_resolved: Path,
) -> None:
    tests = checked_tests(build_resolved)
    added_exes: set[str] = set()
    lines: list[str] = []
    for test in tests:
        name = test["name"]
        program, *args = test["command"]
        if name == "example.media":
            # Paketleyici geliştirme makinesinde çalışır. Windows'ta aynı
            # görüntü ve ses karşılaştırması hazır .pak ile yürütülür.
            if not args:
                raise ValueError("example.media komutu beklenen yürütülebilir yolunu içermiyor.")
            program, args = args[-1], ["fixtures", "fixtures.pak"]
        elif name == "renderer.device":
            args = ["--hardware"]
        elif args in ([str(fixtures_dir), "--gpu"], [str(fixtures_resolved), "--gpu"]):
            args = ["fixtures", "--gpu"]
        exe = Path(program)
        if exe.parent != build_resolved or exe.suffix != ".exe" or not all(
            SAFE_TOKEN_RE.fullmatch(arg) for arg in (name, exe.name, *args)
        ):
            raise ValueError(f"Taşınamayan GPU testi: {name}")
        validate_pe_file(exe, exe.name)
        # resize ve present aynı ikiliyi farklı argümanlarla çalıştırır.
        if exe.name not in added_exes:
            _zip_add_file(archive, exe, exe.name)
            added_exes.add(exe.name)
        props = {item["name"]: item["value"] for item in test["properties"]}
        (fail,) = props["FAIL_REGULAR_EXPRESSION"]
        lines.append(f"add_test({name} ./{exe.name} {' '.join(args)})")
        lines.append(
            f'set_tests_properties({name} PROPERTIES TIMEOUT {props["TIMEOUT"]} '
            f'FAIL_REGULAR_EXPRESSION "{fail}" LABELS gpu)'
        )
    _zip_add_bytes(archive, "CTestTestfile.cmake", "\n".join(lines) + "\n")


def package(
    llvm: Path | str,
    headers: Path | str,
    *,
    work_dir: Path | str | None = None,
    root_dir: Path | str | None = None,
) -> Path:
    root_raw = (
        Path(__file__).resolve().parents[1]
        if root_dir is None
        else _require_path_str(root_dir, "Kök dizin")
    )
    _validate_real_dir(root_raw, "Kök dizin")
    root_resolved = root_raw.resolve()

    work_raw = Path.cwd() if work_dir is None else _require_path_str(work_dir, "Çalışma dizini")
    _validate_real_dir(work_raw, "Çalışma dizini")
    work_resolved = work_raw.resolve()

    llvm_raw = _require_path_str(llvm, "LLVM dizini")
    llvm_path = llvm_raw if llvm_raw.is_absolute() else work_resolved / llvm_raw
    _validate_real_dir(llvm_path, "LLVM dizini")
    llvm_resolved = llvm_path.resolve()

    headers_raw = _require_path_str(headers, "Vulkan başlık dizini")
    headers_path = headers_raw if headers_raw.is_absolute() else work_resolved / headers_raw
    _validate_real_dir(headers_path, "Vulkan başlık dizini")

    build_dir = work_resolved / "cross"
    _validate_real_dir(build_dir, "cross derleme dizini")
    build_resolved = build_dir.resolve()

    clang_bin = llvm_resolved / "bin" / "x86_64-w64-mingw32-clang"
    if not clang_bin.exists() or not clang_bin.is_file() or not os.access(clang_bin, os.X_OK):
        raise ValueError(f"Derleyici eksik veya çalıştırılamıyor: {clang_bin}")
    if clang_bin.is_symlink() and not clang_bin.resolve().is_relative_to(llvm_resolved):
        raise ValueError(f"Derleyici bağlantısı LLVM dizini dışına çıkıyor: {clang_bin}")

    _validate_regular_nonempty_file(llvm_resolved / "LICENSE.TXT", "LLVM LICENSE.TXT")
    _validate_regular_nonempty_file(headers_path / "LICENSE.md", "Vulkan LICENSE.md")
    sdl_dll = work_resolved / "SDL3-3.4.22" / "lib" / "x64" / "SDL3.dll"
    validate_pe_file(sdl_dll, "SDL3.dll")
    sdl_license = work_resolved / "SDL3-3.4.22" / "LICENSE.txt"
    _validate_regular_nonempty_file(sdl_license, "SDL3 LICENSE.txt")
    vulkan_def = work_resolved / "vulkan-1.def"
    _validate_regular_nonempty_file(vulkan_def, "vulkan-1.def")

    version_file = root_resolved / "VERSION"
    _validate_regular_nonempty_file(version_file, "VERSION")
    version = version_file.read_text(encoding="utf-8").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    windows_gpu_doc = root_resolved / "docs" / "WINDOWS_GPU.md"
    _validate_regular_nonempty_file(windows_gpu_doc, "docs/WINDOWS_GPU.md")
    gpu_cmd_path = root_resolved / "scripts" / "gpu-test.cmd"
    _validate_regular_nonempty_file(gpu_cmd_path, "scripts/gpu-test.cmd")
    try:
        gpu_cmd_text = gpu_cmd_path.read_text(encoding="ascii")
    except UnicodeDecodeError as exc:
        raise ValueError(f"scripts/gpu-test.cmd ASCII değil: {exc}") from exc
    if not gpu_cmd_text.strip():
        raise ValueError("scripts/gpu-test.cmd boş.")
    pack_script = root_resolved / "tools" / "pack.py"
    _validate_regular_nonempty_file(pack_script, "tools/pack.py")

    header_licenses = _validate_license_dir(headers_path / "LICENSES", "Vulkan LICENSES")
    third_party_licenses = _validate_license_dir(
        root_resolved / "third_party" / "licenses", "third_party/licenses"
    )

    fixtures_dir = root_resolved / "tests" / "fixtures"
    _validate_real_dir(fixtures_dir, "tests/fixtures")
    has_fixture_file = False
    for entry in fixtures_dir.rglob("*"):
        if entry.is_symlink():
            raise ValueError(f"tests/fixtures içinde sembolik bağlantı kabul edilmez: {entry}")
        if entry.is_file():
            has_fixture_file = True
    if not has_fixture_file:
        raise ValueError("tests/fixtures içinde dosya yok.")
    fixtures_resolved = fixtures_dir.resolve()

    cmake_zip = work_resolved / "cmake.zip"
    _validate_regular_nonempty_file(cmake_zip, "cmake.zip")
    cmake_entries: list[tuple[str, bytes]] = []
    try:
        with ZipFile(cmake_zip, "r") as kit:
            if kit.testzip() is not None:
                raise ValueError("cmake.zip arşivi bozuk.")
            ctest_data: bytes | None = None
            has_cmake_license = False
            for entry in kit.namelist():
                if "/" not in entry:
                    continue
                rel = entry.split("/", 1)[1]
                if rel == "bin/ctest.exe":
                    ctest_data = kit.read(entry)
                    validate_pe_bytes(ctest_data, "ctest.exe")
                    cmake_entries.append((rel, ctest_data))
                elif re.fullmatch(
                    r"doc/cmake/(?:[^/]+/)?(?:LICENSE(?:[.]rst)?|NOTICE|COPYING|"
                    r"CONTRIBUTORS[.]rst|Copyright[.]txt)",
                    rel,
                ):
                    if rel == "doc/cmake/LICENSE.rst":
                        has_cmake_license = True
                    cmake_entries.append((rel, kit.read(entry)))
            if ctest_data is None or not has_cmake_license:
                raise ValueError("CTest veya lisans bildirimi eksik.")
    except BadZipFile as exc:
        raise ValueError(f"cmake.zip okunamadı: {exc}") from exc

    output = work_resolved / "mathot-windows-gpu.zip"
    if output.is_symlink() or output.is_dir():
        raise ValueError(f"Hedef arşiv yolu geçersiz (klasör veya sembolik bağlantı): {output}")

    try:
        clang = subprocess.check_output(
            [str(clang_bin), "-dumpversion"], text=True, stderr=subprocess.PIPE
        ).strip()
    except (OSError, subprocess.SubprocessError) as exc:
        raise ValueError(f"Derleyici sürümü okunamadı: {exc}") from exc
    if not CLANG_VER_RE.fullmatch(clang):
        raise ValueError(f"Beklenmeyen derleyici sürümü: {clang!r}")

    try:
        revision = subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=root_resolved, text=True, stderr=subprocess.PIPE
        ).strip()
        if not HEX40_RE.fullmatch(revision):
            raise ValueError(f"Geçersiz Git commit değeri: {revision!r}")
        if subprocess.check_output(
            ["git", "status", "--porcelain"], cwd=root_resolved, stderr=subprocess.PIPE
        ):
            revision += "-dirty"
    except (OSError, subprocess.SubprocessError) as exc:
        raise ValueError(f"Git commit bilgisi okunamadı: {exc}") from exc

    tmp_zip: Path | None = None
    try:
        with tempfile.TemporaryDirectory() as tmp:
            pak = Path(tmp) / "fixtures.pak"
            try:
                subprocess.run(
                    [sys.executable, str(pack_script), str(fixtures_dir), str(pak)],
                    check=True,
                    capture_output=True,
                    text=True,
                )
            except (OSError, subprocess.SubprocessError) as exc:
                raise ValueError(f"fixtures.pak oluşturulamadı: {exc}") from exc

            with tempfile.NamedTemporaryFile(
                prefix=".mathot-windows-gpu.zip.tmp.", dir=work_resolved, delete=False
            ) as tmp_fp:
                tmp_zip = Path(tmp_fp.name)

            with ZipFile(tmp_zip, "w", ZIP_DEFLATED) as archive:
                _write_gpu_tests(archive, build_resolved, fixtures_dir, fixtures_resolved)
                _zip_add_file(archive, pak, pak.name)
                for file in sorted(fixtures_dir.rglob("*")):
                    if file.is_file():
                        _zip_add_file(archive, file, file.relative_to(fixtures_dir.parent).as_posix())
                _zip_add_bytes(
                    archive,
                    "gpu-test.cmd",
                    gpu_cmd_text.replace("\r\n", "\n").replace("\n", "\r\n"),
                )
                _zip_add_file(archive, windows_gpu_doc, "WINDOWS_GPU.md")
                _zip_add_file(archive, version_file, "VERSION")
                _zip_add_bytes(archive, "COMMIT", revision + "\n")
                _zip_add_bytes(archive, "COMPILER", f"Clang {clang} (LLVM-MinGW UCRT)\n")
                _zip_add_file(archive, sdl_dll, "SDL3.dll")
                _zip_add_file(archive, sdl_license, "licenses/SDL3.txt")
                _zip_add_file(archive, llvm_resolved / "LICENSE.TXT", "licenses/LLVM.txt")
                _zip_add_file(archive, headers_path / "LICENSE.md", "licenses/Vulkan.md")
                _zip_add_file(archive, vulkan_def, "licenses/vulkan-1.def")
                for file in header_licenses:
                    _zip_add_file(archive, file, f"licenses/LICENSES/{file.name}")
                for file in third_party_licenses:
                    if file.name in ("SDL3.txt", "Tracy.txt"):
                        continue
                    _zip_add_file(archive, file, f"licenses/{file.name}")
                for rel, data in cmake_entries:
                    _zip_add_bytes(archive, rel, data)

            with tmp_zip.open("r+b") as fp:
                os.fsync(fp.fileno())

            with ZipFile(tmp_zip, "r") as check_zf:
                bad_entry = check_zf.testzip()
                if bad_entry is not None:
                    raise ValueError(f"Üretilen Windows GPU arşivi bozuk: {bad_entry}")
                zip_names = check_zf.namelist()
                if len(zip_names) != len(set(zip_names)):
                    raise ValueError("Üretilen Windows GPU arşivinde yinelenen öğeler var.")
                missing = sorted(REQUIRED_ZIP_ENTRIES - set(zip_names))
                if missing:
                    raise ValueError(f"Üretilen arşivde eksik öğeler: {', '.join(missing)}")

            os.replace(tmp_zip, output)
            tmp_zip = None
    finally:
        if tmp_zip is not None:
            try:
                tmp_zip.unlink(missing_ok=True)
            except OSError:
                pass

    return output


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("--check-list", default=None)
    parser.add_argument("--work-dir", default=None)
    parser.add_argument("--root", default=None)
    parser.add_argument("paths", nargs="*")
    args = parser.parse_args(argv)

    try:
        if args.check_list is not None:
            if args.paths or args.work_dir is not None or args.root is not None:
                parser.error("--check-list ile başka argüman kullanılamaz.")
            tests = checked_tests(args.check_list)
            print(f"GPU test listesi doğrulandı ({len(tests)} test).")
            return 0
        if len(args.paths) != 2:
            parser.error("Kullanım: gpu-paketi.py --check-list <dizin> | <llvm> <headers>")
        package(args.paths[0], args.paths[1], work_dir=args.work_dir, root_dir=args.root)
    except (ValueError, OSError, subprocess.SubprocessError, BadZipFile) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
