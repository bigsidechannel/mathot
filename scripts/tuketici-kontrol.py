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
parser.add_argument("--migration", action="store_true",
                    help="Önceki tüketicileri Git geçmişinden alıp yeni arşivle sına.")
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
    media = work / "sample.pak"
    subprocess.run([sys.executable, share / "tools/pack.py", root / "tests/fixtures", media], check=True)
    expected = [f"mathot {version}"]
    for opt in ("GRAPHICS", "AUDIO", "FILES"):
        if f"MATHOT_{opt}:BOOL=ON" in cache:
            expected.append(opt.lower())

    def configure(source, binary):
        return ["cmake", "-G", "Ninja", "-S", source, "-B", binary,
                f"-Dmathot_DIR={package}", f"-DCMAKE_C_COMPILER={args.cc}",
                f"-DCMAKE_BUILD_TYPE={args.config}"]

    def verify(source, binary):
        subprocess.run(configure(source, binary), check=True)
        subprocess.run(["cmake", "--build", binary], check=True)
        subprocess.run(["ctest", "--test-dir", binary, "--output-on-failure",
                        "--no-tests=error"], check=True)
        exe = binary / ("consumer.exe" if sys.platform == "win32" else "consumer")
        lines = subprocess.check_output([exe, media], cwd=work, text=True).splitlines()
        if lines != expected:
            sys.exit(f"Beklenen {expected}, alınan {lines}")

    def reject(source, requested):
        result = subprocess.run(configure(source, work / f"reject-{requested}"),
                                text=True, capture_output=True)
        if not result.returncode or requested not in result.stderr or "mathotConfig.cmake" not in result.stderr:
            sys.exit(f"Sürüm reddi doğrulanamadı ({requested})\n{result.stderr}")

    source = work / "consumer"
    shutil.copytree(share / "consumer", source)
    verify(source, work / "bin")
    cmake_file = source / "CMakeLists.txt"
    cmake_file.write_text(cmake_file.read_text().replace(f"required_version {version}",
                                                        "required_version 99.0.0"))
    reject(source, "99.0.0")

    if args.migration:
        minimum = work / "minimum"
        minimum.mkdir()
        for requested in ("1.0", "0.9"):
            (minimum / "CMakeLists.txt").write_text(
                "cmake_minimum_required(VERSION 3.25)\n"
                "project(minimum LANGUAGES C)\n"
                f'find_package(mathot {requested} CONFIG REQUIRED PATHS "${{mathot_DIR}}" NO_DEFAULT_PATH)\n',
                encoding="utf-8")
            if requested == "1.0":
                subprocess.run(configure(minimum, work / "compatible"), check=True)
            else:
                reject(minimum, requested)

        # Etiket taşınsa bile doğrulanmış tüketicinin kaynaklarını kullan.
        previous = {
            "1.42.0": "c65909c1c8d023d636fee5d73075a14dc58a9ff9",
            "1.41.0": "d70f6e771b96e81772c93aa75ed300495a42065a",
            "1.40.0": "2c6c67b33b10cf5a132b9a1fb5a20b60a82b4ec0",
            "1.39.0": "54526e0047c1151a7eb588653fa9721a4c6ebe23",
            "1.38.0": "12b399359bf8506d217184a2554c820c886a6e6f",
            "1.37.0": "a9c5ffbfc58db0c35f82b6ef3a546540846f52ad",
            "1.36.0": "5a26884d5027a0c4b70588c7946d8bb89b74adaa",
            "1.35.0": "459b0e86c170be2214a63c4bde4462a530d23191",
            "1.34.0": "7ce6674858c2c9a263cb59c4a247f0d59f26fdd1",
            "1.33.0": "2d6e48fa6d659b6cef9ec5f1df88ed0a85b23147",
            "1.32.0": "16cda5abc90ec8c7abdb3fefdcd659c75ce73c6a",
            "1.31.0": "4eb71b69c0968a3b919b72bad968cf0ba80c2e12",
            "1.30.0": "48dbbbe810787f04b3f71dab4b7c1f752b0f1984",
            "1.29.0": "2266ffaad402dee5bb872eb1196b44b450e84327",
            "1.28.0": "a1d8ac2d4876a3aab97f25afb99e29541ce5f4ff",
            "1.27.0": "f8ce9ef61501ffe85de524a459188522f33816bb",
            "1.26.0": "ed5fff218cbd186c086dd61e5a44243f4fbba945",
            "1.25.0": "a86e98921ac608be2a2975144262f96e18f98fc6",
            "1.24.0": "36537bd4f993cef167ecf58b3cdba11fb13220e0",
            "1.23.0": "dd9d28278a83803d81f9ed35f525c14566960648",
            "1.22.0": "0408968d4d99e6b9db3d8e8fb5084eb5e955ad4f",
            "1.21.0": "45a8aaa4cf7659dec49a5c40bc2ea3f65753c82e",
            "1.20.0": "a6c0886b554b514d5cdc9d134d26face6ed1cac4",
            "1.19.0": "61c33c9cb76a9d410c1b55e490d9fb5b8c3bd878",
            "1.18.0": "e3cce0c2efc5309b4d2a1a37ec35c07a0d30ea03",
            "1.17.0": "0a1b581feb7874abc42438d54a4a2e442a7d8b24",
            "1.16.0": "a5af3754460b80915b1b5f7a07387e23dddb284e",
            "1.15.0": "0cb7c4ac9722d7ac70b542d72046833e2ae3453f",
            "1.14.0": "803017da664c5c3c5bb8dc3389ac7eb4d864a773",
            "1.13.0": "6a9b34b922b8b06158b7684bce652e8ccb9a4cc9",
            "1.12.0": "c1eb36cfaa1af04cc97ac20384677b3cd608d18c",
            "1.11.0": "97747280d3ffd33cebb7fa8e7c05e9ccc0b66fc6",
            "1.10.0": "1a8c5fdb30a391917dfd0ac27fa46ae036cac0b4",
            "1.9.0": "5d3ed756b1e315fa15ad52fc031e32b9d7cfaece",
            "1.8.0": "5088ca4da4ff970705290484d4c8562ef717fce1",
            "1.7.0": "1895a01b88b3fb01eb1c8fdd79daf887f57ee8b9",
            "1.6.0": "fec57af66a670a5df8a1cdd23dd97e8da6a9f9f9",
            "1.5.0": "a1ee4e269808f13d3702d17eada8d64ae82ee05c",
            "1.4.0": "c28ed0865265bfc7e0a684f1d7b84ea557b35869",
            "1.3.0": "7d1fc2a626c3dd8318c8047f16a83cbc0de2f198",
            "1.2.0": "30ef2982a77d2064635e536ad5abeded5fe67b3b",
            "1.1.0": "e2d110603bdc269d7a51565b717cc64a132a30c4",
            "1.0.0": "242722f0e8a909b175825c4173b3a02aa28e65de",
            "0.5.0": "0db8e70822369ec4ce4f0ad6610b79671d06ec6f",
            "0.7.0": "a60715792ef5acb6e21894667797af043a3348bc",
            "0.8.0": "97bf44cc1d344e8ada12ee5888372a78318181a6",
            "0.9.0": "e47206630b57ef6fea28fb8f4645cd032dcdffb7",
        }
        for old, commit in previous.items():
            client = work / f"consumer-{old}"
            client.mkdir()
            for name in ("main.c", "CMakeLists.txt"):
                data = subprocess.check_output(
                    ["git", "show", f"{commit}:examples/consumer/{name}"], cwd=root)
                (client / name).write_bytes(data)
            config = client / "CMakeLists.txt"
            original = config.read_text(encoding="utf-8")
            pin = f"set(required_version {old})"
            if original.count(pin) != 1:
                sys.exit(f"Beklenmeyen sürüm sabitlemesi {old}")
            reject(client, old)
            config.write_text(original.replace(pin, f"set(required_version {version})"),
                              encoding="utf-8")
            verify(client, work / f"bin-{old}")
            print(f"Migration {old} -> {version} OK", expected)
    shutil.copy2(archive, build / archive.name)
    print(platform.system(), args.config, expected, "99.0.0 reddedildi", archive.name)
