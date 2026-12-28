#!/usr/bin/env bash
# Hesap ve ağ kullanmadan başlatıcının hata yollarını denetle.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/scripts"
cp scripts/colab.sh "$tmp/scripts/"
export SHA=0123456789012345678901234567890123456789
git() {
    case "$1" in
        status) echo "${DIRTY:-}" ;;
        rev-parse) echo "$SHA" ;;
        ls-remote) printf '%s\trefs/heads/main\n' "${REMOTE:-$SHA}" ;;
        *) return 1 ;;
    esac
}
colab() {
    touch invoked
    [[ "$*" == "run --timeout 300 scripts/colab_cpu.py $SHA debug" ]] || return 2
    echo "MATHOT_CPU_OK ${RESULT:-$SHA} debug"
    return "${CODE:-0}"
}
export -f git colab
cd "$tmp"
if bash scripts/colab.sh gpu; then exit 1; fi
if DIRTY=yes bash scripts/colab.sh debug; then exit 1; fi
if REMOTE=other bash scripts/colab.sh debug; then exit 1; fi
test ! -e invoked
if RESULT=other bash scripts/colab.sh debug; then exit 1; fi
if CODE=1 bash scripts/colab.sh debug; then exit 1; fi
bash scripts/colab.sh debug
test -e invoked
