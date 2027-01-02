"""Depodaki bildirimleri ve paketin kendi bağımlılık listesini karşılaştır."""

from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import sys
import tarfile
from typing import BinaryIO, NamedTuple
import zipfile
import zlib

from package_notices import CHUNK, MAX_NOTICE, RUNTIME, contains_tracy, notice_bytes, notice_index

ROOT = Path(__file__).resolve().parents[1]
CANONICAL_LICENSES = (*RUNTIME, "SDL3.txt", "Tracy.txt")
VALID_KINDS = ("auto", "sdk", "linux-apps", "windows-apps", "macos-apps", "game", "windows-gpu")
WIN_DEVICE = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\..*)?", re.I)
LIBRARIES = ("lib/libmathot.a", "lib/mathot.lib", "lib/libmathot.lib")
APPLICATIONS = ("mathot-editor", "mathot-editor.exe", "mathot-player", "mathot-player.exe")
TARGETS = "lib/cmake/mathot/mathotTargets.cmake"
GPU_FILES = {
    "doc/cmake/LICENSE.rst", "licenses/LLVM.txt", "licenses/Vulkan.md",
    "licenses/vulkan-1.def", "licenses/LICENSES/Apache-2.0.txt", "licenses/LICENSES/MIT.txt",
}
# İçerik karşılaştırması gerekenlerin dışında yalnız boyut ve Tracy işareti saklanır.
METADATA = {
    *GPU_FILES,
    TARGETS, "share/mathot/third_party.md", "LICENSES/third_party.md", "editor-data/OFL.txt",
    *(f"{prefix}/{name}" for prefix in ("share/mathot/licenses", "LICENSES/licenses", "licenses")
      for name in (*CANONICAL_LICENSES, "OFL.txt")),
}


class Entry(NamedTuple):
    size: int
    data: bytes = b""
    tracy: bool = False


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _checked_path(raw: Path | str) -> Path:
    text = os.fspath(raw)
    if not text.strip() or any(ord(c) < 32 for c in text):
        raise ValueError("Boş veya geçersiz yol.")
    path = Path(text).absolute()
    if any(WIN_DEVICE.fullmatch(p.rstrip(" .")) for p in path.parts):
        raise ValueError(f"Ayrılmış aygıt adı: {path}")
    for item in (path, *path.parents):
        if item.is_symlink() or getattr(item, "is_junction", lambda: False)():
            raise ValueError(f"Bağlantı kabul edilmez: {item}")
    path = path.resolve(strict=True)
    if path == path.parent or (os.name != "nt" and path.parts[1] in ("dev", "proc", "sys")):
        raise ValueError(f"Sistem dizini kullanılamaz: {path}")
    if not (path.is_file() or path.is_dir()):
        raise ValueError(f"Normal dosya veya klasör bekleniyor: {path}")
    return path


def _canonical(root: Path) -> dict[str, bytes]:
    base = _checked_path(root / "third_party/licenses")
    texts = {name: notice_bytes(base / name) for name in CANONICAL_LICENSES}
    texts["OFL.txt"] = notice_bytes(_checked_path(root / "assets/editor/OFL.txt"))
    return texts


def _gpu_hashes(root: Path) -> dict[str, str]:
    table = notice_bytes(root / "third_party/windows-gpu.sha256").decode("ascii")
    hashes = {}
    for row in table.splitlines():
        digest, _, name = row.partition("  ")
        if name not in GPU_FILES or name in hashes or not re.fullmatch(r"[0-9a-f]{64}", digest):
            raise ValueError("Geçersiz windows-gpu.sha256 kaydı.")
        hashes[name] = digest
    if hashes.keys() != GPU_FILES:
        raise ValueError("Eksik windows-gpu.sha256 kaydı.")
    return hashes


