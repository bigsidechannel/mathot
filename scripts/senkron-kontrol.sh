#!/usr/bin/env bash
# Geçerli dalı GitHub'dan okunan gerçek dal ucuyla karşılaştırır.
set -euo pipefail

usage() {
  echo "Hata: Kullanım: bash scripts/senkron-kontrol.sh [--repo DIZIN] [--remote AD]" >&2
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

repo_dir=""
remote_name="origin"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --repo)
      if [[ $# -lt 2 || -z "${2}" ]]; then
        usage
      fi
      repo_dir="$2"
      shift 2
      ;;
    --remote)
      if [[ $# -lt 2 || -z "${2}" ]]; then
        usage
      fi
      remote_name="$2"
      shift 2
      ;;
    *)
      usage
      ;;
  esac
done

for cmd in git realpath; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Hata: Gerekli araç bulunamadı: $cmd" >&2
    exit 2
  fi
done

if [[ -z "$repo_dir" ]]; then
  script_dir="$(cd "$(dirname "$0")" && pwd)"
  repo_dir="$script_dir/.."
fi
if [[ "$repo_dir" =~ ^[[:space:]]*$ || "$repo_dir" == *$'\n'* || "$repo_dir" == *$'\r'* ]]; then
  echo "Hata: Depo yolu boş veya geçersiz karakter içeriyor." >&2
  exit 2
fi
if [[ -L "$repo_dir" || ! -d "$repo_dir" ]]; then
  echo "Hata: Depo dizini bulunamadı, klasör değil veya sembolik bağlantı: $repo_dir" >&2
  exit 2
fi
repo_resolved="$(realpath -- "$repo_dir")"
if is_blocked_sys_path "$repo_dir" "$repo_resolved"; then
  echo "Hata: Sistem veya aygıt yolu depo dizini olamaz: $repo_dir" >&2
  exit 2
fi

if [[ "$remote_name" == -* || ! "$remote_name" =~ ^[A-Za-z0-9._-]+$ ]]; then
  echo "Hata: Geçersiz uzak depo adı: $remote_name" >&2
  exit 2
fi

cd "$repo_resolved"
if [[ "$(git rev-parse --is-inside-work-tree 2>/dev/null || true)" != "true" ]]; then
  echo "Hata: Geçerli bir Git çalışma ağacı değil: $repo_resolved" >&2
  exit 2
fi

git_dir="$(git rev-parse --git-dir 2>/dev/null || true)"
if [[ -z "$git_dir" ]]; then
  echo "Hata: Git üst veri dizini okunamadı." >&2
  exit 2
fi
for marker in index.lock HEAD.lock MERGE_HEAD REBASE_HEAD CHERRY_PICK_HEAD REVERT_HEAD BISECT_LOG rebase-merge rebase-apply; do
  if [[ -e "$git_dir/$marker" || -L "$git_dir/$marker" ]]; then
    echo "Hata: Yarım kalmış Git işlemi veya kilit dosyası var: $marker" >&2
    exit 1
  fi
done

branch="$(git symbolic-ref --quiet --short HEAD 2>/dev/null)" || {
  echo "Hata: HEAD bir dala bağlı değil." >&2
  exit 2
}
if ! git check-ref-format --branch "$branch" >/dev/null 2>&1; then
  echo "Hata: Geçersiz dal adı: $branch" >&2
  exit 2
fi

head="$(git rev-parse --verify HEAD 2>/dev/null)" || {
  echo "Hata: Yerel HEAD okunamadı." >&2
  exit 2
}
null_sha="0000000000000000000000000000000000000000"
if [[ ! "$head" =~ ^[0-9a-f]{40}$ || "$head" == "$null_sha" ]]; then
  echo "Hata: Yerel HEAD geçersiz commit özeti döndürdü: $head" >&2
  exit 2
fi

remote_out="$(git ls-remote --exit-code -- "$remote_name" "refs/heads/$branch" 2>/dev/null)" || {
  echo "Hata: Uzak dal doğrulanamadı. Bağlantıyı, yetkiyi ve dal adını kontrol et." >&2
  exit 2
}
if [[ -z "$remote_out" || "$remote_out" == *$'\n'* ]]; then
  echo "Hata: Uzak dal geçersiz commit özeti döndürdü." >&2
  exit 2
fi
remote="${remote_out%%[[:space:]]*}"
if [[ ! "$remote" =~ ^[0-9a-f]{40}$ || "$remote" == "$null_sha" ]]; then
  echo "Hata: Uzak dal geçersiz commit özeti döndürdü." >&2
  exit 2
fi

printf 'Dal %s\nYerel %s\nUzak  %s\n' "$branch" "$head" "$remote"
if ! state="$(git status --porcelain --untracked-files=all)"; then
  echo "Hata: Çalışma ağacı durumu okunamadı." >&2
  exit 2
fi
if [[ -n "$state" ]]; then
  echo "Hata: Commit dışında kalan değişiklikler var." >&2
  printf '%s\n' "$state" >&2
  exit 1
fi
if [[ "$head" != "$remote" ]]; then
  echo "Hata: Dal uçları farklı. Git geçmişini karşılaştır." >&2
  exit 1
fi
echo "Dal uçları aynı ve çalışma ağacı temiz."
