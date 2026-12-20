#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VER="$(tr -d '[:space:]' < "$ROOT/VERSION")"
BUILD="${1:-$ROOT/build-gpu}"
OUT_DIR="${2:-$ROOT/dist}"

if [[ ! -x "$BUILD/mathot-editor" || ! -x "$BUILD/mathot-cube3d" || ! -x "$BUILD/mathot-arcade" ]]; then
  echo "Hata: $BUILD icinde mathot-editor, mathot-cube3d ve mathot-arcade bulunamadi." >&2
  exit 1
fi

mkdir -p "$OUT_DIR"
STAGE="$(mktemp -d)"
PKG="mathot-${VER}-Apps-Linux-x86_64"
mkdir -p "$STAGE/$PKG"
cp "$BUILD/mathot-editor" "$STAGE/$PKG/"
cp "$BUILD/mathot-cube3d" "$STAGE/$PKG/"
cp "$BUILD/mathot-arcade" "$STAGE/$PKG/"
cat > "$STAGE/$PKG/README.txt" <<EOF
mathot ${VER} Son Kullanici Uygulamalari (Linux x86_64)
- ./mathot-editor  : Gorsel 2D Editor (SDL3 + Vulkan 1.3)
- ./mathot-cube3d  : 3B PBR Kup Demosu (SDL3 + Vulkan 1.3)
- ./mathot-arcade  : Star Hopper 2D Ornek Oyun (SDL3 + Vulkan 1.3)
EOF

tar -C "$STAGE" -czf "$OUT_DIR/${PKG}.tar.gz" "$PKG"
rm -rf "$STAGE"
echo "Paket olusturuldu: $OUT_DIR/${PKG}.tar.gz"
