#!/usr/bin/env bash
# Temiz ve yayımlanmış main kaydını geçici CPU oturumunda sına.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $# != 1 || ! $1 =~ ^(debug|release|asan|ubsan)$ ]]; then
    echo "Kullanım: bash scripts/colab.sh debug|release|asan|ubsan" >&2
    exit 2
fi
state=$(git status --porcelain)
if [[ -n "$state" ]]; then
    echo "Yerel değişiklikler buluta gönderilmez. Çalışma ağacını kontrol et." >&2
    exit 1
fi
sha=$(git rev-parse HEAD)
remote=$(git ls-remote --exit-code https://github.com/bigsidechannel/mathot.git refs/heads/main)
if [[ "$sha" != "${remote%%[[:space:]]*}" ]]; then
    echo "HEAD, GitHub main ile eşleşmiyor." >&2
    exit 1
fi
mkdir -p build-colab
log="build-colab/$sha-$1-$(date -u +%Y%m%dT%H%M%SZ).log"
echo "Mathot $sha / $1 / $log"
colab run --timeout 300 scripts/colab_cpu.py "$sha" "$1" | tee "$log"
grep -Fxq "MATHOT_CPU_OK $sha $1" "$log"
