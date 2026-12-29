#!/usr/bin/env bash
# Temiz ve yayımlanmış main kaydını geçici CPU oturumunda sına.
set -euo pipefail
cd "$(dirname "$0")/.."
repo_root=$(realpath .)

usage() {
    echo "Hata: Kullanım: bash scripts/colab.sh [--log DOSYA] debug|release|asan|ubsan" >&2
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
    if [[ "$resolved" == "$repo_root" ]]; then
        return 0
    fi
    for sub in include src docs scripts tests examples tools cmake assets third_party .git; do
        if [[ "$resolved" == "$repo_root/$sub" || "$resolved" == "$repo_root/$sub/"* ]]; then
            return 0
        fi
    done
    return 1
}

profile=""
custom_log=""
has_custom_log=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --log)
            if [[ $# -lt 2 || -z "${2}" ]]; then
                usage
            fi
            custom_log="$2"
            has_custom_log=1
            shift 2
            ;;
        debug|release|asan|ubsan)
            if [[ -n "$profile" ]]; then
                usage
            fi
            profile="$1"
            shift
            ;;
        *)
            usage
            ;;
    esac
done

if [[ -z "$profile" ]]; then
    usage
fi

if [[ ! -f scripts/colab_cpu.py || -L scripts/colab_cpu.py || ! -s scripts/colab_cpu.py ]]; then
    echo "Hata: scripts/colab_cpu.py eksik, boş veya sembolik bağlantı." >&2
    exit 1
fi

command -v git >/dev/null 2>&1 || { echo "Hata: git bulunamadı." >&2; exit 1; }
command -v colab >/dev/null 2>&1 || { echo "Hata: colab komutu bulunamadı." >&2; exit 1; }
command -v realpath >/dev/null 2>&1 || { echo "Hata: realpath bulunamadı." >&2; exit 1; }

if ! state=$(git status --porcelain --untracked-files=all); then
    echo "Hata: Git çalışma ağacı durumu okunamadı." >&2
    exit 1
fi
if [[ -n "$state" ]]; then
    echo "Hata: Yerel değişiklikler buluta gönderilmez. Çalışma ağacını kontrol et." >&2
    exit 1
fi

if ! sha=$(git rev-parse HEAD); then
    echo "Hata: HEAD kaydı okunamadı." >&2
    exit 1
fi
null_sha="0000000000000000000000000000000000000000"
if [[ ! "$sha" =~ ^[0-9a-f]{40}$ || "$sha" == "$null_sha" ]]; then
    echo "Hata: Geçersiz yerel Git kaydı: $sha" >&2
    exit 1
fi

if ! remote=$(git ls-remote --exit-code https://github.com/bigsidechannel/mathot.git refs/heads/main); then
    echo "Hata: Uzak main kaydı doğrulanamadı." >&2
    exit 1
fi
remote_sha="${remote%%[[:space:]]*}"
if [[ ! "$remote_sha" =~ ^[0-9a-f]{40}$ || "$sha" != "$remote_sha" ]]; then
    echo "Hata: HEAD, GitHub main ile eşleşmiyor." >&2
    exit 1
fi

if (( has_custom_log )); then
    if [[ "$custom_log" =~ ^[[:space:]]*$ || "$custom_log" == *$'\n'* || "$custom_log" == *$'\r'* ]]; then
        echo "Hata: Günlük yolu boş veya geçersiz karakter içeriyor." >&2
        exit 1
    fi
    if [[ -L "$custom_log" || -d "$custom_log" ]]; then
        echo "Hata: Günlük yolu klasör veya sembolik bağlantı olamaz: $custom_log" >&2
        exit 1
    fi
    log="$custom_log"
    log_dir=$(dirname "$log")
    if [[ -L "$log_dir" || ( -e "$log_dir" && ! -d "$log_dir" ) ]]; then
        echo "Hata: Günlük üst dizini klasör değil veya sembolik bağlantı: $log_dir" >&2
        exit 1
    fi
    log_resolved=$(realpath -m -- "$log")
    log_dir_resolved=$(realpath -m -- "$log_dir")
    if is_blocked_sys_path "$log" "$log_resolved" || is_blocked_sys_path "$log_dir" "$log_dir_resolved"; then
        echo "Hata: Sistem veya aygıt yolu günlük olarak kullanılamaz: $log" >&2
        exit 1
    fi
    if is_protected_repo_path "$log_resolved" || is_protected_repo_path "$log_dir_resolved"; then
        echo "Hata: Günlük yolu depo kaynağıyla çakışıyor: $log" >&2
        exit 1
    fi
else
    if [[ -L build-colab || ( -e build-colab && ! -d build-colab ) ]]; then
        echo "Hata: build-colab klasör değil veya sembolik bağlantı." >&2
        exit 1
    fi
    log_dir="build-colab"
    log="$log_dir/$sha-$profile-$(date -u +%Y%m%dT%H%M%SZ).log"
    if [[ -L "$log" || -d "$log" ]]; then
        echo "Hata: Günlük yolu klasör veya sembolik bağlantı olamaz: $log" >&2
        exit 1
    fi
fi

mkdir -p "$log_dir"
tmp_log=""
cleanup() {
    if [[ -n "$tmp_log" && -e "$tmp_log" ]]; then
        rm -f "$tmp_log"
    fi
}
trap cleanup EXIT
tmp_log=$(mktemp "$log_dir/.colab-log.XXXXXX")

echo "Mathot $sha / $profile / $log"
if ! colab run --timeout 300 scripts/colab_cpu.py "$sha" "$profile" | tee "$tmp_log"; then
    echo "Hata: Colab çalıştırması başarısız." >&2
    exit 1
fi
if ! grep -Fxq "MATHOT_CPU_OK $sha $profile" "$tmp_log"; then
    echo "Hata: Beklenen başarı işareti bulunamadı: MATHOT_CPU_OK $sha $profile" >&2
    exit 1
fi
if [[ -L "$log" || -d "$log" ]]; then
    echo "Hata: Hedef günlük yolu klasör veya sembolik bağlantı olamaz: $log" >&2
    exit 1
fi
mv -f "$tmp_log" "$log"
tmp_log=""