def audit_repo(root_raw: Path | str) -> dict:
    root = _checked_path(root_raw)
    texts = _canonical(root)
    _gpu_hashes(root)
    catalog = notice_bytes(root / "third_party/README.md").decode("utf-8")
    for entry in (root / "third_party/licenses").iterdir():
        if entry.is_symlink() or not entry.is_file() or entry.name not in CANONICAL_LICENSES:
            raise ValueError(f"Kayıt dışı bildirim: {entry.name}")
    links = [f"licenses/{name}" for name in CANONICAL_LICENSES] + ["../assets/editor/OFL.txt"]
    for link in links:
        if f"]({link})" not in catalog:
            raise ValueError(f"third_party/README.md içinde eksik bağlantı: {link}")
    install = notice_bytes(root / "cmake/Install.cmake").decode("utf-8")
    notices = notice_bytes(root / "cmake/Notices.cmake").decode("utf-8")
    for name in (*RUNTIME, "Tracy.txt"):
        if name not in install:
            raise ValueError(f"SDK kurulumu bildirim içermiyor: {name}")
    for name in texts:
        if name not in notices:
            raise ValueError(f"Editör bildirimi tanımlanmamış: {name}")
    package = notice_bytes(root / "apps/studio/package.c")
    if b"DejaVu Sans" in package or b"editor_notices.h" not in package:
        raise ValueError("Editör güncel bildirimleri kullanmıyor.")
    return {"ok": True, "mode": "repo", "notices": len(texts), "links": len(links)}


def _member_name(name: str, directory: bool) -> str:
    if not name or "\\" in name or ":" in name or any(ord(c) < 32 for c in name):
        raise ValueError(f"Geçersiz üye adı: {name!r}")
    if name.startswith("./"):
        name = name[2:]
    if directory and name in ("", "."):
        return ""
    if directory:
        name = name.removesuffix("/")
    if any(p in ("", ".", "..") or p.endswith((" ", ".")) or WIN_DEVICE.fullmatch(p)
           for p in name.split("/")):
        raise ValueError(f"Geçersiz üye yolu: {name!r}")
    return name


def _drain(stream: BinaryIO) -> None:
    while stream.read(CHUNK):
        pass


def _load_package_entries(path: Path) -> tuple[dict[str, Entry], str]:
    files: dict[str, Entry] = {}
    seen: set[str] = set()
    regular: set[str] = set()
    directories: set[str] = set()
    retained = 0

    def register(raw: str, directory: bool) -> str:
        name = _member_name(raw, directory)
        if not name:
            return name
        # Windows ZIP'i açıldığında bir sonraki üye önceki bildirimi
        # harf farkıyla ezmemeli. Dosya aynı zamanda klasör de olamaz.
        key = name.casefold() if container == "zip" or os.name == "nt" else name
        if key in seen:
            raise ValueError(f"Yinelenen üye: {name}")
        seen.add(key)
        parent = key.rpartition("/")[0]
        while parent:
            if parent in regular:
                raise ValueError(f"Dosya bir klasör olarak kullanılmış: {name}")
            if parent in directories:
                break
            directories.add(parent)
            parent = parent.rpartition("/")[0]
        if directory:
            directories.add(key)
        elif key in directories:
            raise ValueError(f"Klasör bir dosya olarak kullanılmış: {name}")
        else:
            regular.add(key)
        return name

    def record(name: str, size: int, stream: BinaryIO, *, verify_crc: bool = False) -> None:
        nonlocal retained
        # CPack ve uygulama arşivleri tek bir üst klasör içerebilir.
        keys = (name, name.partition("/")[2])
        if any(k in METADATA for k in keys):
            retained += size
            if size > MAX_NOTICE or retained > 32 * MAX_NOTICE:
                raise ValueError(f"Bildirim boyutu sınırı aşıldı: {name}")
            data = stream.read(size + 1)
            if len(data) != size:
                raise ValueError(f"Eksik arşiv üyesi: {name}")
            files[name] = Entry(size, data)
        else:
            binary = any(k in LIBRARIES or k in APPLICATIONS for k in keys)
            files[name] = Entry(size, tracy=binary and contains_tracy(stream))
        if verify_crc:
            _drain(stream)

    if path.is_dir():
        container = "dir"

        def visit(folder: Path) -> None:
            for item in folder.iterdir():
                mode = item.lstat().st_mode
                if getattr(item, "is_junction", lambda: False)():
                    raise ValueError(f"Paket klasöründe bağlantı: {item}")
                name = register(item.relative_to(path).as_posix(), stat.S_ISDIR(mode))
                if stat.S_ISDIR(mode):
                    visit(item)
                elif stat.S_ISREG(mode):
                    with item.open("rb") as stream:
                        record(name, os.fstat(stream.fileno()).st_size, stream)
                else:
                    raise ValueError(f"Desteklenmeyen klasör öğesi: {item}")
        visit(path)
    elif path.name.lower().endswith((".tar.gz", ".tgz")):
        container = "tar.gz"
        with gzip.open(path, "rb") as gz, tarfile.open(fileobj=gz, mode="r|") as archive:
            for member in archive:
                name = register(member.name, member.isdir())
                if member.isdir():
                    continue
                if not member.isfile():
                    raise ValueError(f"Desteklenmeyen tar üyesi: {name}")
                stream = archive.extractfile(member)
                if stream is None:
                    raise ValueError(f"Okunamayan tar üyesi: {name}")
                with stream:
                    record(name, member.size, stream)
            _drain(gz)  # Sondaki gzip uzunluğu ve CRC de doğrulansın.
    elif path.name.lower().endswith(".zip"):
        container = "zip"
        with zipfile.ZipFile(path) as archive:
            for item in archive.infolist():
                name = register(item.orig_filename, item.is_dir())
                mode = stat.S_IFMT(item.external_attr >> 16)
                if item.flag_bits & 1 or mode not in (0, stat.S_IFDIR if item.is_dir() else stat.S_IFREG):
                    raise ValueError(f"Desteklenmeyen ZIP üyesi: {name}")
                if item.is_dir():
                    if item.file_size:
                        raise ValueError(f"Dolu ZIP klasör girdisi: {name}")
                    continue
                with archive.open(item) as stream:
                    record(name, item.file_size, stream, verify_crc=True)
    else:
        raise ValueError(f"Dizin, .tar.gz, .tgz veya .zip bekleniyor: {path}")

    if not files:
        raise ValueError("Pakette dosya yok.")
    first = next(iter(files)).partition("/")[0] + "/"
    if all(k.startswith(first) for k in files):
        files = {k[len(first):]: entry for k, entry in files.items()}
    return files, container


