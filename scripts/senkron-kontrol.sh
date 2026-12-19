#!/usr/bin/env bash
# Geçerli dalı GitHub'dan okunan gerçek dal ucuyla karşılaştırır.
set -eu
cd "$(dirname "$0")/.."
branch=$(git symbolic-ref --quiet --short HEAD) || { echo "HEAD bir dala bağlı değil." >&2; exit 2; }
head=$(git rev-parse HEAD)
remote=$(git ls-remote --exit-code origin "refs/heads/$branch") || {
  echo "Uzak dal doğrulanamadı. Bağlantıyı, yetkiyi ve dal adını kontrol et." >&2
  exit 2
}
remote=${remote%%[[:space:]]*}
printf 'Dal %s\nYerel %s\nUzak  %s\n' "$branch" "$head" "$remote"
state=$(git status --porcelain)
if [[ -n "$state" ]]; then
  echo "Commit dışında kalan değişiklikler var."
  printf '%s\n' "$state"
  exit 1
fi
if [[ "$head" != "$remote" ]]; then
  echo "Dal uçları farklı. Git geçmişini karşılaştır."
  exit 1
fi
echo "Dal uçları aynı ve çalışma ağacı temiz."
