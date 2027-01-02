#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"

if [[ $# -gt 3 ]]; then
  echo "Hata: Kullanım: $0 [derleme-dizini] [çıktı-dizini] [sdk-ön-eki]" >&2
  exit 2
fi

if [[ $# -ge 1 ]]; then
  if [[ -z "${1//[[:space:]]/}" || "$1" == -* ]]; then
    echo "Hata: Geçersiz derleme dizini: $1" >&2
    exit 2
  fi
  BUILD="$1"
else
  BUILD="$ROOT/build-gpu"
fi

if [[ $# -ge 2 ]]; then
  if [[ -z "${2//[[:space:]]/}" || "$2" == -* ]]; then
    echo "Hata: Geçersiz çıktı dizini: $2" >&2
    exit 2
  fi
  OUT_DIR="$2"
else
  OUT_DIR="$ROOT/dist"
fi

if [[ ! -f "$ROOT/VERSION" || -L "$ROOT/VERSION" || ! -s "$ROOT/VERSION" ]]; then
  echo "Hata: $ROOT/VERSION eksik, boş veya sembolik bağlantı." >&2
  exit 1
fi
VER="$(tr -d '[:space:]' < "$ROOT/VERSION")"
if [[ ! "$VER" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[A-Za-z0-9._-]+)?$ ]]; then
  echo "Hata: Geçersiz VERSION değeri: $VER" >&2
  exit 1
fi

if [[ ! -d "$BUILD" ]]; then
  echo "Hata: Derleme dizini bulunamadı: $BUILD" >&2
  exit 1
fi

apps=(mathot-editor mathot-player)
for app in "${apps[@]}"; do
  if [[ ! -f "$BUILD/$app" || ! -x "$BUILD/$app" || ! -s "$BUILD/$app" ]]; then
    echo "Hata: $BUILD/$app eksik veya çalıştırılamıyor." >&2
    exit 1
  fi
  if ! magic="$(od -An -tx1 -N4 "$BUILD/$app" 2>/dev/null | tr -d ' \n')" || [[ "$magic" != "7f454c46" ]]; then
    echo "Hata: $BUILD/$app geçerli bir ELF ikilisi değil." >&2
    exit 1
  fi
done

if [[ ! -d "$BUILD/editor-data" ]]; then
  echo "Hata: $BUILD/editor-data klasörü eksik." >&2
  exit 1
fi
if ! broken_link="$(find -L "$BUILD/editor-data" -type l -print -quit 2>/dev/null)"; then
  echo "Hata: $BUILD/editor-data içinde bozuk veya döngüsel sembolik bağlantı var." >&2
  exit 1
fi
if [[ -n "$broken_link" ]]; then
  echo "Hata: $BUILD/editor-data içinde kırık sembolik bağlantı var." >&2
  exit 1
fi
if ! first_file="$(find -L "$BUILD/editor-data" -type f -print -quit 2>/dev/null)" || [[ -z "$first_file" ]]; then
  echo "Hata: $BUILD/editor-data boş." >&2
  exit 1
fi

if [[ $# -ge 3 ]]; then
  SDK="$3"
elif [[ -d "$BUILD/sdk" ]]; then
  SDK="$BUILD/sdk"
else
  echo "Hata: SDK ön eki eksik. ${BUILD}/sdk yok." >&2
  exit 1
fi
if [[ -z "${SDK//[[:space:]]/}" || "$SDK" == -* ]]; then
  echo "Hata: Geçersiz SDK ön eki: $SDK" >&2
  exit 2
fi

if [[ ( -e "$OUT_DIR" || -L "$OUT_DIR" ) && ! -d "$OUT_DIR" ]]; then
  echo "Hata: Çıktı yolu bir klasör değil: $OUT_DIR" >&2
  exit 1
fi

PKG="mathot-${VER}-Apps-Linux-x86_64"
ARCHIVE_NAME="${PKG}.tar.gz"
if [[ -d "$OUT_DIR/$ARCHIVE_NAME" || -L "$OUT_DIR/$ARCHIVE_NAME" || -d "$OUT_DIR/${ARCHIVE_NAME}.sha256" || -L "$OUT_DIR/${ARCHIVE_NAME}.sha256" ]]; then
  echo "Hata: Hedef arşiv veya özet yolu geçersiz." >&2
  exit 1
fi

mkdir -p "$OUT_DIR"
OUT_ABS="$(cd "$OUT_DIR" && pwd)"

STAGE="$(mktemp -d)"
TMP_TAR=""
TMP_SHA=""
cleanup() {
  if [[ -n "$STAGE" ]]; then
    rm -rf -- "$STAGE"
  fi
  if [[ -n "$TMP_TAR" ]]; then
    rm -f -- "$TMP_TAR"
  fi
  if [[ -n "$TMP_SHA" ]]; then
    rm -f -- "$TMP_SHA"
  fi
}
trap cleanup EXIT

mkdir -p "$STAGE/$PKG"
for app in "${apps[@]}"; do
  cp -L "$BUILD/$app" "$STAGE/$PKG/"
done
cp -RL "$BUILD/editor-data" "$STAGE/$PKG/"
python3 "$ROOT/scripts/engine_package_list.py" stage-sdk "$SDK" "$STAGE/$PKG/sdk"
python3 "$ROOT/scripts/package_notices.py" "$STAGE/$PKG"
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
Mathot ${VER} engine package (Linux x86_64)
- ./editor.sh: Studio (SDL3 3.4.22 + Vulkan 1.3). Keep the editor-data folder beside it.
- ./mathot-player --project <project>: play a saved project.
- sdk/: C23 SDK. Point CMAKE_PREFIX_PATH at this sdk directory.
The GPU test kit is not included.
https://github.com/melihbaha/mathot/blob/v${VER}/apps/studio/README.md
EOF
python3 "$ROOT/scripts/engine_package_list.py" assert-staged "$STAGE/$PKG" linux

TMP_TAR="$(mktemp "$OUT_ABS/.${ARCHIVE_NAME}.tmp.XXXXXX")"
TMP_SHA="$(mktemp "$OUT_ABS/.${ARCHIVE_NAME}.sha256.tmp.XXXXXX")"
tar -C "$STAGE" -czf "$TMP_TAR" "$PKG"
tar -tzf "$TMP_TAR" >/dev/null
HASH="$(sha256sum "$TMP_TAR" | awk '{print $1}')"
printf '%s  %s\n' "$HASH" "$ARCHIVE_NAME" > "$TMP_SHA"
mv -f -- "$TMP_TAR" "$OUT_ABS/$ARCHIVE_NAME"
TMP_TAR=""
mv -f -- "$TMP_SHA" "$OUT_ABS/${ARCHIVE_NAME}.sha256"
TMP_SHA=""
echo "Paket olusturuldu: $OUT_DIR/${PKG}.tar.gz"
