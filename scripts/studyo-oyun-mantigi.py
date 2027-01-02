"""Alan 11 (Oyun mantığı) kabul testi: kayıt sürümü göçü (v1->v2) ve C23 oyun modülü deterministik tekrar oynatma."""

import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parent))
from studio_png import read_rgb8_rows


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


def run_expect_fail(cmd: list[str], label: str) -> None:
    env = {**os.environ, "SDL_AUDIO_DRIVER": "dummy"}
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=30, env=env)
    output = res.stdout + res.stderr
    check_clean(output, label)
    if res.returncode == 0:
        raise RuntimeError(f"{label} beklenmedik biçimde başarılı oldu:\n{output}")


def png_chunk(tag: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def write_solid_png(path: Path, width: int, height: int, rgba: tuple[int, int, int, int]) -> None:
    row = b"\x00" + bytes(rgba) * width
    raw = row * height
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    data = (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", zlib.compress(raw))
        + png_chunk(b"IEND", b"")
    )
    path.write_bytes(data)


def read_rgb_shot(path: Path) -> list[bytes]:
    w, h, rows_gen = read_rgb8_rows(path.read_bytes(), str(path), expected_size=(640, 480))
    if (w, h) != (640, 480):
        raise RuntimeError(f"{path} boyut hatası: {w}x{h}")
    return list(rows_gen)


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-oyun-mantigi.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"
        prefix = root / "la"
        pak_file = root / "game.pak"
        red_png = root / "hero.png"
        green_png = root / "coin.png"
        bad_replay = root / "bad.mtrply"

        write_solid_png(red_png, 16, 16, (235, 36, 36, 255))
        write_solid_png(green_png, 16, 16, (40, 225, 95, 255))
        bad_replay.write_bytes(b"BADMAGIC\x00\x01\x02")

        build_out = run_cmd(
            [str(editor), "--test-logic-adv-build", str(proj), str(red_png), str(green_png), str(prefix)],
            "logic_adv build",
        )
        if "LOGIC_ADV_BUILD_OK " not in build_out:
            raise RuntimeError(f"Beklenen LOGIC_ADV_BUILD_OK yok:\n{build_out}")

        reopen_out = run_cmd(
            [str(editor), "--test-logic-adv-reopen", str(proj), str(prefix)],
            "logic_adv reopen",
        )
        for marker in ("LOGIC_ADV_SAVE_VER_OK ", "LOGIC_ADV_REPLAY_OK ", "LOGIC_ADV_PVARS_D158_OK "):
            if marker not in reopen_out:
                raise RuntimeError(f"Beklenen {marker} yok:\n{reopen_out}")

        for line in build_out.splitlines() + reopen_out.splitlines():
            if line.startswith(("LOGIC_ADV_BUILD_OK", "LOGIC_ADV_SAVE_VER_OK", "LOGIC_ADV_REPLAY_OK", "LOGIC_ADV_PVARS_D158_OK")):
                print(line)

        save_v1 = Path(f"{prefix}_save_v1.mtsave")
        save_v2 = Path(f"{prefix}_save_v2.mtsave")
        save_v99 = Path(f"{prefix}_save_v99.mtsave")
        save_badchk = Path(f"{prefix}_save_badchk.mtsave")
        cont_replay = Path(f"{prefix}_cont.mtrply")
        c23_replay = Path(f"{prefix}_c23.mtrply")

        ed_v1 = Path(f"{prefix}_ed_v1.state").read_text(encoding="utf-8")
        ed_v2 = Path(f"{prefix}_ed_v2.state").read_text(encoding="utf-8")
        ed_rec = Path(f"{prefix}_ed_rec.state").read_text(encoding="utf-8")
        ed_rep = Path(f"{prefix}_ed_replay.state").read_text(encoding="utf-8")

        if ed_v1 != ed_v2:
            raise RuntimeError(f"Editör v1/v2 kayıt durumu uyuşmuyor!\n{ed_v1}\n---\n{ed_v2}")
        if ed_rec != ed_rep:
            raise RuntimeError(f"Editör kayıt/tekrar durumu uyuşmuyor!\n{ed_rec}\n---\n{ed_rep}")

        run_cmd([str(editor), "--pack-pak", str(proj), str(pak_file)], "pack-pak")

        # 11.10: Editör v1/v2 == player --project v1/v2 == player --pak v1/v2
        states_110: dict[str, str] = {"ed_v1": ed_v1, "ed_v2": ed_v2}
        shots_110: dict[str, list[bytes]] = {}
        for mode_tag, flag, target in (("proj", "--project", proj), ("pak", "--pak", pak_file)):
            for ver_tag, save_path in (("v1", save_v1), ("v2", save_v2)):
                st_path = root / f"pl_{mode_tag}_{ver_tag}.state"
                shot_path = root / f"pl_{mode_tag}_{ver_tag}.png"
                out = run_cmd(
                    [
                        str(player), flag, str(target),
                        "--smoke-frames", "30",
                        "--width", "640", "--height", "480",
                        "--load-save", str(save_path),
                        "--replay", str(cont_replay),
                        "--state-out", str(st_path),
                        "--shot", str(shot_path),
                    ],
                    f"player {mode_tag} {ver_tag}",
                )
                if "PLAYER_PROJECT_OK" not in out:
                    raise RuntimeError(f"player {mode_tag} {ver_tag} çıktı hatası:\n{out}")
                states_110[f"pl_{mode_tag}_{ver_tag}"] = st_path.read_text(encoding="utf-8")
                shots_110[f"pl_{mode_tag}_{ver_tag}"] = read_rgb_shot(shot_path)

        ref_state_110 = states_110["ed_v1"]
        for name, txt in states_110.items():
            if txt != ref_state_110:
                raise RuntimeError(f"11.10 durum eşliği bozuk ({name}):\n{txt}\n--- ref ---\n{ref_state_110}")
        if "logic_rt hot=1 " not in ref_state_110 or "f10=Boosted" not in ref_state_110:
            raise RuntimeError(f"11.10 logic_rt beklenen alanları içermiyor:\n{ref_state_110}")
        ref_shot_110 = shots_110["pl_proj_v1"]
        for name, rows in shots_110.items():
            if rows != ref_shot_110:
                raise RuntimeError(f"11.10 RGB8 piksel eşliği bozuk ({name})")

        # 11.11: Editör rec/replay == player --project replay == player --pak replay
        states_111: dict[str, str] = {"ed_rec": ed_rec, "ed_rep": ed_rep}
        shots_111: dict[str, list[bytes]] = {}
        for mode_tag, flag, target in (("proj", "--project", proj), ("pak", "--pak", pak_file)):
            st_path = root / f"pl_{mode_tag}_replay.state"
            shot_path = root / f"pl_{mode_tag}_replay.png"
            out = run_cmd(
                [
                    str(player), flag, str(target),
                    "--smoke-frames", "45",
                    "--width", "640", "--height", "480",
                    "--replay", str(c23_replay),
                    "--state-out", str(st_path),
                    "--shot", str(shot_path),
                ],
                f"player {mode_tag} replay",
            )
            if "PLAYER_PROJECT_OK" not in out:
                raise RuntimeError(f"player {mode_tag} replay çıktı hatası:\n{out}")
            states_111[f"pl_{mode_tag}_replay"] = st_path.read_text(encoding="utf-8")
            shots_111[f"pl_{mode_tag}_replay"] = read_rgb_shot(shot_path)

        ref_state_111 = states_111["ed_rec"]
        for name, txt in states_111.items():
            if txt != ref_state_111:
                raise RuntimeError(f"11.11 durum eşliği bozuk ({name}):\n{txt}\n--- ref ---\n{ref_state_111}")
        if (
            "score 29\n" not in ref_state_111
            or "logic_rt hot=1 " not in ref_state_111
            or "f10=Boosted" not in ref_state_111
            or "v:keys=1" not in ref_state_111
        ):
            raise RuntimeError(f"11.11 beklenen C23/FSM/skor durumu yok:\n{ref_state_111}")
        if shots_111["pl_proj_replay"] != shots_111["pl_pak_replay"]:
            raise RuntimeError("11.11 project/pak RGB8 piksel eşliği uyuşmuyor")

        # Negatif oyuncu doğrulamaları.
        run_expect_fail(
            [str(player), "--project", str(proj), "--smoke-frames", "5", "--load-save", str(save_v99)],
            "player save_v99",
        )
        run_expect_fail(
            [str(player), "--project", str(proj), "--smoke-frames", "5", "--load-save", str(save_badchk)],
            "player save_badchk",
        )
        run_expect_fail(
            [str(player), "--project", str(proj), "--smoke-frames", "5", "--replay", str(bad_replay)],
            "player bad_replay",
        )

        # D15.8: 18 kalıcı değişken (4 tür, 3 kapsam), Studio Play == live_debug tekrar ==
        # mathot-player --project == mathot-player --pak tam durum özeti ve piksel eşliği.
        pv_proj = Path(f"{prefix}_pvars_proj")
        pv_pak = root / "pvars.pak"
        pv_rply = Path(f"{prefix}_pvars.mtrply")
        pv_cont = Path(f"{prefix}_pvars_cont.mtrply")
        pv_mid = Path(f"{prefix}_pvars_mid.mtsave")
        pv_ed_live = Path(f"{prefix}_pvars_ed_live.state").read_text(encoding="utf-8")
        pv_ed_rep = Path(f"{prefix}_pvars_ed_replay.state").read_text(encoding="utf-8")
        pv_ed_cont = Path(f"{prefix}_pvars_ed_cont.state").read_text(encoding="utf-8")
        if pv_ed_live != pv_ed_rep:
            raise RuntimeError(f"D15.8 editör canlı/tekrar durumu uyuşmuyor!\n{pv_ed_live}\n---\n{pv_ed_rep}")
        if "pvars count=18 " not in pv_ed_live or "state_hash " not in pv_ed_live:
            raise RuntimeError(f"D15.8 beklenen pvars/state_hash alanı yok:\n{pv_ed_live}")

        run_cmd([str(editor), "--pack-pak", str(pv_proj), str(pv_pak)], "pack-pak pvars")

        pv_states: dict[str, str] = {"ed_live": pv_ed_live, "ed_rep": pv_ed_rep}
        pv_shots: dict[str, list[bytes]] = {}
        pv_cont_states: dict[str, str] = {"ed_cont": pv_ed_cont}
        pv_cont_shots: dict[str, list[bytes]] = {}
        for mode_tag, flag, target in (("proj", "--project", pv_proj), ("pak", "--pak", pv_pak)):
            st_p = root / f"pv_{mode_tag}_rep.state"
            sh_p = root / f"pv_{mode_tag}_rep.png"
            out = run_cmd(
                [
                    str(player), flag, str(target),
                    "--smoke-frames", "36",
                    "--width", "640", "--height", "480",
                    "--replay", str(pv_rply),
                    "--state-out", str(st_p),
                    "--shot", str(sh_p),
                ],
                f"player pvars {mode_tag} replay",
            )
            if "PLAYER_PROJECT_OK" not in out:
                raise RuntimeError(f"player pvars {mode_tag} replay çıktı hatası:\n{out}")
            pv_states[f"pl_{mode_tag}"] = st_p.read_text(encoding="utf-8")
            pv_shots[f"pl_{mode_tag}"] = read_rgb_shot(sh_p)

            st_c = root / f"pv_{mode_tag}_cont.state"
            sh_c = root / f"pv_{mode_tag}_cont.png"
            out_c = run_cmd(
                [
                    str(player), flag, str(target),
                    "--smoke-frames", "18",
                    "--width", "640", "--height", "480",
                    "--load-save", str(pv_mid),
                    "--replay", str(pv_cont),
                    "--state-out", str(st_c),
                    "--shot", str(sh_c),
                ],
                f"player pvars {mode_tag} cont",
            )
            if "PLAYER_PROJECT_OK" not in out_c:
                raise RuntimeError(f"player pvars {mode_tag} cont çıktı hatası:\n{out_c}")
            pv_cont_states[f"pl_{mode_tag}_cont"] = st_c.read_text(encoding="utf-8")
            pv_cont_shots[f"pl_{mode_tag}_cont"] = read_rgb_shot(sh_c)

        for name, txt in pv_states.items():
            if txt != pv_ed_live:
                raise RuntimeError(f"D15.8 tam durum özeti eşliği bozuk ({name}):\n{txt}\n--- ref ---\n{pv_ed_live}")
        if pv_shots["pl_proj"] != pv_shots["pl_pak"]:
            raise RuntimeError("D15.8 project/pak RGB8 piksel eşliği uyuşmuyor")

        for name, txt in pv_cont_states.items():
            if txt != pv_ed_cont:
                raise RuntimeError(f"D15.8 kayıt devam durum eşliği bozuk ({name}):\n{txt}\n--- ref ---\n{pv_ed_cont}")
        if pv_cont_shots["pl_proj_cont"] != pv_cont_shots["pl_pak_cont"]:
            raise RuntimeError("D15.8 kayıt devam project/pak RGB8 piksel eşliği uyuşmuyor")

        for bad_tag in ("miss", "type", "cap", "trunc"):
            run_expect_fail(
                [
                    str(player), "--project", str(pv_proj),
                    "--smoke-frames", "5",
                    "--load-save", f"{prefix}_pvars_bad_{bad_tag}.mtsave",
                ],
                f"player pvars bad_{bad_tag}",
            )

    print("logic_adv_ok save_ver_parity=1 c23_replay_parity=1 pvars_d158_parity=1 pak_parity=1 bad_rejected=1")


if __name__ == "__main__":
    main()
