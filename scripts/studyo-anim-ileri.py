"""Alan 07 (Animasyon) ileri kabul testi: tek-tetikleme olay, eğri eşliği ve aynı kare senkronizasyonu."""

import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from studio_png import read_rgb_rows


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


def load_rgba(path: Path, expected_size: tuple[int, int] | None = None) -> tuple[int, int, bytes]:
    w, h, rows = read_rgb_rows(path.read_bytes(), path, force_rgba=True)
    if expected_size is not None and (w, h) != expected_size:
        raise RuntimeError(f"{path} boyut uyuşmuyor: {(w, h)} != {expected_size}")
    raw = b"".join(rows)
    if len(raw) != w * h * 4:
        raise RuntimeError(f"{path} RGBA bayt uzunluğu uyumsuz: {len(raw)}")
    return w, h, raw


def crop_top_left(src: bytes, sw: int, sh: int, cw: int, ch: int) -> bytes:
    if cw > sw or ch > sh:
        raise RuntimeError(f"Kırpma boyutu kaynağı aşıyor: {(cw, ch)} > {(sw, sh)}")
    out = bytearray(cw * ch * 4)
    row_bytes = cw * 4
    for y in range(ch):
        s_off = y * sw * 4
        d_off = y * row_bytes
        out[d_off : d_off + row_bytes] = src[s_off : s_off + row_bytes]
    return bytes(out)


def max_channel_diff(a: bytes, b: bytes) -> int:
    if len(a) != len(b):
        raise RuntimeError(f"Görüntü bayt uzunlukları farklı: {len(a)} != {len(b)}")
    diff = 0
    for x, y in zip(a, b):
        d = abs(x - y)
        if d > diff:
            diff = d
    return diff


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-anim-ileri.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"
        curves_ref = root / "curves.ref"
        out_prefix = root / "aa"
        pak_file = root / "game.pak"

        build_out = run_cmd(
            [str(editor), "--test-anim-adv-build", str(proj), str(curves_ref)],
            "anim adv build",
        )
        if "ANIM_ADV_BUILD_OK keys=17 curves=5 events=3 samples=102" not in build_out:
            raise RuntimeError(f"Beklenen ANIM_ADV_BUILD_OK satırı yok:\n{build_out}")
        for suffix in (".timeline", ".particles", ".camera", ".fsm"):
            if not (proj / "scenes" / f"main.mtscene{suffix}").is_file():
                raise RuntimeError(f"scenes/main.mtscene{suffix} oluşmadı")

        reopen_out = run_cmd(
            [
                str(editor),
                "--test-anim-adv-reopen",
                str(proj),
                str(curves_ref),
                str(out_prefix),
            ],
            "anim adv reopen",
        )
        for marker in ("ANIM_ADV_CURVES_OK ", "ANIM_ADV_SYNC_OK "):
            if marker not in reopen_out:
                raise RuntimeError(f"Beklenen {marker} satırı yok:\n{reopen_out}")
        for line in build_out.splitlines() + reopen_out.splitlines():
            if line.startswith(("ANIM_ADV_BUILD_OK", "ANIM_ADV_CURVES_OK", "ANIM_ADV_SYNC_OK")):
                print(line)

        if "frame_delta=0 particles=12" not in reopen_out or "trans_once=1" not in reopen_out:
            raise RuntimeError(f"Aynı kare senkron veya tek-tetikleme hatası:\n{reopen_out}")

        run_cmd([str(editor), "--pack-pak", str(proj), str(pak_file)], "pack-pak")

        worst_pae = 0
        pl_shots: dict[int, bytes] = {}
        for frame_n in (11, 12, 48):
            ed_state = Path(f"{out_prefix}_ed_f{frame_n}.state")
            ed_shot = Path(f"{out_prefix}_ed_f{frame_n}.png")
            pl_state = root / f"pl_f{frame_n}.state"
            pl_shot = root / f"pl_f{frame_n}.png"
            pk_state = root / f"pk_f{frame_n}.state"
            pk_shot = root / f"pk_f{frame_n}.png"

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
                    "--shot",
                    str(pl_shot),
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
                    "--shot",
                    str(pk_shot),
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
            if frame_n == 11 and "anim_fx " in s_pl:
                raise RuntimeError(f"f11 tetik öncesi anim_fx satırı beklenmiyordu:\n{s_pl}")
            if frame_n == 12 and "anim_fx fired=1 ev_frame=12 cam_frame=12 pt_frame=12 particles=12 " not in s_pl:
                raise RuntimeError(f"f12 beklenen anim_fx satırı yok:\n{s_pl}")

            ew, eh, ed_rgba = load_rgba(ed_shot)
            _, _, pl_rgba = load_rgba(pl_shot, (640, 360))
            _, _, pk_rgba = load_rgba(pk_shot, (640, 360))
            if pl_rgba != pk_rgba:
                raise RuntimeError(f"f{frame_n} --project ve --pak piksel çıktısı farklı")
            ed_crop = crop_top_left(ed_rgba, ew, eh, 640, 360)
            pae = max_channel_diff(ed_crop, pl_rgba)
            if pae > worst_pae:
                worst_pae = pae
            if pae > 2:
                raise RuntimeError(f"f{frame_n} editör ve player piksel farkı eşiği aştı: PAE={pae}")
            pl_shots[frame_n] = pl_rgba

        if pl_shots[11] == pl_shots[12]:
            raise RuntimeError("f11 ve f12 piksel çıktısı aynı; kamera sarsıntısı/parçacık görünmüyor")

    print(
        f"anim_adv_ok trans_once=1 curves_reopen=1 same_frame_sync=1 "
        f"pak_parity=1 ed_pae={worst_pae}"
    )


if __name__ == "__main__":
    main()