def _detect_kind(files: dict[str, Entry]) -> str:
    if TARGETS in files:
        return "sdk"
    if "CTestTestfile.cmake" in files and "gpu-test.cmd" in files:
        return "windows-gpu"
    if "mathot-editor.exe" in files:
        return "windows-apps"
    if "editor.command" in files and "mathot-editor" in files:
        return "macos-apps"
    if "mathot-editor" in files:
        return "linux-apps"
    if "mathot-player" in files or "mathot-player.exe" in files:
        return "game"
    raise ValueError("Pakette tanınan bir SDK, editör, oyun veya GPU test kiti yok.")


def _required(files: dict[str, Entry], name: str) -> Entry:
    if name not in files or not files[name].size:
        raise ValueError(f"Eksik veya boş dosya: {name}")
    return files[name]


def _sdk_names(files: dict[str, Entry]) -> list[str]:
    targets = _required(files, TARGETS).data.decode("utf-8")
    definitions = re.findall(r'INTERFACE_COMPILE_DEFINITIONS\s+"([^"]*)"', targets)
    flags = set(re.findall(r"\bMATHOT_HAS_[A-Z_]+\b", ";".join(definitions)))
    libs = [_required(files, name) for name in LIBRARIES if name in files]
    if len(libs) != 1:
        raise ValueError("SDK içinde tek bir mathot statik kitaplığı bekleniyor.")
    names = []
    if "MATHOT_HAS_FILES" in flags:
        names.extend(("tomlc17.txt", "stb_image.txt"))
    if "MATHOT_HAS_GRAPHICS" in flags:
        names.append("stb_truetype.txt")
    if "MATHOT_HAS_AUDIO" in flags:
        if "MATHOT_HAS_FILES" not in flags:
            raise ValueError("Ses modülü dosya modülünü gerektirir.")
        names.append("miniaudio.txt")
    if libs[0].tracy:
        names.append("Tracy.txt")
    return names


