#!/usr/bin/env bash
# Linux launcher for a local Mathot checkout. No pulls or Git hooks.
set -euo pipefail
script=$(readlink -f -- "$0")
root=$(dirname "$(dirname "$script")")
base="$root/build-studio-dev"
current="$base/current"

ready() {
    [[ -x "$current/mathot-editor" && -x "$current/mathot-player" &&
       -s "$current/editor-data/mathot_sdk2d.h" && -s "$current/REVISION" ]]
}

case "${1:-}" in
    --status)
        echo "Checkout $(git -C "$root" rev-parse HEAD)"
        ready || { echo "No local build yet." >&2; exit 1; }
        echo "Studio   $(cat "$current/REVISION")"
        echo "$current/mathot-editor"
        exit 0
        ;;
    --update)
        mkdir -p "$base"
        exec 9>"$base/build.lock"
        flock 9
        revision=$(git -C "$root" rev-parse HEAD)
        if ready && [[ $(cat "$current/REVISION") == "$revision" ]]; then
            echo "Studio is current ($revision)."
            exit 0
        fi
        git -C "$root" diff --quiet "$revision" -- || {
            echo "Tracked edits pending. Keeping the previous build." >&2
            exit 1
        }
        echo "Building Studio and Player for $revision"
        cmake -S "$root" -B "$base/work" -G Ninja -DCMAKE_BUILD_TYPE=Release \
            -DMATHOT_GRAPHICS=ON -DMATHOT_FILES=ON -DMATHOT_AUDIO=ON \
            -DMATHOT_BUILD_EXAMPLES=ON -DBUILD_TESTING=OFF
        cmake --build "$base/work" --parallel 1 --target mathot_editor_app mathot_player

        # Stage a matched pair with a fresh asset tree. Never modify a running build.
        stage=$(mktemp -d "$base/run.XXXXXXXX")
        trap 'rm -rf -- "$stage"' EXIT
        mkdir "$stage/bin"
        cp "$base/work/mathot-editor" "$base/work/mathot-player" "$stage/bin/"
        cp -R "$root/assets/editor" "$stage/bin/editor-data"
        if [[ -d "$root/showcase" ]]; then ln -s "$root/showcase" "$stage/showcase"; fi
        (cd "$stage" && bin/mathot-editor --test-foundation)
        git -C "$root" diff --quiet "$revision" --
        [[ $(git -C "$root" rev-parse HEAD) == "$revision" ]]
        printf '%s\n' "$revision" > "$stage/bin/REVISION"
        ln -s "$stage/bin" "$stage/next"
        mv -Tf "$stage/next" "$current"
        trap - EXIT
        echo "Studio updated ($revision)."
        exit 0
        ;;
esac

if ! ready || [[ $(cat "$current/REVISION") != "$(git -C "$root" rev-parse HEAD)" ]]; then
    mkdir -p "$base"
    if ! "$script" --update >"$base/update.log" 2>&1; then
        message="Studio update failed. See $base/update.log"
        if ready; then message="$message. Opening the previous build."; fi
        echo "$message" >&2
        if command -v notify-send >/dev/null; then notify-send "Mathot Studio" "$message" || true; fi
        ready || exit 1
    fi
fi
# The Hub creates template projects relative to the working directory.
if [[ $# == 0 || $1 == --hub || $1 == --compact ]]; then
    mkdir -p "$HOME/Projects/MathotGames"
    cd "$HOME/Projects/MathotGames"
fi
exec "$current/mathot-editor" "$@"
