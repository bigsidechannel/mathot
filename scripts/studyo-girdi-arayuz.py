"""Alan 09 (Girdi ve oyun arayüzü) ileri kabul testi: rebind kalıcılığı, fare-klavye odak, dar UTF-8 ve renksiz menü."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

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


def lum_at(rows: list[bytes], width: int, height: int, x: int, y: int) -> float:
    if x < 0 or y < 0 or x >= width or y >= height:
        return 0.0
    row = rows[y]
    off = x * 3
    r = row[off] / 255.0
    g = row[off + 1] / 255.0
    b = row[off + 2] / 255.0
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def focus_score(rows: list[bytes], width: int, height: int, rect: tuple[int, int, int, int]) -> float:
    rx, ry, rw, rh = rect
    bar_sum = 0.0
    bar_n = 0
    for y in range(ry + 4, ry + rh - 4):
        for x in range(rx + 2, rx + 6):
            bar_sum += lum_at(rows, width, height, x, y)
            bar_n += 1
    edge_sum = 0.0
    edge_n = 0
    for x in range(rx + 8, rx + rw - 8):
        edge_sum += lum_at(rows, width, height, x, ry)
        edge_sum += lum_at(rows, width, height, x, ry + rh - 1)
        edge_n += 2
    bar = bar_sum / bar_n if bar_n else 0.0
    edge = edge_sum / edge_n if edge_n else 0.0
    return 0.6 * bar + 0.4 * edge


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-girdi-arayuz.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"
        out_prefix = root / "iu"
        pak_file = root / "game.pak"

        build_out = run_cmd(
            [str(editor), "--test-input-ui-build", str(proj)],
            "input_ui build",
        )
        if "INPUT_UI_BUILD_OK " not in build_out:
            raise RuntimeError(f"Beklenen INPUT_UI_BUILD_OK yok:\n{build_out}")
        for rel in ("scenes/main.mtscene.input", "scenes/main.mtscene.ui", "scenes/main.mtscene.fsm"):
            if not (proj / rel).is_file():
                raise RuntimeError(f"Eksik proje dosyası: {rel}")

        reopen_out = run_cmd(
            [str(editor), "--test-input-ui-reopen", str(proj), str(out_prefix)],
            "input_ui reopen",
        )
        for marker in (
            "INPUT_UI_REBIND_OK ",
            "INPUT_UI_FOCUS_OK ",
            "INPUT_UI_UTF8_NARROW_OK ",
            "INPUT_UI_NOCOLOR_OK ",
        ):
            if marker not in reopen_out:
                raise RuntimeError(f"Beklenen {marker} yok:\n{reopen_out}")
        for line in build_out.splitlines() + reopen_out.splitlines():
            if line.startswith(
                (
                    "INPUT_UI_BUILD_OK",
                    "INPUT_UI_REBIND_OK",
                    "INPUT_UI_FOCUS_OK",
                    "INPUT_UI_UTF8_NARROW_OK",
                    "INPUT_UI_NOCOLOR_OK",
                )
            ):
                print(line)

        m_sc = re.search(
            r"sc_d=(\d+) sc_l=(\d+) sc_tab=(\d+) sc_down=(\d+) sc_ret=(\d+)",
            reopen_out,
        )
        m_b2 = re.search(r"b2_xy=(\d+),(\d+)", reopen_out)
        m_rects = re.search(
            r"b1=(\d+),(\d+),(\d+),(\d+) b2=(\d+),(\d+),(\d+),(\d+) "
            r"b3=(\d+),(\d+),(\d+),(\d+)",
            reopen_out,
        )
        if not (m_sc and m_b2 and m_rects):
            raise RuntimeError(f"reopen çıktısı ayrıştırılamadı:\n{reopen_out}")
        sc_d, sc_l, sc_tab, sc_down, sc_ret = (int(g) for g in m_sc.groups())
        b2_x, b2_y = int(m_b2.group(1)), int(m_b2.group(2))
        vals = [int(g) for g in m_rects.groups()]
        rects = [
            (vals[0], vals[1], vals[2], vals[3]),
            (vals[4], vals[5], vals[6], vals[7]),
            (vals[8], vals[9], vals[10], vals[11]),
        ]

        run_cmd([str(editor), "--pack-pak", str(proj), str(pak_file)], "pack-pak")

        # 1. Rebind esligi (10 kare D, 20 kare L)
        rebind_script = root / "rebind.txt"
        rebind_script.write_text(
            f"0 key_down {sc_d}\n10 key_up {sc_d}\n10 key_down {sc_l}\n",
            encoding="utf-8",
        )
        ed_reb = Path(f"{out_prefix}_ed_rebind.state").read_text(encoding="utf-8")
        for tag, flag, target in (("project", "--project", proj), ("pak", "--pak", pak_file)):
            st = root / f"pl_reb_{tag}.state"
            out = run_cmd(
                [
                    str(player), flag, str(target), "--smoke-frames", "30",
                    "--width", "640", "--height", "480",
                    "--test-input-script", str(rebind_script),
                    "--state-out", str(st),
                ],
                f"rebind {tag}",
            )
            if "PLAYER_PROJECT_OK" not in out:
                raise RuntimeError(f"rebind {tag} çıkış hatası:\n{out}")
            got = st.read_text(encoding="utf-8")
            if got != ed_reb:
                raise RuntimeError(
                    f"rebind {tag} durum eşliği uyuşmuyor!\n--- editor ---\n{ed_reb}\n--- {tag} ---\n{got}"
                )

        # 2. Fare -> bos alan -> klavye odak esligi
        focus_script = root / "focus.txt"
        focus_script.write_text(
            f"1 mouse_move {b2_x} {b2_y}\n"
            "2 mouse_move 4 4\n"
            "3 mouse_click 4 4\n"
            f"4 key_down {sc_down}\n"
            f"5 key_up {sc_down}\n"
            f"6 key_down {sc_tab} 1\n"
            f"7 key_up {sc_tab}\n"
            f"8 key_down {sc_ret}\n"
            f"9 key_up {sc_ret}\n",
            encoding="utf-8",
        )
        ed_foc = Path(f"{out_prefix}_ed_focus.state").read_text(encoding="utf-8")
        for tag, flag, target in (("project", "--project", proj), ("pak", "--pak", pak_file)):
            st = root / f"pl_foc_{tag}.state"
            out = run_cmd(
                [
                    str(player), flag, str(target), "--smoke-frames", "10",
                    "--width", "640", "--height", "480",
                    "--test-input-script", str(focus_script),
                    "--state-out", str(st),
                ],
                f"focus {tag}",
            )
            if "PLAYER_PROJECT_OK" not in out:
                raise RuntimeError(f"focus {tag} çıkış hatası:\n{out}")
            got = st.read_text(encoding="utf-8")
            if got != ed_foc:
                raise RuntimeError(
                    f"focus {tag} durum eşliği uyuşmuyor!\n--- editor ---\n{ed_foc}\n--- {tag} ---\n{got}"
                )

        # 3. 3 odak karesi icin project/pak piksel esligi ve gri-ton kor odak siniflandirmasi
        for target_idx in range(3):
            lines = []
            frame = 1
            for _ in range(target_idx + 1):
                lines.append(f"{frame} key_down {sc_down}")
                lines.append(f"{frame + 1} key_up {sc_down}")
                frame += 2
            scr = root / f"menu_{target_idx}.txt"
            scr.write_text("\n".join(lines) + "\n", encoding="utf-8")
            shot_proj = root / f"shot_proj_{target_idx}.png"
            shot_pak = root / f"shot_pak_{target_idx}.png"
            run_cmd(
                [
                    str(player), "--project", str(proj), "--smoke-frames", str(frame + 2),
                    "--width", "640", "--height", "480",
                    "--test-input-script", str(scr), "--shot", str(shot_proj),
                ],
                f"shot proj {target_idx}",
            )
            run_cmd(
                [
                    str(player), "--pak", str(pak_file), "--smoke-frames", str(frame + 2),
                    "--width", "640", "--height", "480",
                    "--test-input-script", str(scr), "--shot", str(shot_pak),
                ],
                f"shot pak {target_idx}",
            )
            wp, hp, rows_p_gen = read_rgb8_rows(
                shot_proj.read_bytes(), str(shot_proj), expected_size=(640, 480)
            )
            wk, hk, rows_k_gen = read_rgb8_rows(
                shot_pak.read_bytes(), str(shot_pak), expected_size=(640, 480)
            )
            rows_p = list(rows_p_gen)
            rows_k = list(rows_k_gen)
            if (wp, hp) != (wk, hk) or rows_p != rows_k:
                raise RuntimeError(f"menu focus={target_idx} project/pak piksel eşliği uyuşmuyor")
            scores = [focus_score(rows_p, wp, hp, rect) for rect in rects]
            best = max(range(3), key=lambda k: scores[k])
            max_other = max(scores[k] for k in range(3) if k != target_idx)
            margin = scores[target_idx] - max_other
            if best != target_idx or margin < 0.25:
                raise RuntimeError(
                    f"menu focus={target_idx} gri-ton sınıflandırma başarısız: "
                    f"best={best} scores={scores} margin={margin:.3f}"
                )

        # 4. Dar 320x480 gorunumde project/pak ui_overflow=0, durum ve piksel esligi
        narrow_states: dict[str, str] = {}
        narrow_rows: dict[str, list[bytes]] = {}
        for tag, flag, target in (("project", "--project", proj), ("pak", "--pak", pak_file)):
            st = root / f"pl_narrow_{tag}.state"
            shot = root / f"shot_narrow_{tag}.png"
            out = run_cmd(
                [
                    str(player), flag, str(target), "--smoke-frames", "4",
                    "--width", "320", "--height", "480",
                    "--state-out", str(st), "--shot", str(shot),
                ],
                f"narrow 320x480 {tag}",
            )
            if "PLAYER_PROJECT_OK" not in out:
                raise RuntimeError(f"narrow 320x480 {tag} çıkış hatası:\n{out}")
            state_txt = st.read_text(encoding="utf-8")
            rt_lines = [ln for ln in state_txt.splitlines() if ln.startswith("input_ui_rt ")]
            if len(rt_lines) != 1 or " ui_overflow=0 " not in rt_lines[0]:
                raise RuntimeError(
                    f"narrow 320x480 {tag} ui_overflow!=0:\n{state_txt}"
                )
            wn, hn, rows_n_gen = read_rgb8_rows(
                shot.read_bytes(), str(shot), expected_size=(320, 480)
            )
            if (wn, hn) != (320, 480):
                raise RuntimeError(f"narrow 320x480 {tag} boyut hatası: {wn}x{hn}")
            narrow_states[tag] = state_txt
            narrow_rows[tag] = list(rows_n_gen)
        if narrow_states["project"] != narrow_states["pak"]:
            raise RuntimeError(
                "narrow 320x480 project/pak durum eşliği uyuşmuyor!\n"
                f"--- project ---\n{narrow_states['project']}\n--- pak ---\n{narrow_states['pak']}"
            )
        if narrow_rows["project"] != narrow_rows["pak"]:
            raise RuntimeError("narrow 320x480 project/pak piksel eşliği uyuşmuyor")

    print("input_ui_adv_ok rebind=1 focus_handoff=1 utf8_narrow=1 nocolor_menu=1 pak_parity=1")


if __name__ == "__main__":
    main()
