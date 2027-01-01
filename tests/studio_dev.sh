#!/usr/bin/env bash
# Linux development launcher regression. No SDK, GPU, network or real user data.
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
export HOME="$tmp/Home Directory" PATH="$tmp/mock:$PATH"
root="$tmp/Engine Checkout"
mkdir -p "$HOME" "$tmp/mock" "$root/scripts" "$root/assets/editor"
cp "$(dirname "$0")/../scripts/studio-dev.sh" "$root/scripts/"
echo sdk > "$root/assets/editor/mathot_sdk2d.h"
ln -s "$root/scripts/studio-dev.sh" "$HOME/mathot-studio"
cd "$HOME"
cat > "$tmp/mock/git" <<'SH'
#!/bin/bash
case "$3" in
    rev-parse) echo "$REV" ;;
    diff) [[ -z ${DIRTY:-} ]] ;;
    *) exit 1 ;;
esac
SH
cat > "$tmp/mock/cmake" <<'SH'
#!/bin/bash
set -eu
[[ $1 == --build ]] || exit 0
mkdir -p "$2"
cat > "$2/mathot-editor" <<'EDITOR'
#!/bin/bash
if [[ ${1:-} == --test-foundation ]]; then exit "${FAIL:-0}"; fi
printf '%s|%s|%s\n' "$PWD" "${1:-}" "${2:-}"
EDITOR
chmod +x "$2/mathot-editor"
cp "$2/mathot-editor" "$2/mathot-player"
SH
ln -s /bin/true "$tmp/mock/notify-send"
chmod +x "$tmp/mock/git" "$tmp/mock/cmake"

active="$root/build-studio-dev/current"
export REV=first
./mathot-studio > out
[[ $(cat out) == "$HOME/Projects/MathotGames||" ]]
[[ $(cat "$active/REVISION") == first && -x "$active/mathot-player" ]]
old=$(readlink "$active")
./mathot-studio --update
[[ $(readlink "$active") == "$old" ]]

export REV=second
if DIRTY=yes ./mathot-studio --update; then exit 1; fi
if FAIL=42 ./mathot-studio --update; then exit 1; fi
FAIL=42 ./mathot-studio --project 'My Game' > out
[[ $(cat out) == "$HOME|--project|My Game" && $(readlink "$active") == "$old" ]]
echo new-sdk > "$root/assets/editor/mathot_sdk2d.h"
./mathot-studio --hub > out
[[ $(cat "$active/REVISION") == second && $(cat "$old/REVISION") == first ]]
[[ $(cat "$active/editor-data/mathot_sdk2d.h") == new-sdk ]]
[[ $(cat "$old/editor-data/mathot_sdk2d.h") == sdk ]]
./mathot-studio --status
echo "Linux Studio launcher OK"
