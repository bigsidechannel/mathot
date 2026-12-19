"""CPack çıktısını ayrı bir köke taşıyıp bağımsız C23 tüketicisini çalıştır."""
import argparse
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path)
parser.add_argument("--cc", required=True)
parser.add_argument("--config", default="Release")
args = parser.parse_args()
build = args.build.resolve()
root = Path(__file__).resolve().parents[1]
version = (root / "VERSION").read_text().strip()
suffix = ".zip" if sys.platform == "win32" else ".tar.gz"
cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    subprocess.run(["cpack", "-C", args.config, "-B", work / "out"], cwd=build, check=True)
    archive, = (work / "out").glob(f"mathot-{version}-*{suffix}")
    shutil.unpack_archive(archive, work / "new prefix")
    prefix, = (work / "new prefix").iterdir()
    package = prefix / "lib/cmake/mathot"
    for file in package.glob("*.cmake"):
        text = file.read_text(encoding="utf-8")
        if root.as_posix() in text or "_deps/" in text:
            sys.exit(f"Yerel yol sızıntısı {file}")
    share = prefix / "share/mathot"
    source = work / "consumer"
    shutil.copytree(share / "consumer", source)
    settings = ["cmake", "-G", "Ninja", "-S", source, f"-Dmathot_DIR={package}",
                f"-DCMAKE_C_COMPILER={args.cc}", f"-DCMAKE_BUILD_TYPE={args.config}"]
    binary = work / "bin"
    subprocess.run([*settings, "-B", binary], check=True)
    subprocess.run(["cmake", "--build", binary], check=True)
    subprocess.run(["ctest", "--test-dir", binary, "--output-on-failure"], check=True)
    media = work / "sample.pak"
    subprocess.run([sys.executable, share / "tools/pack.py", root / "tests/fixtures", media], check=True)
    exe = binary / ("consumer.exe" if sys.platform == "win32" else "consumer")
    lines = subprocess.check_output([exe, media], cwd=work, text=True).splitlines()
    expected = [f"mathot {version}"]
    for opt in ("GRAPHICS", "AUDIO", "FILES"):
        if f"MATHOT_{opt}:BOOL=ON" in cache:
            expected.append(opt.lower())
    if lines != expected:
        sys.exit(f"Beklenen {expected}, alınan {lines}")
    cmake_file = source / "CMakeLists.txt"
    cmake_file.write_text(cmake_file.read_text().replace(f"required_version {version}",
                                                        "required_version 99.0.0"))
    rejected = subprocess.run([*settings, "-B", work / "wrong"], text=True, capture_output=True)
    if not rejected.returncode or "99.0.0" not in rejected.stderr:
        sys.exit("Uyumsuz sürüm reddedilmedi.")
    shutil.copy2(archive, build / archive.name)
    print(platform.system(), args.config, lines, "99.0.0 reddedildi", archive.name)
