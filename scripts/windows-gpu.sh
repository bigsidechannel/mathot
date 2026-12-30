#!/usr/bin/env bash
# Linux x86-64 üzerinde Windows x64 Release testlerini çapraz derle.
set -euo pipefail

usage() {
  echo "Hata: Kullanım: bash scripts/windows-gpu.sh [--work-dir DIZIN] [--root KOK]" >&2
  exit 2
}

is_blocked_sys_path() {
  local raw="$1" resolved="$2"
  case "$raw" in
    /|/dev|/dev/*|/proc|/proc/*|/sys|/sys/*) return 0 ;;
  esac
  case "$resolved" in
    /|/dev|/dev/*|/proc|/proc/*|/sys|/sys/*) return 0 ;;
  esac
  return 1
}

is_protected_repo_path() {
  local resolved="$1" sub
  if [[ "$resolved" == "$root" ]]; then
    return 0
  fi
  for sub in include src docs scripts tests examples tools cmake assets third_party .git; do
    if [[ "$resolved" == "$root/$sub" || "$resolved" == "$root/$sub/"* ]]; then
      return 0
    fi
  done
  return 1
}

has_bad_control_chars() {
  local val="$1"
  [[ "$val" == *$'\n'* || "$val" == *$'\r'* ]]
}

fsync_file() {
  local target="$1"
  PYTHONDONTWRITEBYTECODE=1 python3 - "$target" <<'PY'
import os, sys
fd = os.open(sys.argv[1], os.O_RDONLY)
try:
    os.fsync(fd)
finally:
    os.close(fd)
PY
}

raw_root=""
raw_work=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --work-dir)
      if [[ $# -lt 2 || -z "${2}" ]]; then
        usage
      fi
      raw_work="$2"
      shift 2
      ;;
    --root)
      if [[ $# -lt 2 || -z "${2}" ]]; then
        usage
      fi
      raw_root="$2"
      shift 2
      ;;
    *)
      usage
      ;;
  esac
done

for cmd in curl sha256sum tar unzip cmake ninja glslc python3 realpath; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Hata: Gerekli araç bulunamadı: $cmd" >&2
    exit 1
  fi
done

if [[ -z "$raw_root" ]]; then
  script_dir="$(cd "$(dirname "$0")" && pwd)"
  raw_root="$script_dir/.."
fi

if [[ "$raw_root" =~ ^[[:space:]]*$ ]] || has_bad_control_chars "$raw_root"; then
  echo "Hata: Kök dizin boş veya geçersiz karakter içeriyor." >&2
  exit 1
fi
if [[ -L "$raw_root" || ! -d "$raw_root" ]]; then
  echo "Hata: Kök dizin bulunamadı, klasör değil veya sembolik bağlantı: $raw_root" >&2
  exit 1
fi
root="$(realpath -- "$raw_root")"
if is_blocked_sys_path "$raw_root" "$root"; then
  echo "Hata: Sistem veya aygıt yolu kök dizin olamaz: $raw_root" >&2
  exit 1
fi
for required_file in "$root/CMakeLists.txt" "$root/scripts/gpu-paketi.py"; do
  if [[ -L "$required_file" || ! -f "$required_file" || ! -s "$required_file" ]]; then
    echo "Hata: Gerekli proje dosyası eksik, boş veya sembolik bağlantı: $required_file" >&2
    exit 1
  fi
done

if [[ -z "$raw_work" ]]; then
  raw_work="$root/build-windows-gpu"
fi
if [[ "$raw_work" =~ ^[[:space:]]*$ ]] || has_bad_control_chars "$raw_work"; then
  echo "Hata: Çalışma dizini boş veya geçersiz karakter içeriyor." >&2
  exit 1
fi
if [[ -L "$raw_work" || ( -e "$raw_work" && ! -d "$raw_work" ) ]]; then
  echo "Hata: Çalışma dizini klasör değil veya sembolik bağlantı: $raw_work" >&2
  exit 1
fi
work_parent="$(dirname "$raw_work")"
if [[ -L "$work_parent" || ( -e "$work_parent" && ! -d "$work_parent" ) ]]; then
  echo "Hata: Çalışma üst dizini klasör değil veya sembolik bağlantı: $work_parent" >&2
  exit 1
fi
work="$(realpath -m -- "$raw_work")"
work_parent_res="$(realpath -m -- "$work_parent")"
if is_blocked_sys_path "$raw_work" "$work" || is_blocked_sys_path "$work_parent" "$work_parent_res"; then
  echo "Hata: Sistem veya aygıt yolu çalışma dizini olamaz: $raw_work" >&2
  exit 1
fi
if is_protected_repo_path "$work"; then
  echo "Hata: Çalışma dizini depo kaynağıyla çakışıyor: $raw_work" >&2
  exit 1
fi

llvm="llvm-mingw-20261215-ucrt-ubuntu-22.04-x86_64"
headers_name="Vulkan-Headers-vulkan-sdk-1.4.370.0"

if [[ -d "$work" ]]; then
  for file_item in llvm.tar.xz sdl.zip headers.tar.gz vulkan-1.def cmake.zip libvulkan-1.dll.a mathot-windows-gpu.zip SHA256SUMS; do
    p="$work/$file_item"
    if [[ -L "$p" || -d "$p" ]]; then
      echo "Hata: Hedef dosya yolu klasör veya sembolik bağlantı olamaz: $p" >&2
      exit 1
    fi
  done
  for dir_item in cross "$llvm" "$headers_name" SDL3-3.4.22; do
    p="$work/$dir_item"
    if [[ -L "$p" || ( -e "$p" && ! -d "$p" ) ]]; then
      echo "Hata: Hedef dizin yolu klasör değil veya sembolik bağlantı: $p" >&2
      exit 1
    fi
  done
fi

mkdir -p "$work"
cd "$work"

TMP_FILES=()
cleanup() {
  if [[ ${#TMP_FILES[@]} -gt 0 ]]; then
    rm -f "${TMP_FILES[@]}" 2>/dev/null || true
  fi
}
trap cleanup EXIT

fetch_checked() {
  local name="$1" url="$2" hash="$3" tmp_dl=""
  if [[ -z "$name" || "$name" == */* ]]; then
    echo "Hata: Geçersiz indirme dosya adı: $name" >&2
    exit 1
  fi
  if [[ ! "$hash" =~ ^[0-9a-f]{64}$ ]]; then
    echo "Hata: Geçersiz SHA-256 özeti ($name)." >&2
    exit 1
  fi
  if [[ ! "$url" =~ ^https:// ]]; then
    echo "Hata: Yalnız güvenli https:// adresleri kabul edilir ($name)." >&2
    exit 1
  fi
  if [[ -L "$name" || ( -e "$name" && ! -f "$name" ) ]]; then
    echo "Hata: Önbellek yolu normal dosya değil veya sembolik bağlantı: $name" >&2
    exit 1
  fi
  if [[ -f "$name" ]]; then
    if [[ ! -s "$name" ]] || ! echo "$hash  $name" | sha256sum -c - >/dev/null 2>&1; then
      echo "Hata: Önbellekteki $name dosyasının SHA-256 özeti geçersiz." >&2
      exit 1
    fi
    return 0
  fi
  tmp_dl="$(mktemp "$work/.${name}.part.XXXXXX")"
  TMP_FILES+=("$tmp_dl")
  if ! curl -fsSL --retry 3 "$url" -o "$tmp_dl"; then
    echo "Hata: $name indirilemedi." >&2
    exit 1
  fi
  if [[ ! -s "$tmp_dl" ]] || ! echo "$hash  $tmp_dl" | sha256sum -c - >/dev/null 2>&1; then
    echo "Hata: İndirilen $name dosyasının SHA-256 özeti eşleşmedi." >&2
    exit 1
  fi
  fsync_file "$tmp_dl"
  if [[ -L "$name" || -d "$name" ]]; then
    echo "Hata: Hedef dosya yolu klasör veya sembolik bağlantı olamaz: $name" >&2
    exit 1
  fi
  mv -f "$tmp_dl" "$name"
}

fetch_checked llvm.tar.xz \
  "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$llvm.tar.xz" \
  7f4e94c4c3a22644d55d161c15c3c0cb4aae2373a83af87e460bb8c0af7058be
fetch_checked sdl.zip \
  https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip \
  8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b
fetch_checked headers.tar.gz \
  https://codeload.github.com/KhronosGroup/Vulkan-Headers/tar.gz/refs/tags/vulkan-sdk-1.4.370.0 \
  e5c30210ffe513138552c12f5e3cc98224c9982df6ed93a4b7c76e7a8524ac1e
fetch_checked vulkan-1.def \
  https://raw.githubusercontent.com/KhronosGroup/Vulkan-Loader/vulkan-sdk-1.4.370.0/loader/vulkan-1.def \
  9ba339b7f5ee2df28487698a6840ecf095fac58b415c2c89ad9f161e9d316378
fetch_checked cmake.zip \
  https://github.com/Kitware/CMake/releases/download/v4.2.3/cmake-4.2.3-windows-x86_64.zip \
  eb4ebf5155dbb05436d675706b2a08189430df58904257ae5e91bcba4c86933c

if ! PYTHONDONTWRITEBYTECODE=1 python3 - "$work" "$llvm" "$headers_name" <<'PY'
from pathlib import Path, PurePosixPath
import re
import sys
import tarfile
import zipfile

work = Path(sys.argv[1]).resolve()
llvm_top = sys.argv[2]
headers_top = sys.argv[3]


def fail(msg: str) -> None:
    sys.stderr.write(f"Hata: {msg}\n")
    raise SystemExit(1)


def validate_rel(name: str, expected_top: str | None, label: str) -> tuple[str, ...]:
    if not name or "\x00" in name or "\\" in name:
        fail(f"{label} geçersiz üye adı içeriyor: {name!r}")
    if name.startswith("/") or re.match(r"^[A-Za-z]:", name):
        fail(f"{label} mutlak veya sürücülü üye yolu içeriyor: {name!r}")
    parts = PurePosixPath(name).parts
    if not parts or ".." in parts:
        fail(f"{label} üst dizin kaçışı içeriyor: {name!r}")
    if expected_top is not None and parts[0] != expected_top:
        fail(f"{label} beklenmeyen üst dizin içeriyor: {name!r}")
    return parts


def audit_tar(archive: Path, expected_top: str) -> None:
    top_root = (work / expected_top).resolve()
    try:
        with tarfile.open(archive, "r:*") as tf:
            members = tf.getmembers()
            if not members:
                fail(f"{archive.name} arşivi boş.")
            for m in members:
                parts = validate_rel(m.name, expected_top, archive.name)
                if not (m.isfile() or m.isdir() or m.issym() or m.islnk()):
                    fail(f"{archive.name} desteklenmeyen üye türü içeriyor: {m.name!r}")
                if m.issym():
                    if not m.linkname or "\x00" in m.linkname or m.linkname.startswith("/"):
                        fail(f"{archive.name} güvensiz sembolik bağlantı içeriyor: {m.name!r} -> {m.linkname!r}")
                    link_parent = (work / Path(*parts[:-1])) if len(parts) > 1 else work
                    target = (link_parent / m.linkname).resolve()
                    if target != top_root and not target.is_relative_to(top_root):
                        fail(f"{archive.name} dışarı taşan sembolik bağlantı içeriyor: {m.name!r} -> {m.linkname!r}")
                elif m.islnk():
                    lparts = validate_rel(m.linkname, expected_top, f"{archive.name} sabit bağlantı")
                    target = (work / Path(*lparts)).resolve()
                    if target != top_root and not target.is_relative_to(top_root):
                        fail(f"{archive.name} dışarı taşan sabit bağlantı içeriyor: {m.name!r} -> {m.linkname!r}")
    except (OSError, tarfile.TarError) as exc:
        fail(f"{archive.name} arşivi okunamadı: {exc}")


def audit_zip(archive: Path, expected_top: str | None) -> None:
    try:
        with zipfile.ZipFile(archive, "r") as zf:
            infos = zf.infolist()
            if not infos:
                fail(f"{archive.name} arşivi boş.")
            bad = zf.testzip()
            if bad is not None:
                fail(f"{archive.name} arşivi bozuk: {bad}")
            for zi in infos:
                validate_rel(zi.filename, expected_top, archive.name)
                unix_mode = (zi.external_attr >> 16) & 0o170000
                if unix_mode == 0o120000:
                    fail(f"{archive.name} sembolik bağlantı içeriyor: {zi.filename!r}")
    except (OSError, zipfile.BadZipFile) as exc:
        fail(f"{archive.name} arşivi okunamadı: {exc}")


audit_tar(work / "llvm.tar.xz", llvm_top)
audit_tar(work / "headers.tar.gz", headers_top)
audit_zip(work / "sdl.zip", "SDL3-3.4.22")
audit_zip(work / "cmake.zip", None)
PY
then
  exit 1
fi

tar xf llvm.tar.xz
tar xf headers.tar.gz
unzip -oq sdl.zip
export PATH="$work/$llvm/bin:$PATH"

for tool in x86_64-w64-mingw32-dlltool x86_64-w64-mingw32-clang x86_64-w64-mingw32-clang++ x86_64-w64-mingw32-windres; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Hata: Çapraz derleme aracı bulunamadı: $tool" >&2
    exit 1
  fi
done

# Yalnızca içe aktarma kütüphanesi. Vulkan yükleyicisi hedef sisteme aittir.
tmp_lib="$(mktemp "$work/.libvulkan.tmp.XXXXXX")"
TMP_FILES+=("$tmp_lib")
if ! x86_64-w64-mingw32-dlltool -d vulkan-1.def -l "$tmp_lib" || [[ ! -s "$tmp_lib" ]]; then
  echo "Hata: libvulkan-1.dll.a üretilemedi." >&2
  exit 1
fi
fsync_file "$tmp_lib"
if [[ -L libvulkan-1.dll.a || -d libvulkan-1.dll.a ]]; then
  echo "Hata: libvulkan-1.dll.a yolu klasör veya sembolik bağlantı olamaz." >&2
  exit 1
fi
mv -f "$tmp_lib" libvulkan-1.dll.a

headers="$work/$headers_name"
if ! cmake --fresh -S "$root" -B cross -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++ \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
  "-DCMAKE_C_FLAGS=-ffile-prefix-map=$root=." "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$root=." \
  -DCMAKE_EXE_LINKER_FLAGS=-static -DSDL3_DIR="$work/SDL3-3.4.22/cmake" \
  -DVulkan_INCLUDE_DIR="$headers/include" -DVulkan_LIBRARY="$work/libvulkan-1.dll.a" \
  -DVulkan_GLSLC_EXECUTABLE="$(command -v glslc)" \
  -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON; then
  echo "Hata: CMake Windows çapraz yapılandırması başarısız." >&2
  exit 1
fi
if ! cmake --build cross -j1 -- -k 0; then
  echo "Hata: Windows çapraz derlemesi başarısız." >&2
  exit 1
fi
if ! PYTHONDONTWRITEBYTECODE=1 python3 "$root/scripts/gpu-paketi.py" --work-dir "$work" --root "$root" "$llvm" "$headers"; then
  echo "Hata: Windows GPU test paketi oluşturulamadı." >&2
  exit 1
fi
if [[ -L mathot-windows-gpu.zip || ! -f mathot-windows-gpu.zip || ! -s mathot-windows-gpu.zip ]]; then
  echo "Hata: mathot-windows-gpu.zip eksik, boş veya sembolik bağlantı." >&2
  exit 1
fi

tmp_sha="$(mktemp "$work/.SHA256SUMS.tmp.XXXXXX")"
TMP_FILES+=("$tmp_sha")
if ! sha256sum mathot-windows-gpu.zip > "$tmp_sha"; then
  echo "Hata: SHA256SUMS üretilemedi." >&2
  exit 1
fi
if ! sha256sum -c "$tmp_sha" >/dev/null 2>&1; then
  echo "Hata: Üretilen SHA256SUMS doğrulanamadı." >&2
  exit 1
fi
fsync_file "$tmp_sha"
if [[ -L SHA256SUMS || -d SHA256SUMS ]]; then
  echo "Hata: SHA256SUMS yolu klasör veya sembolik bağlantı olamaz." >&2
  exit 1
fi
mv -f "$tmp_sha" SHA256SUMS
cat SHA256SUMS
