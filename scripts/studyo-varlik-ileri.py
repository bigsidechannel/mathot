"""Alan 10 (Varlık yönetimi) ileri kabul testi: yeniden adlandırma kimliği, bozuk reimport önizleme koruma ve silinen kaynak önbellek temizliği."""

import math
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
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


def png_chunk(tag: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def write_solid_png(path: Path, width: int, height: int, rgba: tuple[int, int, int, int]) -> None:
    row = b"\x00" + bytes(rgba) * width
    raw = row * height
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    data = b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"IDAT", zlib.compress(raw)) + png_chunk(b"IEND", b"")
    path.write_bytes(data)


def write_sine_wav(path: Path, freq_hz: float = 440.0, duration_s: float = 0.25) -> None:
    sr = 24000
    n = int(sr * duration_s)
    buf = bytearray()
    for i in range(n):
        val = int(12000.0 * math.sin(2.0 * math.pi * freq_hz * i / sr))
        buf.extend(struct.pack("<h", val))
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(bytes(buf))


def main() -> None:
    if len(sys.argv) != 3:
        sys.exit(
            "Kullanım: python3 scripts/studyo-varlik-ileri.py "
            "build-gpu/mathot-editor build-gpu/mathot-player"
        )
    editor = Path(sys.argv[1]).resolve(strict=True)
    player = Path(sys.argv[2]).resolve(strict=True)

    with tempfile.TemporaryDirectory() as root_str:
        root = Path(root_str)
        proj = root / "proj"
        out_prefix = root / "aa"
        pak_file = root / "game.pak"
        red_png = root / "hero.png"
        green_png = root / "extra.png"
        wav_path = root / "sfx.wav"

        write_solid_png(red_png, 16, 16, (235, 30, 30, 255))
        write_solid_png(green_png, 16, 16, (30, 225, 45, 255))
        write_sine_wav(wav_path)

        build_out = run_cmd(
            [
                str(editor), "--test-asset-adv-build",
                str(proj), str(red_png), str(green_png), str(wav_path),
            ],
            "asset_adv build",
        )
        m_build = re.search(
            r"ASSET_ADV_BUILD_OK hero_id=(\d+) sfx_id=(\d+) extra_id=(\d+)",
            build_out,
        )
        if not m_build:
            raise RuntimeError(f"Beklenen ASSET_ADV_BUILD_OK yok:\n{build_out}")
        b_hero_id, b_sfx_id, b_extra_id = (int(g) for g in m_build.groups())

        # Editör kapalıyken diskte yeniden adlandırma (10.06 dış taşıma yolu).
        src_moved = proj / "assets/chars/hero_renamed.png"
        dst_moved = proj / "assets/chars/hero_disk_moved.png"
        if not src_moved.is_file():
            raise RuntimeError(f"Beklenen yeniden adlandırılmış dosya yok: {src_moved}")
        src_moved.rename(dst_moved)

        reopen_out = run_cmd(
            [
                str(editor), "--test-asset-adv-reopen",
                str(proj), str(red_png), str(green_png), str(out_prefix),
            ],
            "asset_adv reopen",
        )
        for marker in (
            "ASSET_ADV_RENAME_OK ",
            "ASSET_ADV_REIMPORT_OK ",
            "ASSET_ADV_CACHE_CLEAN_OK ",
        ):
            if marker not in reopen_out:
                raise RuntimeError(f"Beklenen {marker} yok:\n{reopen_out}")
        for line in build_out.splitlines() + reopen_out.splitlines():
            if line.startswith(
                (
                    "ASSET_ADV_BUILD_OK",
                    "ASSET_ADV_RENAME_OK",
                    "ASSET_ADV_REIMPORT_OK",
                    "ASSET_ADV_CACHE_CLEAN_OK",
                )
            ):
                print(line)

        m_ren = re.search(r"ASSET_ADV_RENAME_OK hero_id=(\d+) sfx_id=(\d+)", reopen_out)
        if not m_ren:
            raise RuntimeError(f"ASSET_ADV_RENAME_OK ayrıştırılamadı:\n{reopen_out}")
        r_hero_id, r_sfx_id = int(m_ren.group(1)), int(m_ren.group(2))
        if (r_hero_id, r_sfx_id) != (b_hero_id, b_sfx_id) or b_extra_id == 0:
            raise RuntimeError(
                f"Varlık kimliği korunmadı: build=({b_hero_id},{b_sfx_id}) reopen=({r_hero_id},{r_sfx_id})"
            )

        meta_txt = (proj / "project.meta").read_text(encoding="utf-8")
        if "assets/chars/hero_disk_moved.png" not in meta_txt:
            raise RuntimeError(f"project.meta içinde hero_disk_moved.png yok:\n{meta_txt}")
        if "assets/audio/sfx_renamed.wav" not in meta_txt:
            raise RuntimeError(f"project.meta içinde sfx_renamed.wav yok:\n{meta_txt}")
        if "extra.png" in meta_txt or "sheet.png" in meta_txt:
            raise RuntimeError(f"project.meta silinen kaynakları hâlâ içeriyor:\n{meta_txt}")
        expected_imp = f"import={r_hero_id}|pixel_art|srgb|premultiplied|off"
        if expected_imp not in meta_txt:
            raise RuntimeError(
                f"project.meta içinde beklenen D16.1 import= satırı yok ({expected_imp}):\n{meta_txt}"
            )

        # Paketle ve editör/proje/pak üçlü eşliğini + yeşil kurtarma karesini doğrula.
        run_cmd([str(editor), "--pack-pak", str(proj), str(pak_file)], "pack-pak")
        # Player should see a newly added file without updating Studio's registry.
        meta_before = (proj / "project.meta").read_bytes()
        write_sine_wav(proj / "assets" / "player_only.wav")
        ed_state = Path(f"{out_prefix}_ed.state").read_text(encoding="utf-8")
        expected_ameta = (
            "ameta assets/chars/hero_disk_moved.png pixel_art srgb premultiplied off"
        )
        if expected_ameta not in ed_state:
            raise RuntimeError(
                f"Editör durum dosyasında D16.1 ameta satırı yok:\n{ed_state}"
            )
        states: dict[str, str] = {}
        rows_map: dict[str, list[bytes]] = {}
        for tag, flag, target in (("project", "--project", proj), ("pak", "--pak", pak_file)):
            st = root / f"pl_{tag}.state"
            shot = root / f"shot_{tag}.png"
            out = run_cmd(
                [
                    str(player), flag, str(target), "--smoke-frames", "10",
                    "--width", "640", "--height", "480",
                    "--state-out", str(st), "--shot", str(shot),
                ],
                f"player {tag}",
            )
            if "PLAYER_PROJECT_OK" not in out:
                raise RuntimeError(f"player {tag} çıkış hatası:\n{out}")
            states[tag] = st.read_text(encoding="utf-8")
            wp, hp, rows_gen = read_rgb8_rows(
                shot.read_bytes(), str(shot), expected_size=(640, 480)
            )
            if (wp, hp) != (640, 480):
                raise RuntimeError(f"player {tag} boyut hatası: {wp}x{hp}")
            rows_map[tag] = list(rows_gen)

        if (proj / "project.meta").read_bytes() != meta_before:
            raise RuntimeError("Player varlık taraması project.meta dosyasını değiştirdi")
        if ed_state != states["project"] or ed_state != states["pak"]:
            raise RuntimeError(
                "Durum eşliği uyuşmuyor!\n"
                f"--- editor ---\n{ed_state}\n"
                f"--- project ---\n{states['project']}\n"
                f"--- pak ---\n{states['pak']}"
            )
        if rows_map["project"] != rows_map["pak"]:
            raise RuntimeError("project/pak RGB8 piksel eşliği uyuşmuyor")

        # D16.1: Bozuk project.meta Player tarafında sıkı reddedilmeli ve disk değişmemeli.
        bad_proj = root / "bad_meta_proj"
        shutil.copytree(proj, bad_proj)
        bad_meta_bytes = (
            b"mathot-assets-v1\nnext=2000\n"
            b"asset=1001|0|111|1000|assets/chars/hero_disk_moved.png\n"
            b"import=1001|invalid_profile|srgb|straight|on\n"
        )
        (bad_proj / "project.meta").write_bytes(bad_meta_bytes)
        bad_res = subprocess.run(
            [
                str(player), "--project", str(bad_proj), "--smoke-frames", "2",
                "--width", "640", "--height", "480",
            ],
            capture_output=True, text=True, timeout=30,
            env={**os.environ, "SDL_AUDIO_DRIVER": "dummy"},
        )
        if bad_res.returncode == 0:
            raise RuntimeError("mathot-player bozuk project.meta dosyasını reddetmedi")
        if (bad_proj / "project.meta").read_bytes() != bad_meta_bytes:
            raise RuntimeError("mathot-player reddettiği bozuk project.meta dosyasını değiştirdi")

        # D16.1: Eksik project.meta (eski proje) Player'da sıfır yazımla çalışmalı.
        leg_proj = root / "legacy_no_meta_proj"
        shutil.copytree(proj, leg_proj)
        (leg_proj / "project.meta").unlink()
        leg_state = root / "pl_legacy.state"
        leg_out = run_cmd(
            [
                str(player), "--project", str(leg_proj), "--smoke-frames", "4",
                "--width", "640", "--height", "480",
                "--state-out", str(leg_state),
            ],
            "player legacy no meta",
        )
        if "PLAYER_PROJECT_OK" not in leg_out:
            raise RuntimeError(f"player legacy çıkış hatası:\n{leg_out}")
        if (leg_proj / "project.meta").exists():
            raise RuntimeError("Player eksik project.meta olan eski projede dosya oluşturdu")
        if "asset_meta " in leg_state.read_text(encoding="utf-8"):
            raise RuntimeError("Eski projede açık import üstverisi varmış gibi raporlandı")

        r_sum = 0.0
        g_sum = 0.0
        n_px = 0
        for y in range(232, 248):
            row = rows_map["project"][y]
            for x in range(312, 328):
                off = x * 3
                r_sum += row[off]
                g_sum += row[off + 1]
                n_px += 1
        mean_r = r_sum / n_px
        mean_g = g_sum / n_px
        if mean_g <= 140.0 or mean_r >= 60.0:
            raise RuntimeError(
                f"Kurtarılan yeşil hero beklenmediği renkte: mean_r={mean_r:.1f} mean_g={mean_g:.1f}"
            )

    print("asset_adv_ok rename_id=1 bad_reimport_preserve=1 delete_cache_clean=1 import_meta_d161=1 pak_parity=1")


if __name__ == "__main__":
    main()
