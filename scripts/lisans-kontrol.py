"""Depo lisans kaydını ve üretilen paketlerin gerçek içeriğini karşılaştır."""
import argparse
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import sys
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
CANONICAL_LICENSES = (
    "VMA.txt",
    "tomlc17.txt",
    "stb_image.txt",
    "miniaudio.txt",
    "Tracy.txt",
    "SDL3.txt",
)
REPO_LINKS = (
    "licenses/VMA.txt",
    "licenses/tomlc17.txt",
    "licenses/stb_image.txt",
    "licenses/miniaudio.txt",
    "licenses/Tracy.txt",
    "licenses/SDL3.txt",
    "../assets/editor/OFL.txt",
)
CMAKE_DEP_MARKERS = (
    ("vma/vk_mem_alloc.h", "VMA.txt"),
    ("toml/tomlc17.c", "tomlc17.txt"),
    ("stb/stb_image.h", "stb_image.txt"),
    ("miniaudio/miniaudio.h", "miniaudio.txt"),
    ("tracy-0.15.1.tar.gz", "Tracy.txt"),
    ("SDL3", "SDL3.txt"),
)
BLOCKED_POSIX_ROOTS = (Path("/dev"), Path("/proc"), Path("/sys"))
WIN_DEVICE_STEMS = frozenset(
    {"CON", "PRN", "AUX", "NUL"}
    | {f"COM{i}" for i in range(1, 10)}
    | {f"LPT{i}" for i in range(1, 10)}
)
STALE_MARKER = b"DejaVu Sans"
VALID_KINDS = ("auto", "sdk", "linux-apps", "windows-apps", "game", "windows-gpu")


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _has_reserved_win_name(raw_text: str) -> bool:
    for part in raw_text.replace("\\", "/").split("/"):
        if not part or part in (".", ".."):
            continue
        stem = part.rstrip(" .").split(".", 1)[0].upper()
        if stem in WIN_DEVICE_STEMS:
            return True
    return False


def _validate_path_text(raw: Path | str, label: str) -> Path:
    text = os.fspath(raw)
    if not isinstance(text, str) or not text.strip():
        raise ValueError(f"{label} boş veya geçersiz.")
    if any(ch in text for ch in ("\x00", "\r", "\n")):
        raise ValueError(f"{label} geçersiz denetim karakteri içeriyor.")
    if _has_reserved_win_name(text):
        raise ValueError(f"{label} ayrılmış aygıt adı içeriyor: {text}")
    normalized = text.replace("\\", "/")
    if (
        os.name != "nt"
        and (
            normalized == "/"
            or normalized in ("/dev", "/proc", "/sys")
            or normalized.startswith(("/dev/", "/proc/", "/sys/"))
        )
    ):
        raise ValueError(f"Sistem veya aygıt yolu kullanılamaz: {text}")
    return Path(text)


def _check_no_symlinks_on_path(path: Path, label: str) -> Path:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists():
        raise ValueError(f"{label} bulunamadı: {path}")
    st = os.lstat(path)
    if stat.S_ISLNK(st.st_mode):
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not (stat.S_ISREG(st.st_mode) or stat.S_ISDIR(st.st_mode)):
        raise ValueError(f"{label} normal dosya veya klasör değil: {path}")
    resolved = path.resolve(strict=True)
    if os.name != "nt" and (
        resolved == Path("/")
        or any(resolved == r or resolved.is_relative_to(r) for r in BLOCKED_POSIX_ROOTS)
    ):
        raise ValueError(f"Sistem veya aygıt yolu kullanılamaz: {path}")
    return resolved


def _read_regular_bytes(path: Path, label: str, *, require_nonempty: bool = True) -> bytes:
    if path.is_symlink():
        raise ValueError(f"{label} sembolik bağlantı olamaz: {path}")
    if not path.exists():
        raise ValueError(f"{label} bulunamadı: {path}")
    st = os.lstat(path)
    if not stat.S_ISREG(st.st_mode):
        raise ValueError(f"{label} normal dosya değil: {path}")
    data = path.read_bytes()
    if require_nonempty and not data:
        raise ValueError(f"{label} boş: {path}")
    return data


