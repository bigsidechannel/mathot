"""Poligon collider köşe düzenleme, katman/maske eşliği ve prefab yeniden aktarım deneyi."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def run_checked(cmd: list[str], marker: str, label: str) -> str:
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=60, env=env)
    output = res.stdout + res.stderr
    if (
        res.returncode != 0
        or res.stdout.splitlines().count(marker) != 1
        or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
    ):
        raise RuntimeError(f"{label} ({res.returncode})\n{output}")
    return output


def run_player(cmd: list[str], label: str) -> None:
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=60, env=env)
    output = res.stdout + res.stderr
    if (
        res.returncode != 0
        or "PLAYER_PROJECT_OK" not in res.stdout
        or re.search(r"VUID-|Validation Error|SYNC-HAZARD", output)
    ):
        raise RuntimeError(f"{label} ({res.returncode})\n{output}")


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-carpisma-prefab.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        # 1. Kompakt boyutta (960x660) kırpmasız UI + poligon geri alma + prefab sync
        compact_proj = root / "compact"
        run_checked(
            [str(editor), "--test-collider-prefab-build", str(compact_proj), "compact"],
            "collider_prefab_build_ok 960x660 poly_undo=1 prefab_reimport=1 bad_v2_rejected=1",
            "build compact",
        )
        run_checked(
            [str(editor), "--test-collider-prefab-reopen", str(compact_proj)],
            "collider_prefab_reopen_ok overrides=2 poly_persisted=1",
            "reopen compact",
        )

        # 2. Normal boyutta (1360x824) kurulum, yeniden açılış ve 3 yollu eşlik
        proj = root / "normal"
        run_checked(
            [str(editor), "--test-collider-prefab-build", str(proj), "normal"],
            "collider_prefab_build_ok 1360x824 poly_undo=1 prefab_reimport=1 bad_v2_rejected=1",
            "build normal",
        )
        run_checked(
            [str(editor), "--test-collider-prefab-reopen", str(proj)],
            "collider_prefab_reopen_ok overrides=2 poly_persisted=1",
            "reopen normal",
        )

        editor_state = root / "editor.state"
        player_state = root / "player.state"
        pak_file = root / "game.pak"
        pak_state = root / "pak.state"

        run_checked(
            [str(editor), "--test-collider-prefab-play", str(proj), str(editor_state)],
            "collider_prefab_play_ok frames=90 score=10",
            "editor play",
        )
        run_player(
            [
                str(player),
                "--project",
                str(proj),
                "--smoke-frames",
                "90",
                "--state-out",
                str(player_state),
            ],
            "player project",
        )
        pack_res = subprocess.run(
            [str(editor), "--pack-pak", str(proj), str(pak_file)],
            capture_output=True,
            text=True,
            timeout=60,
            env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
        )
        if pack_res.returncode != 0 or not pak_file.is_file():
            raise RuntimeError(
                f"pack-pak ({pack_res.returncode})\n{pack_res.stdout}{pack_res.stderr}"
            )
        run_player(
            [
                str(player),
                "--pak",
                str(pak_file),
                "--smoke-frames",
                "90",
                "--state-out",
                str(pak_state),
            ],
            "player pak",
        )

        s_ed = editor_state.read_text(encoding="utf-8")
        s_pl = player_state.read_text(encoding="utf-8")
        s_pk = pak_state.read_text(encoding="utf-8")
        if s_ed != s_pl or s_ed != s_pk:
            raise RuntimeError(
                f"Durum eşliği uyuşmuyor!\n--- editor ---\n{s_ed}"
                f"\n--- player ---\n{s_pl}\n--- pak ---\n{s_pk}"
            )

    print("collider_prefab_ok poly_undo=1 layer_mask_parity=3 prefab_reimport=1")


if __name__ == "__main__":
    main()
