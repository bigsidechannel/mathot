"""windows-gpu.sh için CTest listesini taşınabilir Windows test paketine dönüştür."""
import json
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
build = Path("cross").resolve()
fixtures = root / "tests/fixtures"


def checked_tests(directory):
    manifest = subprocess.check_output(
        ["ctest", "--test-dir", directory, "-L", "^gpu$", "--show-only=json-v1"])
    tests = json.loads(manifest)["tests"]
    names = {test["name"] for test in tests}
    expected = {
        "renderer.device", "renderer.texture", "renderer.shader", "renderer.sprites",
        "renderer.render_target", "renderer.lines", "renderer.curves", "ui.ui_text", "renderer.resize", "renderer.present",
        "example.sprites", "scene.pixels", "resources.pixels", "example.media", "example.scenes",
    }
    if names != expected or len(tests) != len(expected):
        sys.exit(f"GPU test listesi değişti. Eksik {sorted(expected - names)}, "
                 f"fazla {sorted(names - expected)}, tekrar {len(tests) - len(names)}.")
    return tests


def gpu_tests(archive):
    tests = checked_tests(build)
    lines = []
    for test in tests:
        name = test["name"]
        program, *args = test["command"]
        if name == "example.media":
            # Paketleyici geliştirme makinesinde çalışır. Windows'ta aynı
            # görüntü ve ses karşılaştırması hazır .pak ile yürütülür.
            program, args = args[-1], ["fixtures", "fixtures.pak"]
        elif name == "renderer.device":
            args = ["--hardware"]
        elif args == [str(fixtures), "--gpu"]:
            args = ["fixtures", "--gpu"]
        exe = Path(program)
        if exe.parent != build or exe.suffix != ".exe" or not all(
                re.fullmatch(r"[A-Za-z0-9_.-]+", arg) for arg in [name, exe.name, *args]):
            sys.exit(f"Taşınamayan GPU testi: {name}")
        # resize ve present aynı ikiliyi farklı argümanlarla çalıştırır.
        if exe.name not in archive.namelist():
            archive.write(exe, exe.name)
        props = {item["name"]: item["value"] for item in test["properties"]}
        fail, = props["FAIL_REGULAR_EXPRESSION"]
        lines.append(f"add_test({name} ./{exe.name} {' '.join(args)})")
        lines.append(f'set_tests_properties({name} PROPERTIES TIMEOUT {props["TIMEOUT"]} '
                     f'FAIL_REGULAR_EXPRESSION "{fail}" LABELS gpu)')
    archive.writestr("CTestTestfile.cmake", "\n".join(lines) + "\n")


def package(llvm, headers):
    clang = subprocess.check_output(
        [llvm / "bin/x86_64-w64-mingw32-clang", "-dumpversion"], text=True).strip()
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    if subprocess.check_output(["git", "status", "--porcelain"], cwd=root):
        revision += "-dirty"
    with TemporaryDirectory() as tmp:
        pak = Path(tmp) / "fixtures.pak"
        subprocess.run([sys.executable, root / "tools/pack.py", fixtures, pak], check=True)
        output = Path("mathot-windows-gpu.zip")
        with ZipFile(output.with_suffix(".part"), "w", ZIP_DEFLATED) as archive:
            gpu_tests(archive)
            archive.write(pak, pak.name)
            for file in fixtures.rglob("*"):
                if file.is_file():
                    archive.write(file, file.relative_to(fixtures.parent))
            cmd = (root / "scripts/gpu-test.cmd").read_text(encoding="ascii")
            archive.writestr("gpu-test.cmd", cmd.replace("\n", "\r\n"))
            archive.write(root / "docs/WINDOWS_GPU.md", "WINDOWS_GPU.md")
            archive.write(root / "VERSION", "VERSION")
            archive.writestr("COMMIT", revision + "\n")
            archive.writestr("COMPILER", f"Clang {clang} (LLVM-MinGW UCRT)\n")
            archive.write("SDL3-3.4.22/lib/x64/SDL3.dll", "SDL3.dll")
            archive.write("SDL3-3.4.22/LICENSE.txt", "licenses/SDL3.txt")
            archive.write(llvm / "LICENSE.TXT", "licenses/LLVM.txt")
            archive.write(headers / "LICENSE.md", "licenses/Vulkan.md")
            archive.write("vulkan-1.def", "licenses/vulkan-1.def")
            for file in (headers / "LICENSES").glob("*.txt"):
                archive.write(file, f"licenses/LICENSES/{file.name}")
            for file in (root / "third_party/licenses").glob("*.txt"):
                archive.write(file, f"licenses/{file.name}")
            with ZipFile("cmake.zip") as kit:
                for entry in kit.namelist():
                    path = entry.split("/", 1)[-1]
                    if path == "bin/ctest.exe" or re.fullmatch(
                            r"doc/cmake/(?:[^/]+/)?(?:LICENSE(?:[.]rst)?|NOTICE|COPYING|"
                            r"CONTRIBUTORS[.]rst|Copyright[.]txt)", path):
                        archive.writestr(path, kit.read(entry))
            if not {"bin/ctest.exe", "doc/cmake/LICENSE.rst"} <= set(archive.namelist()):
                sys.exit("CTest veya lisans bildirimi eksik.")
        output.with_suffix(".part").replace(output)


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--check-list":
        print(f"GPU test listesi doğrulandı ({len(checked_tests(Path(sys.argv[2])))} test).")
    else:
        package(Path(sys.argv[1]), Path(sys.argv[2]))
