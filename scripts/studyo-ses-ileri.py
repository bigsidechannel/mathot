"""Alan 08 (Ses) ileri kabul testi: aygıtsız karışım, solo, hareketli stereo ve sahne kapanışında ses bırakma."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def check_clean(output: str, label: str) -> None:
    if re.search(r"VUID-|Validation Error|SYNC-HAZARD", output):
        raise RuntimeError(f"{label} Vulkan doğrulama hatası:\n{output}")


def run_cmd(cmd: list[str], label: str) -> str:
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=60, env=env)
    output = res.stdout + res.stderr
    check_clean(output, label)
    if res.returncode != 0:
        raise RuntimeError(f"{label} ({res.returncode})\n{output}")
    return output


def parse_audio_rt(state_text: str, label: str) -> tuple[int, int, int, float, float]:
    m = re.search(
        r"^audio_rt cues=(\d+) stream=(\d+) switched=(\d+) "
        r"last_l=([0-9.+-]+) last_r=([0-9.+-]+) ",
        state_text,
        re.MULTILINE,
    )
    if not m:
        raise RuntimeError(f"{label} içinde audio_rt satırı yok:\n{state_text}")
    return (
        int(m.group(1)),
        int(m.group(2)),
        int(m.group(3)),
        float(m.group(4)),
        float(m.group(5)),
    )


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-ses-ileri.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)
    wav = Path(__file__).resolve().parents[1] / "tests/fixtures/audio/tone.wav"
    if not wav.is_file():
        raise RuntimeError(f"Ses fikstürü bulunamadı: {wav}")

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"
        out_prefix = root / "aud"
        pak_file = root / "game.pak"

        build_out = run_cmd(
            [str(editor), "--test-audio-adv-build", str(proj), str(wav)],
            "audio adv build",
        )
        if "AUDIO_ADV_BUILD_OK cues=3 scenes=2" not in build_out:
            raise RuntimeError(f"Beklenen AUDIO_ADV_BUILD_OK yok:\n{build_out}")
        for rel in (
            "assets/tone.wav",
            "scenes/main.mtscene.audio",
            "scenes/main.mtscene.timeline",
            "scenes/main.mtscene.rules",
            "scenes/scene2.mtscene",
        ):
            if not (proj / rel).is_file():
                raise RuntimeError(f"Eksik proje dosyası: {rel}")

        reopen_out = run_cmd(
            [
                str(editor),
                "--test-audio-adv-reopen",
                str(proj),
                str(wav),
                str(out_prefix),
            ],
            "audio adv reopen",
        )
        for marker in (
            "AUDIO_ADV_OFFLINE_OK ",
            "AUDIO_ADV_SOLO_OK ",
            "AUDIO_ADV_SPATIAL_OK ",
            "AUDIO_ADV_SCENE_RELEASE_OK ",
        ):
            if marker not in reopen_out:
                raise RuntimeError(f"Beklenen {marker} yok:\n{reopen_out}")
        for line in build_out.splitlines() + reopen_out.splitlines():
            if line.startswith(
                (
                    "AUDIO_ADV_BUILD_OK",
                    "AUDIO_ADV_OFFLINE_OK",
                    "AUDIO_ADV_SOLO_OK",
                    "AUDIO_ADV_SPATIAL_OK",
                    "AUDIO_ADV_SCENE_RELEASE_OK",
                )
            ):
                print(line)

        run_cmd([str(editor), "--pack-pak", str(proj), str(pak_file)], "pack-pak")

        for frame_n in (6, 24, 42, 60):
            ed_state = Path(f"{out_prefix}_ed_f{frame_n}.state")
            pl_state = root / f"pl_f{frame_n}.state"
            pk_state = root / f"pk_f{frame_n}.state"

            pl_out = run_cmd(
                [
                    str(player),
                    "--project",
                    str(proj),
                    "--smoke-frames",
                    str(frame_n),
                    "--width",
                    "640",
                    "--height",
                    "360",
                    "--state-out",
                    str(pl_state),
                ],
                f"player project f{frame_n}",
            )
            pk_out = run_cmd(
                [
                    str(player),
                    "--pak",
                    str(pak_file),
                    "--smoke-frames",
                    str(frame_n),
                    "--width",
                    "640",
                    "--height",
                    "360",
                    "--state-out",
                    str(pk_state),
                ],
                f"player pak f{frame_n}",
            )
            if "PLAYER_PROJECT_OK" not in pl_out or "PLAYER_PROJECT_OK" not in pk_out:
                raise RuntimeError(f"player f{frame_n} çıktı hatası:\n{pl_out}\n{pk_out}")

            s_ed = ed_state.read_text(encoding="utf-8")
            s_pl = pl_state.read_text(encoding="utf-8")
            s_pk = pk_state.read_text(encoding="utf-8")
            if s_ed != s_pl or s_ed != s_pk:
                raise RuntimeError(
                    f"f{frame_n} durum eşliği uyuşmuyor!\n--- editor ---\n{s_ed}"
                    f"\n--- player ---\n{s_pl}\n--- pak ---\n{s_pk}"
                )
            cues, stream, switched, last_l, last_r = parse_audio_rt(s_pl, f"f{frame_n}")
            if frame_n == 6 and not (cues == 1 and stream == 1 and last_l > last_r):
                raise RuntimeError(f"f6 sol stereo bekleniyordu: {(cues, stream, last_l, last_r)}")
            if frame_n == 24 and not (cues == 2 and stream == 1 and abs(last_l - last_r) <= 1e-3):
                raise RuntimeError(
                    f"f24 merkez stereo bekleniyordu: {(cues, stream, last_l, last_r)}"
                )
            if frame_n == 42 and not (cues == 3 and stream == 1 and last_r > last_l):
                raise RuntimeError(
                    f"f42 sağ stereo bekleniyordu: {(cues, stream, last_l, last_r)}"
                )
            if frame_n == 60 and not (stream == 0 and switched == 1):
                raise RuntimeError(
                    f"f60 sahne geçişinde ses kapanmalı: {(cues, stream, switched)}"
                )

    print("audio_adv_ok offline=1 solo=1 spatial=1 scene_release=1 pak_parity=1")


if __name__ == "__main__":
    main()