def _validate_archive_member(name: str, label: str) -> str:
    if not name or "\x00" in name or "\\" in name:
        raise ValueError(f"{label} geçersiz üye adı içeriyor: {name!r}")
    if name.startswith("/") or re.match(r"^[A-Za-z]:", name):
        raise ValueError(f"{label} mutlak veya sürücülü üye yolu içeriyor: {name!r}")
    norm = name.rstrip("/")
    parts = PurePosixPath(norm).parts if norm else ()
    if ".." in parts:
        raise ValueError(f"{label} üst dizin kaçışı içeriyor: {name!r}")
    return "/".join(p for p in parts if p != ".")


def _load_package_entries(pkg_path: Path) -> tuple[dict[str, bytes], str]:
    resolved = _check_no_symlinks_on_path(pkg_path, "Paket yolu")
    if resolved.is_dir():
        files: dict[str, bytes] = {}
        for item in sorted(resolved.rglob("*")):
            if item.is_symlink():
                raise ValueError(f"Paket klasöründe sembolik bağlantı kabul edilmez: {item}")
            rel = item.relative_to(resolved).as_posix()
            st = os.lstat(item)
            if stat.S_ISDIR(st.st_mode):
                continue
            if not stat.S_ISREG(st.st_mode):
                raise ValueError(f"Paket klasöründe desteklenmeyen öğe: {rel}")
            files[rel] = item.read_bytes()
        if not files:
            raise ValueError("Paket klasörü boş.")
        return files, "dir"

    lower = resolved.name.lower()
    if lower.endswith((".tar.gz", ".tgz")):
        files = {}
        seen: set[str] = set()
        with tarfile.open(resolved, "r:gz") as tf:
            members = tf.getmembers()
            if not members:
                raise ValueError("tar.gz arşivi boş.")
            for m in members:
                norm = _validate_archive_member(m.name, "tar.gz")
                if not norm:
                    continue
                if m.issym() or m.islnk():
                    raise ValueError(f"tar.gz arşivinde bağlantı kabul edilmez: {m.name!r}")
                if not (m.isfile() or m.isdir()):
                    raise ValueError(f"tar.gz arşivinde desteklenmeyen öğe türü: {m.name!r}")
                if norm in seen:
                    raise ValueError(f"tar.gz arşivinde yinelenen öğe: {norm!r}")
                seen.add(norm)
                if m.isfile():
                    fp = tf.extractfile(m)
                    if fp is None:
                        raise ValueError(f"tar.gz öğesi okunamadı: {m.name!r}")
                    files[norm] = fp.read()
        if not files:
            raise ValueError("tar.gz arşivinde dosya yok.")
        return files, "tar.gz"

    if lower.endswith(".zip"):
        files = {}
        seen = set()
        with zipfile.ZipFile(resolved, "r") as zf:
            if zf.testzip() is not None:
                raise ValueError("ZIP arşivi bozuk (CRC hatası).")
            infos = zf.infolist()
            if not infos:
                raise ValueError("ZIP arşivi boş.")
            for zi in infos:
                norm = _validate_archive_member(zi.filename, "ZIP")
                if not norm:
                    continue
                unix_mode = (zi.external_attr >> 16) & 0o170000
                if unix_mode == 0o120000:
                    raise ValueError(f"ZIP arşivinde sembolik bağlantı kabul edilmez: {zi.filename!r}")
                if zi.is_dir():
                    if norm in seen:
                        raise ValueError(f"ZIP arşivinde yinelenen dizin: {norm!r}")
                    seen.add(norm)
                    continue
                if unix_mode not in (0, 0o100000):
                    raise ValueError(f"ZIP arşivinde desteklenmeyen öğe türü: {zi.filename!r}")
                if norm in seen:
                    raise ValueError(f"ZIP arşivinde yinelenen öğe: {norm!r}")
                seen.add(norm)
                files[norm] = zf.read(zi.filename)
        if not files:
            raise ValueError("ZIP arşivinde dosya yok.")
        return files, "zip"

    raise ValueError(f"Desteklenmeyen paket biçimi (dizin, .tar.gz veya .zip bekleniyor): {pkg_path}")


def _unwrap_single_root(files: dict[str, bytes]) -> dict[str, bytes]:
    tops = {k.split("/", 1)[0] for k in files}
    if len(tops) == 1 and all("/" in k for k in files):
        prefix = next(iter(tops)) + "/"
        return {k[len(prefix):]: v for k, v in files.items()}
    return files


