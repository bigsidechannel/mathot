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
if [[ -x "$BUILD/mathot-player" ]]; then
  cp "$BUILD/mathot-player" "$STAGE/$PKG/"
fi
cp -R "$BUILD/editor-data" "$STAGE/$PKG/"
cp "$BUILD/mathot-cube3d" "$STAGE/$PKG/"
cp "$BUILD/mathot-arcade" "$STAGE/$PKG/"
mkdir -p "$STAGE/$PKG/LICENSES"
cp "$ROOT/third_party/README.md" "$STAGE/$PKG/LICENSES/third_party.md"
if [[ -f "$ROOT/LICENSE" ]]; then
  cp "$ROOT/LICENSE" "$STAGE/$PKG/LICENSES/LICENSE"
fi
cat > "$STAGE/$PKG/VERSION.txt" <<EOF
app=mathot-editor
mathot=${VER}
target=linux-x86_64
EOF
cat > "$STAGE/$PKG/editor.sh" <<'SCRIPT'
#!/usr/bin/env sh
# Proje yollarını paket dizinine geçmeden önce çağıranın dizininde çöz.
case "${1-}" in
  --new-project|--project)
    case "${2-}" in
      ""|/*) ;;
      *)
        option=$1
        project=$PWD/$2
        shift 2
        set -- "$option" "$project" "$@"
        ;;
    esac
    ;;
  /*) ;;
  *.[mM][tT][pP][rR][oO][jJ]) [ "$#" -ne 1 ] || set -- "$PWD/$1" ;;
esac
CDPATH='' cd "$(dirname "$0")" || exit 1
exec ./mathot-editor "$@"
SCRIPT
chmod +x "$STAGE/$PKG/editor.sh"
cat > "$STAGE/$PKG/README.txt" <<EOF
mathot ${VER} Son Kullanici Uygulamalari (Linux x86_64)
- ./editor.sh     : Görsel 2D editör (SDL3 3.4.22 + Vulkan 1.3)
  Sahneye bir resim sürükleyin. S ile kaydedin, L ile açın.
  Kayıt yalnız sahne nesnelerini içerir. editor-data klasörünü koruyun.
  https://github.com/bigsidechannel/mathot/blob/v${VER}/examples/studio/README.md
- ./mathot-cube3d  : 3B PBR Kup Demosu (SDL3 + Vulkan 1.3)
- ./mathot-arcade  : Star Hopper 2D Ornek Oyun (SDL3 + Vulkan 1.3)
EOF

tar -C "$STAGE" -czf "$OUT_DIR/${PKG}.tar.gz" "$PKG"
rm -rf "$STAGE"
echo "Paket olusturuldu: $OUT_DIR/${PKG}.tar.gz"
