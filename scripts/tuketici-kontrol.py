"""CPack çıktısını ayrı bir köke taşıyıp bağımsız C23 tüketicisini çalıştır."""
import argparse
from collections.abc import Callable
import os
from pathlib import Path, PurePosixPath
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[A-Za-z0-9._-]+)?$")
VALID_CONFIGS = ("Debug", "Release", "RelWithDebInfo", "MinSizeRel")
BLOCKED_POSIX_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
WIN_DEVICE_STEMS = frozenset(
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
PROTECTED_REPO_SUBDIRS = (
    "include", "src", "docs", "scripts", "tests", "examples",
    "tools", "cmake", "assets", "third_party", ".git",
)
LEAK_PATTERN = re.compile(
    r"(?:^|[\s\"'=;/])(?:/home/|/Users/|/root/|/tmp/|/private/tmp/|/var/folders/|~/|[A-Za-z]:[/\\])"
)
# Etiket taşınsa bile doğrulanmış tüketicinin kaynaklarını kullan.
PREVIOUS_RELEASES = {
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
# Faz 2.5 öncesi 2.x tüketicileri (kaynak değiştirilmeden derlenir).
UNCHANGED_2X_CONSUMERS = {
    "2.0.0": "67f6ef666f6683d87fc2bb742b35af04467df80f",
}


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _require_clean_text(raw: Path | str, label: str) -> str:
    text = os.fspath(raw)
    if not isinstance(text, str) or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    if any(ch in text for ch in ("\x00", "\r", "\n")):
        raise ValueError(f"{label} geçersiz denetim karakteri içeriyor.")
    return text


def _has_windows_device_name(raw_text: str) -> bool:
    normalized = raw_text.replace("/", "\\")
    if normalized.startswith("\\\\.\\") or normalized.startswith("\\\\?\\"):
        return True
    parts = [p for p in normalized.split("\\") if p]
    for part in parts:
        stem = part.split(".", 1)[0].rstrip(" ").upper()
        if stem in WIN_DEVICE_STEMS:
            return True
    return False


def _is_blocked_system_path(path_resolved: Path, raw_text: str) -> bool:
    if _has_windows_device_name(raw_text):
        return True
    if os.name != "nt":
        if raw_text in ("/", "/dev", "/proc", "/sys") or raw_text.startswith(("/dev/", "/proc/", "/sys/")):
            return True
        if path_resolved == Path("/"):
            return True
        if any(path_resolved == root or path_resolved.is_relative_to(root) for root in BLOCKED_POSIX_ROOTS):
            return True
    return False


def _validate_regular_nonempty_file(path: Path, label: str) -> None:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists() or not path.is_file() or path.stat().st_size <= 0:
        raise ValueError(f"{label} eksik, boş veya normal dosya değil: {path}")


def _validate_compiler(cc: str) -> str:
    text = _require_clean_text(cc, "Derleyici (--cc)")
    if text != text.strip():
        raise ValueError("Derleyici (--cc) başında veya sonunda boşluk içeremez.")
    if text.startswith("-"):
        raise ValueError(f"Derleyici (--cc) seçenek gibi başlayamaz: {text}")
    if _has_windows_device_name(text):
        raise ValueError(f"Derleyici (--cc) aygıt yolu olamaz: {text}")
    if "/" in text or "\\" in text:
        path = Path(text)
        if os.name != "nt" and (text in ("/", "/dev", "/proc", "/sys") or text.startswith(("/dev/", "/proc/", "/sys/"))):
            raise ValueError(f"Derleyici (--cc) sistem/aygıt yolu olamaz: {text}")
        if not path.exists() or not path.is_file():
            raise ValueError(f"Derleyici (--cc) bulunamadı veya normal dosya değil: {text}")
        resolved = path.resolve()
        if _is_blocked_system_path(resolved, text):
            raise ValueError(f"Derleyici (--cc) sistem/aygıt yolu olamaz: {text}")
        if os.name == "posix" and not os.access(path, os.X_OK):
            raise ValueError(f"Derleyici (--cc) çalıştırılabilir değil: {text}")
        return text
    if shutil.which(text) is None:
        raise ValueError(f"Derleyici (--cc) PATH içinde bulunamadı: {text}")
    return text


def _validate_archive_member_name(name: str, extract_root: Path, label: str) -> None:
    if not name or "\x00" in name or "\\" in name:
        raise ValueError(f"{label} geçersiz üye adı içeriyor: {name!r}")
    if name.startswith("/") or re.match(r"^[A-Za-z]:", name):
        raise ValueError(f"{label} mutlak veya sürücülü üye yolu içeriyor: {name!r}")
    parts = PurePosixPath(name).parts
    if ".." in parts:
        raise ValueError(f"{label} üst dizin kaçışı içeriyor: {name!r}")
    dest = (extract_root / Path(*parts)).resolve() if parts else extract_root
    if dest != extract_root and not dest.is_relative_to(extract_root):
        raise ValueError(f"{label} hedef dizin dışına çıkıyor: {name!r}")


def _safe_unpack_archive(archive: Path, extract_dir: Path, suffix: str) -> None:
    extract_dir.mkdir(parents=True, exist_ok=True)
    extract_root = extract_dir.resolve()
    if suffix == ".tar.gz":
        with tarfile.open(archive, "r:gz") as tf:
            members = tf.getmembers()
            if not members:
                raise ValueError("CPack arşivi boş.")
            for member in members:
                if not (member.isfile() or member.isdir()):
                    raise ValueError(f"Arşiv desteklenmeyen öğe (bağlantı/aygıt) içeriyor: {member.name!r}")
                _validate_archive_member_name(member.name, extract_root, "Arşiv")
            if hasattr(tarfile, "data_filter"):
                tf.extractall(path=extract_root, members=members, filter="data")
            else:
                tf.extractall(path=extract_root, members=members)
    elif suffix == ".zip":
        with zipfile.ZipFile(archive, "r") as zf:
            infos = zf.infolist()
            if not infos:
                raise ValueError("CPack arşivi boş.")
            for info in infos:
                unix_mode = (info.external_attr >> 16) & 0o170000
                if unix_mode == 0o120000:
                    raise ValueError(f"Arşiv sembolik bağlantı içeriyor: {info.filename!r}")
                _validate_archive_member_name(info.filename, extract_root, "Arşiv")
            zf.extractall(path=extract_root)
    else:
        raise ValueError(f"Desteklenmeyen arşiv biçimi: {suffix}")


def _run_checked(cmd: list[str], cwd: Path, label: str) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(cmd, cwd=cwd, text=True, capture_output=True, check=False)
    if result.returncode != 0:
        detail = (result.stderr or result.stdout).strip()
        raise ValueError(f"{label} başarısız (kod {result.returncode}): {detail}")
    return result


def _collect_leak_needles(root_resolved: Path, build_resolved: Path, cache_text: str) -> list[str]:
    needles = {
        root_resolved.as_posix(),
        str(root_resolved),
        build_resolved.as_posix(),
        str(build_resolved),
        "_deps/",
        "_deps\\",
    }
    for line in cache_text.splitlines():
        match = re.match(r"^MATHOT_DEPS_DIR:[A-Z]+=(.+)$", line)
        if match:
            raw_deps = match.group(1).strip()
            if raw_deps:
                needles.add(raw_deps)
                try:
                    deps_resolved = Path(raw_deps).resolve()
                    needles.add(deps_resolved.as_posix())
                    needles.add(str(deps_resolved))
                except OSError:
                    pass
    return sorted(n for n in needles if n)


def _check_no_local_path_leaks(
    prefix: Path,
    package: Path,
    share: Path,
    needles: list[str],
) -> None:
    case_fold = sys.platform == "win32"
    folded_needles = [n.lower() for n in needles] if case_fold else needles

    cmake_files = sorted(p for p in package.glob("*.cmake") if p.is_file())
    if not cmake_files:
        raise ValueError("lib/cmake/mathot içinde .cmake dosyası bulunamadı.")

    scan_files: list[tuple[Path, bool]] = [(f, True) for f in cmake_files]
    inc_dir = prefix / "include"
    if inc_dir.is_dir():
        scan_files.extend((f, False) for f in sorted(inc_dir.rglob("*.h")) if f.is_file())
    pack_tool = share / "tools" / "pack.py"
    scan_files.append((pack_tool, False))
    consumer_dir = share / "consumer"
    scan_files.extend((f, False) for f in sorted(consumer_dir.rglob("*")) if f.is_file())

    for file_path, strict_cmake in scan_files:
        text = file_path.read_text(encoding="utf-8")
        haystack = text.lower() if case_fold else text
        for needle in folded_needles:
            if needle in haystack:
                raise ValueError(f"Yerel yol sızıntısı {file_path}")
        if strict_cmake and LEAK_PATTERN.search(text):
            raise ValueError(f"Yerel yol sızıntısı {file_path}")


def _write_archive_atomic(src: Path, dest: Path) -> None:
    if dest.is_symlink() or (dest.exists() and not dest.is_file()):
        raise ValueError(f"Hedef arşiv yolu normal dosya değil veya sembolik bağlantı: {dest}")
    tmp_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb",
            dir=dest.parent,
            prefix=".tuketici-pkg-",
            suffix=".part",
            delete=False,
        ) as dst:
            tmp_path = Path(dst.name)
            with src.open("rb") as reader:
                shutil.copyfileobj(reader, dst)
            dst.flush()
            os.fsync(dst.fileno())
        if dest.is_symlink() or (dest.exists() and not dest.is_file()):
            raise ValueError(f"Hedef arşiv yolu normal dosya değil veya sembolik bağlantı: {dest}")
        os.replace(tmp_path, dest)
        tmp_path = None
        if os.name == "posix":
            dir_fd: int | None = None
            try:
                dir_fd = os.open(dest.parent, os.O_RDONLY)
                os.fsync(dir_fd)
            except OSError:
                pass
            finally:
                if dir_fd is not None:
                    os.close(dir_fd)
    finally:
        if tmp_path is not None and tmp_path.exists():
            try:
                tmp_path.unlink()
            except OSError:
                pass


def _compare_result_codes(root: Path, work: Path,
                          configure: Callable[[Path, Path], list[str]]) -> None:
    """1.0.0 kaynakları ve kurulu paket için aynı C23 sonuç izini karşılaştır."""
    source = work / "result-source"
    binary = work / "result-build"
    source.mkdir()
    probe = root / "tests" / "compat"
    if probe.is_symlink() or not probe.is_dir():
        raise ValueError("Sonuç karşılaştırma dizini bulunamadı veya bağlantı.")
    for name in ("results.c", "abi_compat.c", "CMakeLists.txt"):
        _validate_regular_nonempty_file(probe / name, name)
        shutil.copyfile(probe / name, source / name)
    old = PREVIOUS_RELEASES["1.0.0"]
    for name in ("include/mathot/log.h", "include/mathot/math2.h", "include/mathot/input.h",
                 "src/core/log.c", "src/math/math2.c", "src/input/input.c", "tests/log.c"):
        git = subprocess.run(["git", "show", f"{old}:{name}"], cwd=root, capture_output=True)
        if git.returncode or not git.stdout:
            raise ValueError(f"1.0.0 sonuç kaynağı okunamadı: {name}. Tam Git geçmişi gerekli.")
        dest = source / "old" / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(git.stdout)
    _run_checked(configure(source, binary), cwd=work, label="Sonuç karşılaştırma yapılandırması")
    _run_checked(["cmake", "--build", str(binary), "--parallel", "1"], cwd=work,
                 label="Sonuç karşılaştırma derlemesi")

    def execute(name: str) -> list[str]:
        exe = binary / (name + (".exe" if sys.platform == "win32" else ""))
        _validate_regular_nonempty_file(exe, name)
        return _run_checked([str(exe)], cwd=work, label=name).stdout.splitlines()

    execute("legacy_log")
    abi_lines = execute("abi_compat")
    if not any(line.startswith("ABI_COMPAT_PHASE25_OK") for line in abi_lines):
        raise ValueError(f"ABI uyumluluk doğrulaması geçmedi: {abi_lines!r}")
    baseline = execute("reference")
    current = execute("current")
    if len(baseline) != 19 or len(current) != len(baseline):
        raise ValueError(f"Eksik sonuç izi: 1.0.0={len(baseline)}, paket={len(current)}")
    for before, after in zip(baseline, current):
        if before != after:
            raise ValueError(f"Sonuç kodu değişti: {before!r} / {after!r}")
    print(f"Result compatibility 1.0.0 OK ({len(baseline)} cases, legacy_log)")
    print("ABI compatibility Phase 2.5 OK (abi_compat)")


def verify_consumer_package(
    build_dir: Path | str,
    cc: str,
    config: str = "Release",
    *,
    migration: bool = False,
    require_clean: bool = False,
    root: Path | str | None = None,
) -> Path:
    build_text = _require_clean_text(build_dir, "Derleme dizini")
    config_text = _require_clean_text(config, "Yapılandırma (--config)")
    if config_text not in VALID_CONFIGS:
        raise ValueError(
            f"Geçersiz yapılandırma (--config): {config_text!r} ({', '.join(VALID_CONFIGS)})"
        )
    cc_checked = _validate_compiler(cc)

    required_tools = ["cpack", "cmake", "ctest", "ninja"]
    if migration or require_clean:
        required_tools.append("git")
    for tool in required_tools:
        if shutil.which(tool) is None:
            raise ValueError(f"Gerekli araç PATH içinde bulunamadı: {tool}")

    if root is None:
        root_raw = Path(__file__).resolve().parents[1]
    else:
        root_raw = Path(_require_clean_text(root, "Kök dizin"))
    if root_raw.is_symlink() or not root_raw.exists() or not root_raw.is_dir():
        raise ValueError(f"Kök dizin bulunamadı, klasör değil veya sembolik bağlantı: {root_raw}")
    root_resolved = root_raw.resolve()

    version_file = root_resolved / "VERSION"
    _validate_regular_nonempty_file(version_file, "VERSION")
    version = version_file.read_text(encoding="utf-8").strip()
    if not VERSION_RE.fullmatch(version):
        raise ValueError(f"Geçersiz VERSION değeri: {version!r}")

    fixtures_dir = root_resolved / "tests" / "fixtures"
    if fixtures_dir.is_symlink() or not fixtures_dir.exists() or not fixtures_dir.is_dir():
        raise ValueError(f"tests/fixtures bulunamadı, klasör değil veya sembolik bağlantı: {fixtures_dir}")
    for entry in fixtures_dir.rglob("*"):
        if entry.is_symlink():
            raise ValueError(f"tests/fixtures içinde sembolik bağlantı kabul edilmez: {entry}")

    if require_clean:
        if not (root_resolved / ".git").exists():
            raise ValueError(f"Temiz ağaç doğrulaması için Git deposu bulunamadı: {root_resolved}")
        status_proc = _run_checked(
            ["git", "status", "--porcelain", "--untracked-files=all"],
            cwd=root_resolved,
            label="git status",
        )
        if status_proc.stdout.strip():
            raise ValueError("Git çalışma ağacı kirli; temiz çalışma ağacı gerekli.")

    build_raw = Path(build_text)
    if build_raw.is_symlink() or not build_raw.exists() or not build_raw.is_dir():
        raise ValueError(f"Derleme dizini bulunamadı, klasör değil veya sembolik bağlantı: {build_raw}")
    build_resolved = build_raw.resolve()
    if _is_blocked_system_path(build_resolved, build_text):
        raise ValueError(f"Sistem veya aygıt yolu derleme dizini olarak kullanılamaz: {build_text}")
    if build_resolved == root_resolved or any(
        build_resolved == (root_resolved / sub) or build_resolved.is_relative_to(root_resolved / sub)
        for sub in PROTECTED_REPO_SUBDIRS
    ):
        raise ValueError(f"Derleme dizini depo kaynağıyla çakışıyor: {build_resolved}")

    cache_file = build_resolved / "CMakeCache.txt"
    cpack_config = build_resolved / "CPackConfig.cmake"
    _validate_regular_nonempty_file(cache_file, "CMakeCache.txt")
    _validate_regular_nonempty_file(cpack_config, "CPackConfig.cmake")
    cache_text = cache_file.read_text(encoding="utf-8")
    if "CMAKE_PROJECT_NAME:STATIC=mathot" not in cache_text:
        raise ValueError("CMakeCache.txt mathot projesine ait değil.")

    suffix = ".zip" if sys.platform == "win32" else ".tar.gz"
    for existing in build_resolved.glob(f"mathot-{version}-*{suffix}"):
        if existing.is_symlink() or not existing.is_file():
            raise ValueError(f"Mevcut arşiv yolu normal dosya değil veya sembolik bağlantı: {existing}")

    needles = _collect_leak_needles(root_resolved, build_resolved, cache_text)

    with tempfile.TemporaryDirectory(prefix="mathot-consumer-") as tmp:
        work = Path(tmp)
        cpack_out = work / "out"
        _run_checked(
            ["cpack", "-C", config_text, "-B", str(cpack_out)],
            cwd=build_resolved,
            label="cpack",
        )
        matches = sorted(cpack_out.glob(f"mathot-{version}-*{suffix}"))
        if len(matches) != 1:
            raise ValueError(
                f"Beklenen tek CPack arşivi bulunamadı ({len(matches)} eşleşme): mathot-{version}-*{suffix}"
            )
        archive = matches[0]
        _validate_regular_nonempty_file(archive, "CPack arşivi")

        dest_archive = build_resolved / archive.name
        if dest_archive.is_symlink() or (dest_archive.exists() and not dest_archive.is_file()):
            raise ValueError(f"Hedef arşiv yolu normal dosya değil veya sembolik bağlantı: {dest_archive}")

        extract_dir = work / "new prefix"
        _safe_unpack_archive(archive, extract_dir, suffix)
        top_entries = list(extract_dir.iterdir())
        if len(top_entries) != 1 or top_entries[0].is_symlink() or not top_entries[0].is_dir():
            raise ValueError("CPack arşivi tek bir kök klasör içermeli.")
        prefix = top_entries[0]
        for entry in prefix.rglob("*"):
            if entry.is_symlink():
                raise ValueError(f"Arşiv içinde sembolik bağlantı kabul edilmez: {entry}")

        package = prefix / "lib" / "cmake" / "mathot"
        if not package.is_dir():
            raise ValueError("Arşivde lib/cmake/mathot klasörü eksik.")
        _validate_regular_nonempty_file(package / "mathotConfig.cmake", "mathotConfig.cmake")
        _validate_regular_nonempty_file(package / "mathotConfigVersion.cmake", "mathotConfigVersion.cmake")

        share = prefix / "share" / "mathot"
        _validate_regular_nonempty_file(share / "tools" / "pack.py", "share/mathot/tools/pack.py")
        _validate_regular_nonempty_file(share / "consumer" / "CMakeLists.txt", "share/mathot/consumer/CMakeLists.txt")
        _validate_regular_nonempty_file(share / "consumer" / "main.c", "share/mathot/consumer/main.c")

        _check_no_local_path_leaks(prefix, package, share, needles)

        media = work / "sample.pak"
        _run_checked(
            [sys.executable, str(share / "tools" / "pack.py"), str(fixtures_dir), str(media)],
            cwd=work,
            label="tools/pack.py",
        )
        expected = [f"mathot {version}"]
        for opt in ("GRAPHICS", "AUDIO", "FILES"):
            if f"MATHOT_{opt}:BOOL=ON" in cache_text:
                expected.append(opt.lower())

        def configure(source: Path, binary: Path) -> list[str]:
            return [
                "cmake", "-G", "Ninja", "-S", str(source), "-B", str(binary),
                f"-Dmathot_DIR={package}", f"-DCMAKE_C_COMPILER={cc_checked}",
                f"-DCMAKE_BUILD_TYPE={config_text}",
            ]

        def verify(source: Path, binary: Path) -> None:
            _run_checked(configure(source, binary), cwd=work, label="cmake configure")
            _run_checked(["cmake", "--build", str(binary)], cwd=work, label="cmake build")
            _run_checked(
                ["ctest", "--test-dir", str(binary), "--output-on-failure", "--no-tests=error"],
                cwd=work,
                label="ctest",
            )
            exe = binary / ("consumer.exe" if sys.platform == "win32" else "consumer")
            if exe.is_symlink() or not exe.is_file():
                raise ValueError(f"Tüketici ikilisi üretilmedi: {exe}")
            run_res = _run_checked([str(exe), str(media)], cwd=work, label="consumer")
            lines = run_res.stdout.splitlines()
            if lines != expected:
                raise ValueError(f"Beklenen {expected}, alınan {lines}")

        def reject(source: Path, requested: str) -> None:
            result = subprocess.run(
                configure(source, work / f"reject-{requested}"),
                cwd=work,
                text=True,
                capture_output=True,
                check=False,
            )
            if not result.returncode or requested not in result.stderr or "mathotConfig.cmake" not in result.stderr:
                raise ValueError(f"Sürüm reddi doğrulanamadı ({requested})\n{result.stderr}")

        source = work / "consumer"
        shutil.copytree(share / "consumer", source)
        verify(source, work / "bin")

        cmake_file = source / "CMakeLists.txt"
        consumer_cmake = cmake_file.read_text(encoding="utf-8")
        current_pin = f"required_version {version}"
        if consumer_cmake.count(current_pin) != 1:
            raise ValueError(f"Tüketici CMakeLists.txt içinde beklenen tek sürüm sabitlemesi yok: {current_pin}")
        cmake_file.write_text(
            consumer_cmake.replace(current_pin, "required_version 99.0.0", 1),
            encoding="utf-8",
        )
        reject(source, "99.0.0")

        if migration:
            _compare_result_codes(root_resolved, work, configure)
            minimum = work / "minimum"
            minimum.mkdir()
            major_req = f"{version.split('.', 1)[0]}.0"
            for requested in (major_req, "0.9"):
                (minimum / "CMakeLists.txt").write_text(
                    "cmake_minimum_required(VERSION 3.25)\n"
                    "project(minimum LANGUAGES C)\n"
                    f'find_package(mathot {requested} CONFIG REQUIRED PATHS "${{mathot_DIR}}" NO_DEFAULT_PATH)\n',
                    encoding="utf-8",
                )
                if requested == major_req:
                    _run_checked(configure(minimum, work / "compatible"), cwd=work, label="minimum compatible")
                else:
                    reject(minimum, requested)

            for old, commit in PREVIOUS_RELEASES.items():
                client = work / f"consumer-{old}"
                client.mkdir()
                for name in ("main.c", "CMakeLists.txt"):
                    proc = subprocess.run(
                        ["git", "show", f"{commit}:examples/consumer/{name}"],
                        cwd=root_resolved,
                        capture_output=True,
                        check=False,
                    )
                    if proc.returncode != 0 or not proc.stdout:
                        raise ValueError(f"Önceki tüketici dosyası alınamadı ({old}/{name}): {proc.stderr.decode('utf-8', 'replace').strip()}")
                    (client / name).write_bytes(proc.stdout)
                config_file = client / "CMakeLists.txt"
                original = config_file.read_text(encoding="utf-8")
                pin = f"set(required_version {old})"
                if original.count(pin) != 1:
                    raise ValueError(f"Beklenmeyen sürüm sabitlemesi {old}")
                reject(client, old)
                config_file.write_text(
                    original.replace(pin, f"set(required_version {version})", 1),
                    encoding="utf-8",
                )
                verify(client, work / f"bin-{old}")
                print(f"Migration {old} -> {version} OK", expected)

            for old, commit in UNCHANGED_2X_CONSUMERS.items():
                client = work / f"consumer-unchanged-{old}"
                client.mkdir()
                for name in ("main.c", "CMakeLists.txt"):
                    proc = subprocess.run(
                        ["git", "show", f"{commit}:examples/consumer/{name}"],
                        cwd=root_resolved,
                        capture_output=True,
                        check=False,
                    )
                    if proc.returncode != 0 or not proc.stdout:
                        raise ValueError(
                            f"2.x tüketici dosyası alınamadı ({old}/{name}): "
                            f"{proc.stderr.decode('utf-8', 'replace').strip()}"
                        )
                    (client / name).write_bytes(proc.stdout)
                config_file = client / "CMakeLists.txt"
                original = config_file.read_text(encoding="utf-8")
                pin = f"set(required_version {old})"
                if original.count(pin) != 1:
                    raise ValueError(f"Beklenmeyen 2.x sürüm sabitlemesi {old}")
                if old == version:
                    # Aynı sürümde hem CMakeLists.txt hem main.c tek bayt değişmeden derlenir.
                    verify(client, work / f"bin-unchanged-{old}")
                    print(f"Unchanged {old} consumer OK", expected)
                else:
                    reject(client, old)
                    config_file.write_text(
                        original.replace(pin, f"set(required_version {version})", 1),
                        encoding="utf-8",
                    )
                    verify(client, work / f"bin-unchanged-{old}")
                    print(f"Migration {old} -> {version} OK (unchanged C)", expected)

        _write_archive_atomic(archive, dest_archive)
        print(platform.system(), config_text, expected, "99.0.0 reddedildi", archive.name)
        return dest_archive


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("build")
    parser.add_argument("--cc", required=True)
    parser.add_argument("--config", default="Release")
    parser.add_argument(
        "--migration",
        action="store_true",
        help="Önceki tüketicileri Git geçmişinden alıp yeni arşivle sına.",
    )
    parser.add_argument(
        "--require-clean",
        action="store_true",
        help="Çalıştırmadan önce Git çalışma ağacının temiz olmasını zorunlu kıl.",
    )
    parser.add_argument("--root", default=None)
    args = parser.parse_args(argv)
    try:
        verify_consumer_package(
            args.build,
            args.cc,
            args.config,
            migration=args.migration,
            require_clean=args.require_clean,
            root=args.root,
        )
    except (ValueError, OSError, subprocess.SubprocessError, tarfile.TarError, zipfile.BadZipFile) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
