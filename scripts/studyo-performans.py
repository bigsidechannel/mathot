"""Küçük (8 nesne) ve büyük (256 nesne) sahnelerde editör performans ve sınır kontrolü."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile

p = argparse.ArgumentParser()
p.add_argument("editor")
p.add_argument("--software", action="store_true", help="llvmpipe yazılım sürücüsü eşiklerini kullan")
args = p.parse_args()

editor = Path(args.editor).resolve()

LIMITS_HW = {
    8: dict(open_ms=50.0, select_ms=2.0, save_ms=20.0, frame_p95_ms=20.0, rss_mb=256.0),
    256: dict(open_ms=100.0, select_ms=5.0, save_ms=50.0, frame_p95_ms=20.0, rss_mb=384.0),
}
LIMITS_SW = {
    8: dict(open_ms=150.0, select_ms=10.0, save_ms=80.0, frame_p95_ms=250.0, rss_mb=512.0),
    256: dict(open_ms=250.0, select_ms=15.0, save_ms=120.0, frame_p95_ms=300.0, rss_mb=512.0),
}
limits_map = LIMITS_SW if args.software else LIMITS_HW

with tempfile.TemporaryDirectory() as root_str:
    root = Path(root_str)
    for count in (8, 256):
        proj = root / f"sahne_{count}"
        run = subprocess.run(
            [editor, "--test-perf", proj, str(count)],
            cwd=editor.parent,
            capture_output=True,
            text=True,
            timeout=60,
        )
        if run.returncode != 0:
            raise RuntimeError(
                f"mathot-editor --test-perf başarısız (rc={run.returncode}):\n"
                f"STDOUT: {run.stdout}\nSTDERR: {run.stderr}"
            )
        m = re.search(
            r"PERF_OK nodes=(\d+) open_ms=([\d.]+) select_ms=([\d.]+) "
            r"save_ms=([\d.]+) frame_p50_ms=([\d.]+) frame_p95_ms=([\d.]+) rss_mb=([\d.]+)",
            run.stdout,
        )
        if not m:
            raise RuntimeError(f"PERF_OK bulunamadı: {run.stdout}\n{run.stderr}")
        vals = {
            "nodes": int(m.group(1)),
            "open_ms": float(m.group(2)),
            "select_ms": float(m.group(3)),
            "save_ms": float(m.group(4)),
            "frame_p50_ms": float(m.group(5)),
            "frame_p95_ms": float(m.group(6)),
            "rss_mb": float(m.group(7)),
        }
        lim = limits_map[count]
        for k, max_v in lim.items():
            if vals[k] > max_v:
                raise RuntimeError(
                    f"Sınır aşıldı (nodes={count}, {k}={vals[k]} > {max_v}): {run.stdout.strip()}"
                )
        print(
            f"perf_pass nodes={vals['nodes']} open={vals['open_ms']:.2f}ms "
            f"select={vals['select_ms']:.4f}ms save={vals['save_ms']:.2f}ms "
            f"p50={vals['frame_p50_ms']:.2f}ms p95={vals['frame_p95_ms']:.2f}ms "
            f"rss={vals['rss_mb']:.1f}MB"
        )
