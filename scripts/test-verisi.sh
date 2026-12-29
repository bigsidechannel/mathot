#!/usr/bin/env bash
# Yalnız tests/fixtures içindeki sentetik denetim verilerini yeniden üretir.
set -euo pipefail

usage() {
  echo "Hata: Kullanım: bash scripts/test-verisi.sh [--out DIZIN]" >&2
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

raw_out=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    --out)
      if [[ $# -lt 2 || -z "${2}" ]]; then
        usage
      fi
      raw_out="$2"
      shift 2
      ;;
    *)
      usage
      ;;
  esac
done

for cmd in ffmpeg python3 realpath; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Hata: Gerekli araç bulunamadı: $cmd" >&2
    exit 1
  fi
done

script_dir="$(cd "$(dirname "$0")" && pwd)"
repo_root="$(realpath -- "$script_dir/..")"
default_out="$repo_root/tests/fixtures"

if [[ -z "$raw_out" ]]; then
  raw_out="$default_out"
fi
if [[ "$raw_out" =~ ^[[:space:]]*$ || "$raw_out" == *$'\n'* || "$raw_out" == *$'\r'* ]]; then
  echo "Hata: Çıktı yolu boş veya geçersiz karakter içeriyor." >&2
  exit 1
fi
if [[ -L "$raw_out" || ( -e "$raw_out" && ! -d "$raw_out" ) ]]; then
  echo "Hata: Çıktı yolu klasör değil veya sembolik bağlantı: $raw_out" >&2
  exit 1
fi
parent="$(dirname "$raw_out")"
if [[ -L "$parent" || ( -e "$parent" && ! -d "$parent" ) ]]; then
  echo "Hata: Çıktı üst dizini klasör değil veya sembolik bağlantı: $parent" >&2
  exit 1
fi
out_abs="$(realpath -m -- "$raw_out")"
parent_abs="$(realpath -m -- "$parent")"
if is_blocked_sys_path "$raw_out" "$out_abs" || is_blocked_sys_path "$parent" "$parent_abs"; then
  echo "Hata: Sistem veya aygıt yolu çıktı olarak kullanılamaz: $raw_out" >&2
  exit 1
fi
if [[ "$out_abs" == "$repo_root" || "$out_abs" == "$repo_root/"* ]]; then
  if [[ "$out_abs" != "$default_out" ]]; then
    echo "Hata: Çıktı yolu depo kaynağıyla çakışıyor: $raw_out" >&2
    exit 1
  fi
fi

for sub in images audio; do
  sub_path="$out_abs/$sub"
  if [[ -L "$sub_path" || ( -e "$sub_path" && ! -d "$sub_path" ) ]]; then
    echo "Hata: Hedef alt dizin klasör değil veya sembolik bağlantı: $sub_path" >&2
    exit 1
  fi
done
for rel in images/red.png images/green.png images/blue.jpg audio/tone.wav audio/tone.flac audio/tone.mp3; do
  target="$out_abs/$rel"
  if [[ -L "$target" || -d "$target" ]]; then
    echo "Hata: Hedef dosya yolu klasör veya sembolik bağlantı olamaz: $target" >&2
    exit 1
  fi
done

mkdir -p "$out_abs"
stage_dir=""
cleanup() {
  if [[ -n "$stage_dir" && -d "$stage_dir" ]]; then
    rm -rf "$stage_dir"
  fi
}
trap cleanup EXIT
stage_dir="$(mktemp -d "$out_abs/.fixtures-stage.XXXXXX")"
mkdir -p "$stage_dir/images" "$stage_dir/audio"

for image in red.png green.png blue.jpg; do
  if ! ffmpeg -nostdin -loglevel error -y -f lavfi -i "color=c=${image%.*}:s=16x12" \
    -frames:v 1 -threads 1 "$stage_dir/images/$image"; then
    echo "Hata: ffmpeg üretimi başarısız: images/$image" >&2
    exit 1
  fi
done

for format in wav flac mp3; do
  if ! ffmpeg -nostdin -loglevel error -y -f lavfi \
    -i "sine=frequency=440:sample_rate=48000:duration=0.25" \
    -map_metadata -1 -bitexact "$stage_dir/audio/tone.$format"; then
    echo "Hata: ffmpeg üretimi başarısız: audio/tone.$format" >&2
    exit 1
  fi
done

if ! PYTHONDONTWRITEBYTECODE=1 python3 - "$stage_dir" "$out_abs" <<'PY'
import os
from pathlib import Path
import shutil
import struct
import sys

stage = Path(sys.argv[1])
out_dir = Path(sys.argv[2])
rels = (
    "images/red.png",
    "images/green.png",
    "images/blue.jpg",
    "audio/tone.wav",
    "audio/tone.flac",
    "audio/tone.mp3",
)


def fail(msg: str) -> None:
    sys.stderr.write(f"Hata: {msg}\n")
    raise SystemExit(1)


def fsync_path(path: Path) -> None:
    fd = os.open(path, os.O_RDONLY)
    try:
        os.fsync(fd)
    except OSError:
        pass
    finally:
        os.close(fd)


def validate_bytes(rel: str, data: bytes) -> None:
    if not data:
        fail(f"Üretilen test dosyası boş: {rel}")
    if rel.endswith(".png"):
        if len(data) < 24 or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
            fail(f"Geçersiz PNG başlığı: {rel}")
        width, height = struct.unpack(">II", data[16:24])
        if (width, height) != (16, 12):
            fail(f"Beklenmeyen PNG boyutu ({width}x{height}): {rel}")
    elif rel.endswith(".jpg"):
        if len(data) < 4 or data[:3] != b"\xff\xd8\xff" or data[-2:] != b"\xff\xd9":
            fail(f"Geçersiz JPEG başlığı veya sonu: {rel}")
    elif rel.endswith(".wav"):
        if len(data) <= 44 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
            fail(f"Geçersiz WAV başlığı: {rel}")
    elif rel.endswith(".flac"):
        if len(data) < 4 or data[:4] != b"fLaC":
            fail(f"Geçersiz FLAC başlığı: {rel}")
    elif rel.endswith(".mp3"):
        is_id3 = len(data) >= 3 and data[:3] == b"ID3"
        is_frame = len(data) >= 4 and data[0] == 0xFF and (data[1] & 0xE0) == 0xE0
        if not (is_id3 or is_frame):
            fail(f"Geçersiz MP3 başlığı: {rel}")


for rel in rels:
    src = stage / rel
    if src.is_symlink() or not src.is_file():
        fail(f"Üretilen dosya normal dosya değil veya sembolik bağlantı: {rel}")
    validate_bytes(rel, src.read_bytes())
    fsync_path(src)

for sub in ("images", "audio"):
    sub_dir = out_dir / sub
    if sub_dir.is_symlink() or (sub_dir.exists() and not sub_dir.is_dir()):
        fail(f"Hedef alt dizin klasör değil veya sembolik bağlantı: {sub_dir}")
    sub_dir.mkdir(parents=True, exist_ok=True)

for rel in rels:
    dest = out_dir / rel
    if dest.is_symlink() or dest.is_dir():
        fail(f"Hedef dosya yolu klasör veya sembolik bağlantı olamaz: {dest}")

backup_root = stage / "backup"
backed_up: list[tuple[Path, Path]] = []
for rel in rels:
    dest = out_dir / rel
    if dest.exists():
        bak = backup_root / rel
        bak.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(dest, bak)
        backed_up.append((bak, dest))

replaced: list[Path] = []
try:
    for rel in rels:
        src = stage / rel
        dest = out_dir / rel
        os.replace(src, dest)
        replaced.append(dest)
except Exception as exc:
    had = {dest for _, dest in backed_up}
    for bak, dest in backed_up:
        try:
            os.replace(bak, dest)
        except OSError:
            pass
    for dest in replaced:
        if dest not in had:
            try:
                dest.unlink(missing_ok=True)
            except OSError:
                pass
    fail(f"Test verileri atomik olarak güncellenemedi: {exc}")

for sub in ("images", "audio"):
    fsync_path(out_dir / sub)
PY
then
  exit 1
fi