def _app_names(files: dict[str, Entry], kind: str, canonical: dict[str, bytes]) -> list[str]:
    windows = "mathot-player.exe" in files
    if windows and "mathot-player" in files:
        raise ValueError("Birden fazla hedef sistem için oyuncu bulundu.")
    if kind != "game":
        if windows != (kind == "windows-apps"):
            raise ValueError("Editör ve oyuncu aynı hedef sisteme ait olmalı.")
        _required(files, "mathot-editor.exe" if windows else "mathot-editor")
    _required(files, "mathot-player.exe" if windows else "mathot-player")
    names = list(RUNTIME)
    sdl_dylib = any(
        Path(name).name.startswith("libSDL3") and name.endswith(".dylib") for name in files
    )
    if "SDL3.dll" in files or kind == "windows-apps":
        _required(files, "SDL3.dll")
        names.append("SDL3.txt")
    elif kind == "macos-apps" and sdl_dylib:
        names.append("SDL3.txt")
    if "editor-data/type.png" in files or "editor-data/OFL.txt" in files:
        if _required(files, "editor-data/OFL.txt").data != canonical["OFL.txt"]:
            raise ValueError("editor-data/OFL.txt içeriği farklı.")
        names.append("OFL.txt")
    if any(files[k].tracy for k in APPLICATIONS if k in files):
        names.append("Tracy.txt")
    return names


def audit_package(pkg_raw: Path | str, kind: str, root_raw: Path | str) -> dict:
    root = _checked_path(root_raw)
    canonical = _canonical(root)
    files, container = _load_package_entries(_checked_path(pkg_raw))
    detected = _detect_kind(files)
    if kind != "auto" and kind != detected:
        raise ValueError(f"Paket türü uyuşmuyor: beklenen {kind}, bulunan {detected}")
    kind = detected
    matched = 0
    extras: set[str] = set()
    if kind == "windows-gpu":
        prefix = "licenses/"
        _required(files, "SDL3.dll")
        names = [*RUNTIME, "SDL3.txt"]
        for path, digest in _gpu_hashes(root).items():
            if hashlib.sha256(_required(files, path).data).hexdigest() != digest:
                raise ValueError(f"GPU kiti bildiriminin içeriği farklı: {path}")
            if path.startswith(prefix):
                extras.add(path[len(prefix):])
            matched += 1
    else:
        base = "share/mathot/" if kind == "sdk" else "LICENSES/"
        prefix = base + "licenses/"
        names = _sdk_names(files) if kind == "sdk" else _app_names(files, kind, canonical)
        index = _required(files, base + "third_party.md")
        if index.data != notice_index(names):
            raise ValueError(f"{base}third_party.md paket içeriğiyle uyuşmuyor.")
        matched += 1

    actual = {k[len(prefix):]: v for k, v in files.items() if k.startswith(prefix)}
    missing = sorted(set(names) - actual.keys())
    extra = sorted(actual.keys() - set(names) - extras)
    mismatch = sorted(name for name in names if name in actual and actual[name].data != canonical[name])
    if missing or extra or mismatch:
        raise ValueError(f"Lisans uyuşmazlığı ({kind}): eksik={missing} fazla={extra} içerik={mismatch}")
    return {
        "ok": True, "mode": "package", "kind": kind, "container": container,
        "matched": matched + len(names), "missing": 0, "extra": 0, "byte_mismatch": 0,
    }


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--repo", action="store_true")
    group.add_argument("--package")
    parser.add_argument("--kind", choices=VALID_KINDS, default="auto")
    parser.add_argument("--root", default=str(ROOT))
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    try:
        if args.repo:
            if args.kind != "auto":
                parser.error("--repo ile --kind kullanılamaz.")
            report = audit_repo(args.root)
        else:
            report = audit_package(args.package, args.kind, args.root)
        if args.json:
            print(json.dumps(report, ensure_ascii=False))
        elif args.repo:
            print(f"LICENSE_REPO_OK notices={report['notices']} links={report['links']}")
        else:
            print(f"LICENSE_AUDIT_OK kind={report['kind']} matched={report['matched']} "
                  "missing=0 extra=0 byte_mismatch=0")
    except (ValueError, OSError, EOFError, RuntimeError, zlib.error, tarfile.TarError, zipfile.BadZipFile) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