def _load_canonical(root: Path) -> tuple[bytes, dict[str, bytes], bytes]:
    readme = _read_regular_bytes(root / "third_party/README.md", "third_party/README.md")
    lic_dir = root / "third_party/licenses"
    _check_no_symlinks_on_path(lic_dir, "third_party/licenses")
    if not lic_dir.is_dir():
        raise ValueError(f"third_party/licenses bir klasör değil: {lic_dir}")
    canon: dict[str, bytes] = {}
    for name in CANONICAL_LICENSES:
        canon[name] = _read_regular_bytes(lic_dir / name, f"third_party/licenses/{name}")
    ofl = _read_regular_bytes(root / "assets/editor/OFL.txt", "assets/editor/OFL.txt")
    return readme, canon, ofl


def audit_repo(root_raw: Path | str) -> dict:
    root = _check_no_symlinks_on_path(_validate_path_text(root_raw, "Kök dizin"), "Kök dizin")
    if not root.is_dir():
        raise ValueError(f"Kök dizin bir klasör değil: {root}")
    readme_bytes, canon, ofl = _load_canonical(root)
    readme_text = readme_bytes.decode("utf-8", errors="strict")

    lic_dir = root / "third_party/licenses"
    disk_txts = set()
    for entry in sorted(lic_dir.iterdir()):
        if entry.is_symlink():
            raise ValueError(f"third_party/licenses içinde sembolik bağlantı kabul edilmez: {entry}")
        if entry.is_file() and entry.suffix == ".txt":
            disk_txts.add(entry.name)
    extra_txts = sorted(disk_txts - set(CANONICAL_LICENSES))
    if extra_txts:
        raise ValueError(f"third_party/licenses içinde kayıt dışı lisans dosyaları: {', '.join(extra_txts)}")

    missing_links = []
    for link in REPO_LINKS:
        if f"]({link})" not in readme_text:
            missing_links.append(link)
            continue
        target = (root / "third_party" / link).resolve()
        if not target.is_file() or target.stat().st_size <= 0:
            missing_links.append(link)
    if missing_links:
        raise ValueError(f"third_party/README.md içinde eksik veya kırık lisans bağlantısı: {', '.join(missing_links)}")

    cmake_text = _read_regular_bytes(root / "CMakeLists.txt", "CMakeLists.txt").decode("utf-8")
    debug_text = _read_regular_bytes(root / "cmake/Debug.cmake", "cmake/Debug.cmake").decode("utf-8")
    install_text = _read_regular_bytes(root / "cmake/Install.cmake", "cmake/Install.cmake").decode("utf-8")
    package_c = _read_regular_bytes(root / "examples/studio/package.c", "examples/studio/package.c")

    if STALE_MARKER in package_c:
        raise ValueError("examples/studio/package.c içinde eski 'DejaVu Sans' lisans metni bulundu.")

    combined_cmake = cmake_text + "\n" + debug_text
    missing_dep_lic = [
        lic for marker, lic in CMAKE_DEP_MARKERS if marker in combined_cmake and lic not in canon
    ]
    if missing_dep_lic:
        raise ValueError(f"CMake bağımlılıkları için eksik lisans dosyası: {', '.join(missing_dep_lic)}")

    missing_install = [
        token
        for token in (
            "third_party/README.md",
            "tomlc17.txt",
            "stb_image.txt",
            "miniaudio.txt",
            "VMA.txt",
            "Tracy.txt",
        )
        if token not in install_text
    ]
    if missing_install:
        raise ValueError(f"cmake/Install.cmake eksik lisans kurulumu: {', '.join(missing_install)}")

    if not ofl:
        raise ValueError("assets/editor/OFL.txt boş.")

    return {
        "ok": True,
        "mode": "repo",
        "notices": len(canon) + 1,
        "links": len(REPO_LINKS),
    }


def _detect_kind(raw_files: dict[str, bytes], unwrapped: dict[str, bytes]) -> str:
    if any(k.startswith("lib/cmake/mathot/") for k in unwrapped):
        return "sdk"
    if "CTestTestfile.cmake" in raw_files and "gpu-test.cmd" in raw_files:
        return "windows-gpu"
    if "mathot-editor.exe" in unwrapped:
        return "windows-apps"
    if "mathot-editor" in unwrapped:
        return "linux-apps"
    if "mathot-player" in unwrapped or "mathot-player.exe" in unwrapped:
        return "game"
    raise ValueError("Paket türü otomatik belirlenemedi; --kind ile belirtin.")


