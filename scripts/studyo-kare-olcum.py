"""#155 çok nesneli ve çok animasyonlu 2D sahnede editör/oyuncu kare ölçümü."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


def parse_kv_line(text: str, prefix: str) -> dict[str, str]:
    for line in text.splitlines():
        if line.startswith(prefix + " "):
            out: dict[str, str] = {}
            for tok in line.split()[1:]:
                if "=" in tok:
                    k, v = tok.split("=", 1)
                    out[k] = v
            return out
    raise RuntimeError(f"{prefix} satırı bulunamadı:\n{text}")


def run_cmd(cmd: list[str], cwd: Path, env: dict[str, str], label: str) -> str:
    res = subprocess.run(
        cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=120
    )
    if res.returncode != 0:
        raise RuntimeError(
            f"{label} başarısız (rc={res.returncode}):\n"
            f"CMD: {' '.join(cmd)}\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}"
        )
    return res.stdout


def compare_png_pae(img_a: Path, img_b: Path) -> float:
    cmp = subprocess.run(
        ["magick", "compare", "-metric", "PAE", str(img_a), str(img_b), "null:"],
        capture_output=True,
        text=True,
        timeout=30,
    )
    out = (cmp.stderr or cmp.stdout).strip()
    if not out:
        raise RuntimeError(f"magick compare çıktı vermedi: {img_a} vs {img_b}")
    return float(out.split()[0])


def main() -> int:
    p = argparse.ArgumentParser()
    p.add_argument("editor", help="mathot-editor ikilisi")
    p.add_argument("player", help="mathot-player ikilisi")
    p.add_argument("--probe", default="", help="libmathot_alloc_probe.so yolu")
    p.add_argument("--shots-dir", default="", help="En fazla 2 kalıcı PNG dizini")
    p.add_argument("--save-ref-dir", default="", help="Önce referans metrik ve PNG dizini")
    p.add_argument("--compare-ref-dir", default="", help="Önce referansıyla piksel/durum karşılaştır")
    p.add_argument("--json-out", default="", help="Ölçüm sonuçlarını JSON olarak yaz")
    args = p.parse_args()

    editor = Path(args.editor).resolve()
    player = Path(args.player).resolve()
    probe = Path(args.probe).resolve() if args.probe else (editor.parent / "libmathot_alloc_probe.so")
    if not probe.is_file():
        probe = None

    base_env = dict(os.environ)
    base_env.setdefault("SDL_AUDIO_DRIVER", "dummy")
    probe_env = dict(base_env)
    if probe is not None:
        prev_preload = probe_env.get("LD_PRELOAD", "")
        probe_env["LD_PRELOAD"] = f"{probe}:{prev_preload}" if prev_preload else str(probe)

    with tempfile.TemporaryDirectory(prefix="mathot-155-run-") as tmp_str:
        tmp = Path(tmp_str)
        proj = tmp / "fixture_proj"
        shot_ed_1360 = tmp / "editor-edit-1360x824.png"
        shot_ed_960 = tmp / "editor-edit-960x660.png"
        shot_ep_1360 = tmp / "editor-play-1360x824.png"
        shot_pl_960 = tmp / "player-play-960x600.png"

        # 1. Test-only çok nesneli/çok animasyonlu 2D fixture oluştur
        build_out = run_cmd(
            [str(editor), "--test-frame-perf", str(proj), "build"],
            editor.parent,
            base_env,
            "fixture_build",
        )
        fixture = parse_kv_line(build_out, "FRAME_PERF_FIXTURE_OK")
        if int(fixture["nodes"]) != 128 or int(fixture["clips"]) != 16:
            raise RuntimeError(f"Beklenmeyen fixture boyutu: {fixture}")

        runs = [
            (
                "editor_edit_1360x824",
                [str(editor), "--test-frame-perf", str(proj), "edit", str(shot_ed_1360)],
                shot_ed_1360,
            ),
            (
                "editor_edit_960x660",
                [str(editor), "--test-frame-perf-compact", str(proj), "edit", str(shot_ed_960)],
                shot_ed_960,
            ),
            (
                "editor_play_1360x824",
                [str(editor), "--test-frame-perf", str(proj), "play", str(shot_ep_1360)],
                shot_ep_1360,
            ),
            (
                "player_play_960x600",
                [str(player), "--project", str(proj), "--frame-perf", str(shot_pl_960)],
                shot_pl_960,
            ),
        ]

        results: dict[str, dict[str, str]] = {}
        for key, cmd, shot in runs:
            out = run_cmd(cmd, editor.parent, probe_env, key)
            perf = parse_kv_line(out, "FRAME_PERF_OK")
            life = parse_kv_line(out, "FRAME_PERF_LIFETIME")
            if int(life.get("ok", "0")) != 1:
                raise RuntimeError(f"{key} kaynak ömrü başarısız: {life}")
            if probe is not None and int(perf.get("probe", "0")) != 1:
                raise RuntimeError(f"{key} bellek tahsis probu etkinleşmedi: {perf}")
            if int(perf.get("tex_destroyed_delta", "1")) != 0:
                raise RuntimeError(f"{key} kare döngüsünde beklenmeyen doku yıkımı: {perf}")
            if not shot.is_file() or shot.stat().st_size == 0:
                raise RuntimeError(f"{key} ekran görüntüsü üretilemedi: {shot}")
            perf["lifetime_expected"] = life["expected"]
            perf["lifetime_destroyed"] = life["destroyed"]
            results[key] = perf

        # Editör oynatma ile bağımsız oyuncu birebir deterministik durum eşliği
        ep = results["editor_play_1360x824"]
        pl = results["player_play_960x600"]
        if ep["state_hash"] != pl["state_hash"] or ep["score"] != pl["score"]:
            raise RuntimeError(
                f"Editör oynatma ve bağımsız oyuncu durumu uyuşmuyor: "
                f"editor=(hash={ep['state_hash']} score={ep['score']}) != "
                f"player=(hash={pl['state_hash']} score={pl['score']})"
            )

        # İsteğe bağlı en fazla 2 kalıcı görsel (1360x824 ve 960x660)
        if args.shots_dir:
            sdir = Path(args.shots_dir)
            sdir.mkdir(parents=True, exist_ok=True)
            for old in sdir.glob("*.png"):
                old.unlink()
            shutil.copy2(shot_ed_1360, sdir / "scene-perf-1360x824.png")
            shutil.copy2(shot_ed_960, sdir / "scene-perf-960x660.png")

        if args.save_ref_dir:
            rdir = Path(args.save_ref_dir)
            rdir.mkdir(parents=True, exist_ok=True)
            shutil.copy2(shot_ed_1360, rdir / "editor-edit-1360x824.png")
            shutil.copy2(shot_ed_960, rdir / "editor-edit-960x660.png")
            shutil.copy2(shot_ep_1360, rdir / "editor-play-1360x824.png")
            shutil.copy2(shot_pl_960, rdir / "player-play-960x600.png")
            (rdir / "metrics.json").write_text(
                json.dumps(results, indent=2), encoding="utf-8"
            )

        pae_report: dict[str, float] = {}
        if args.compare_ref_dir:
            rdir = Path(args.compare_ref_dir)
            ref_metrics = json.loads((rdir / "metrics.json").read_text(encoding="utf-8"))
            for key, shot_name, cur_shot in [
                ("editor_edit_1360x824", "editor-edit-1360x824.png", shot_ed_1360),
                ("editor_edit_960x660", "editor-edit-960x660.png", shot_ed_960),
                ("editor_play_1360x824", "editor-play-1360x824.png", shot_ep_1360),
                ("player_play_960x600", "player-play-960x600.png", shot_pl_960),
            ]:
                if results[key]["state_hash"] != ref_metrics[key]["state_hash"]:
                    raise RuntimeError(
                        f"Önce/sonra durum özeti değişti ({key}): "
                        f"{ref_metrics[key]['state_hash']} -> {results[key]['state_hash']}"
                    )
                if results[key]["score"] != ref_metrics[key]["score"]:
                    raise RuntimeError(
                        f"Önce/sonra puan değişti ({key}): "
                        f"{ref_metrics[key]['score']} -> {results[key]['score']}"
                    )
                pae = compare_png_pae(rdir / shot_name, cur_shot)
                pae_report[key] = pae
                if pae > 257.0:
                    raise RuntimeError(f"Önce/sonra piksel farkı aşıldı ({key}): PAE={pae}")

        if args.json_out:
            Path(args.json_out).write_text(
                json.dumps({"results": results, "pae": pae_report}, indent=2),
                encoding="utf-8",
            )

        for key, d in results.items():
            print(
                f"{key}: draws={d['draw_calls_p50']}/{d['draw_calls_p95']} "
                f"cpu_p50/p95={d['cpu_p50_us']}/{d['cpu_p95_us']}us "
                f"(step={d['step_p50_us']}/{d['step_p95_us']} draw={d['draw_p50_us']}/{d['draw_p95_us']}) "
                f"present_p50/p95={d['present_p50_us']}/{d['present_p95_us']}us "
                f"alloc_p50/p95={d['alloc_p50']}/{d['alloc_p95']} "
                f"realloc_p50/p95={d['realloc_p50']}/{d['realloc_p95']} "
                f"(m={d['malloc_sum']} c={d['calloc_sum']} r={d['realloc_sum']} f={d['free_sum']} "
                f"step_a={d['step_alloc_sum']} draw_a={d['draw_alloc_sum']} pres_a={d['present_alloc_sum']}) "
                f"rss={d['rss_before_mb']}->{d['rss_after_mb']}MB "
                f"life={d['lifetime_destroyed']}/{d['lifetime_expected']} "
                f"clipped={d['clipped']} hash={d['state_hash']}"
            )
        if pae_report:
            pae_str = " ".join(f"{k}={v:.0f}" for k, v in pae_report.items())
            print(f"FRAME_PERF_PARITY_OK {pae_str}")
        print(
            f"FRAME_PERF_ALL_OK editor_player_hash={ep['state_hash']} "
            f"score={ep['score']} probe={ep['probe']}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