def _check_links_for_files(readme_bytes: bytes, expected_names: set[str], has_ofl: bool) -> list[str]:
    text = readme_bytes.decode("utf-8", errors="strict")
    errors = []
    if STALE_MARKER in readme_bytes:
        errors.append("third_party.md içinde eski 'DejaVu Sans' metni bulundu")
    for name in sorted(expected_names):
        if name == "OFL.txt":
            if has_ofl and "OFL.txt" not in text:
                errors.append("third_party.md içinde OFL.txt bağlantısı eksik")
        elif f"](licenses/{name})" not in text:
            errors.append(f"third_party.md içinde licenses/{name} bağlantısı eksik")
    return errors


def _compare_license_map(
    actual_map: dict[str, bytes],
    expected_map: dict[str, bytes],
    *,
    allow_extra: set[str] | None = None,
) -> tuple[list[str], list[str], list[str]]:
    allowed = allow_extra or set()
    missing = sorted(set(expected_map) - set(actual_map))
    extra = sorted(set(actual_map) - set(expected_map) - allowed)
    mismatch = []
    for name in sorted(set(expected_map) & set(actual_map)):
        if actual_map[name] != expected_map[name]:
            mismatch.append(name)
    return missing, extra, mismatch


def audit_package(pkg_raw: Path | str, kind: str, root_raw: Path | str) -> dict:
    if kind not in VALID_KINDS:
        raise ValueError(f"Geçersiz paket türü (--kind): {kind}")
    root = _check_no_symlinks_on_path(_validate_path_text(root_raw, "Kök dizin"), "Kök dizin")
    readme_canon, canon, ofl_canon = _load_canonical(root)
    raw_files, container = _load_package_entries(_validate_path_text(pkg_raw, "Paket yolu"))
    unwrapped = _unwrap_single_root(raw_files)

    resolved_kind = _detect_kind(raw_files, unwrapped) if kind == "auto" else kind
    missing: list[str] = []
    extra: list[str] = []
    mismatch: list[str] = []
    notes: list[str] = []
    matched = 0

    if resolved_kind == "sdk":
        targets_text = "\n".join(
            v.decode("utf-8", errors="ignore")
            for k, v in sorted(unwrapped.items())
            if k.startswith("lib/cmake/mathot/mathotTargets") and k.endswith(".cmake")
        )
        if not targets_text:
            raise ValueError("SDK paketinde lib/cmake/mathot/mathotTargets*.cmake bulunamadı.")
        has_files = "MATHOT_HAS_FILES" in targets_text
        has_audio = "MATHOT_HAS_AUDIO" in targets_text
        has_gfx = "MATHOT_HAS_GRAPHICS" in targets_text
        has_debug = "MATHOT_HAS_DEBUG" in targets_text
        lib_blobs = b"".join(
            v for k, v in unwrapped.items() if k.startswith("lib/") and k.endswith((".a", ".lib"))
        )
        has_tracy = has_debug and (b"___tracy_emit" in lib_blobs or b"TracyClient" in lib_blobs)

        expected: dict[str, bytes] = {}
        if has_files:
            expected["tomlc17.txt"] = canon["tomlc17.txt"]
            expected["stb_image.txt"] = canon["stb_image.txt"]
        if has_audio:
            expected["miniaudio.txt"] = canon["miniaudio.txt"]
        if has_gfx:
            expected["VMA.txt"] = canon["VMA.txt"]
        if has_tracy:
            expected["Tracy.txt"] = canon["Tracy.txt"]

        tp_key = "share/mathot/third_party.md"
        if tp_key not in unwrapped:
            missing.append(tp_key)
        elif unwrapped[tp_key] != readme_canon:
            mismatch.append(tp_key)
        else:
            notes.extend(_check_links_for_files(unwrapped[tp_key], set(expected), False))
            matched += 1

        actual = {
            k[len("share/mathot/licenses/"):]: v
            for k, v in unwrapped.items()
            if k.startswith("share/mathot/licenses/")
        }
        m, e, b = _compare_license_map(actual, expected)
        missing.extend(m)
        extra.extend(e)
        mismatch.extend(b)
        matched += len(set(expected) & set(actual)) - len(b)

    elif resolved_kind in ("linux-apps", "windows-apps", "game"):
        files = unwrapped
        if resolved_kind == "windows-apps":
            has_sdl = True
            if "SDL3.dll" not in files:
                raise ValueError("windows-apps paketinde SDL3.dll eksik.")
        elif resolved_kind == "linux-apps":
            has_sdl = False
        else:
            has_sdl = "SDL3.dll" in files

        has_ofl = "editor-data/OFL.txt" in files or "editor-data/type.png" in files
        expected = {
            "VMA.txt": canon["VMA.txt"],
            "tomlc17.txt": canon["tomlc17.txt"],
            "stb_image.txt": canon["stb_image.txt"],
            "miniaudio.txt": canon["miniaudio.txt"],
        }
        if has_sdl:
            expected["SDL3.txt"] = canon["SDL3.txt"]
        if has_ofl:
            expected["OFL.txt"] = ofl_canon

        tp_key = "LICENSES/third_party.md"
        if tp_key not in files:
            missing.append(tp_key)
        elif files[tp_key] != readme_canon:
            mismatch.append(tp_key)
        else:
            notes.extend(_check_links_for_files(files[tp_key], set(expected), has_ofl))
            matched += 1

        actual = {
            k[len("LICENSES/licenses/"):]: v
            for k, v in files.items()
            if k.startswith("LICENSES/licenses/")
        }
        m, e, b = _compare_license_map(actual, expected)
        missing.extend(m)
        extra.extend(e)
        mismatch.extend(b)
        matched += len(set(expected) & set(actual)) - len(b)

    elif resolved_kind == "windows-gpu":
        if "SDL3.dll" not in raw_files:
            raise ValueError("windows-gpu paketinde SDL3.dll eksik.")
        expected = {
            "VMA.txt": canon["VMA.txt"],
            "tomlc17.txt": canon["tomlc17.txt"],
            "stb_image.txt": canon["stb_image.txt"],
            "miniaudio.txt": canon["miniaudio.txt"],
            "SDL3.txt": canon["SDL3.txt"],
        }
        actual_top = {
            k[len("licenses/"):]: v
            for k, v in raw_files.items()
            if k.startswith("licenses/") and "/" not in k[len("licenses/"):]
        }
        ext_required = ("LLVM.txt", "Vulkan.md", "vulkan-1.def")
        m, e, b = _compare_license_map(actual_top, expected, allow_extra=set(ext_required))
        missing.extend(m)
        extra.extend(e)
        mismatch.extend(b)
        matched += len(set(expected) & set(actual_top)) - len(b)

        for req in ext_required:
            key = f"licenses/{req}"
            if key not in raw_files or not raw_files[key]:
                missing.append(key)
            else:
                matched += 1
        vulkan_lics = [k for k in raw_files if k.startswith("licenses/LICENSES/") and k.endswith(".txt") and raw_files[k]]
        if not vulkan_lics:
            missing.append("licenses/LICENSES/*.txt")
        else:
            matched += 1
        cmake_lic = "doc/cmake/LICENSE.rst"
        if cmake_lic not in raw_files or not raw_files[cmake_lic]:
            missing.append(cmake_lic)
        else:
            matched += 1

    if missing or extra or mismatch or notes:
        parts = []
        if missing:
            parts.append(f"eksik={','.join(missing)}")
        if extra:
            parts.append(f"fazla={','.join(extra)}")
        if mismatch:
            parts.append(f"icerik_farkli={','.join(mismatch)}")
        if notes:
            parts.append(f"not={'; '.join(notes)}")
        raise ValueError(f"Lisans uyuşmazlığı ({resolved_kind}): {' | '.join(parts)}")

    return {
        "ok": True,
        "mode": "package",
        "kind": resolved_kind,
        "container": container,
        "matched": matched,
        "missing": 0,
        "extra": 0,
        "byte_mismatch": 0,
    }


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--repo", action="store_true")
    group.add_argument("--package", default=None)
    parser.add_argument("--kind", choices=VALID_KINDS, default="auto")
    parser.add_argument("--root", default=str(ROOT))
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    try:
        if args.repo:
            if args.kind != "auto":
                parser.error("--repo ile --kind kullanılamaz.")
            report = audit_repo(args.root)
            if args.json:
                print(json.dumps(report, ensure_ascii=False))
            else:
                print(f"LICENSE_REPO_OK notices={report['notices']} links={report['links']}")
        else:
            report = audit_package(args.package, args.kind, args.root)
            if args.json:
                print(json.dumps(report, ensure_ascii=False))
            else:
                print(
                    f"LICENSE_AUDIT_OK kind={report['kind']} matched={report['matched']} "
                    "missing=0 extra=0 byte_mismatch=0"
                )
    except (ValueError, OSError, UnicodeDecodeError, tarfile.TarError, zipfile.BadZipFile) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
