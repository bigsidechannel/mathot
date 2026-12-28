"""mathot_scenes için tracy-csvexport -u -p çıktısını denetle."""
import argparse
import csv
import io
import math
import os
from pathlib import Path
import re
import statistics
import sys

REQUIRED_COLUMNS = {"name", "exec_time_ns", "value"}
PLOT_NAMES = ("mathot FPS", "mathot frame ms", "mathot draw calls")
ZONE_NAME = "mathot CPU frame"
_INT_RE = re.compile(r"[+-]?[0-9]+")


class _ErrorParser(argparse.ArgumentParser):
    def error(self, message: str) -> None:
        sys.stderr.write(f"Hata: {message}\n")
        raise SystemExit(2)


def _parse_int(raw: str, label: str, line_no: int) -> int:
    if not _INT_RE.fullmatch(raw):
        raise ValueError(f"Satır {line_no}: geçersiz {label} tamsayısı ({raw!r}).")
    return int(raw)


def inspect_tracy_csv(csv_file: Path | str) -> dict[str, object]:
    text_path = os.fspath(csv_file)
    if not isinstance(text_path, str) or "\x00" in text_path or not text_path.strip():
        raise ValueError("CSV dosya yolu boş veya geçersiz.")
    path = Path(text_path)
    if not path.exists() or not path.is_file():
        raise ValueError(f"CSV dosyası bulunamadı veya normal dosya değil: {path}")
    if path.stat().st_size <= 0:
        raise ValueError(f"CSV dosyası boş: {path}")

    try:
        raw_text = path.read_bytes().decode("utf-8", errors="strict")
    except (UnicodeDecodeError, OSError) as exc:
        raise ValueError(f"CSV geçerli UTF-8 olarak okunamadı: {exc}") from exc

    if "\x00" in raw_text:
        raise ValueError("CSV içinde NUL baytı bulundu.")
    if not raw_text.strip():
        raise ValueError("CSV içeriği boş.")

    reader = csv.reader(io.StringIO(raw_text, newline=""), strict=True)
    try:
        header = next(reader, None)
    except csv.Error as exc:
        raise ValueError(f"CSV başlığı ayrıştırılamadı: {exc}") from exc

    if header is None or not header:
        raise ValueError("CSV başlık satırı eksik.")
    if header[0].startswith("\ufeff"):
        header[0] = header[0].removeprefix("\ufeff")
    if any(not col.strip() for col in header):
        raise ValueError("CSV başlığında boş sütun adı var.")
    if len(set(header)) != len(header):
        raise ValueError("CSV başlığında yinelenen sütun adı var.")
    missing_cols = sorted(REQUIRED_COLUMNS - set(header))
    if missing_cols:
        raise ValueError(
            "CSV gerekli sütunları içermiyor (-u -p çıktısı bekleniyor): "
            + ", ".join(missing_cols)
        )

    idx_name = header.index("name")
    idx_val = header.index("value")
    idx_exec = header.index("exec_time_ns")
    idx_ts = header.index("ns_since_start") if "ns_since_start" in header else None

    values: dict[str, list[float]] = {name: [] for name in PLOT_NAMES}
    last_plot_ts: dict[str, int] = {}
    zones = 0
    partial_zones = 0
    row_count = 0

    try:
        for line_no, row in enumerate(reader, start=2):
            row_count += 1
            if not row:
                raise ValueError(f"Satır {line_no}: boş CSV satırı.")
            if len(row) != len(header):
                raise ValueError(
                    f"Satır {line_no}: sütun sayısı uyuşmuyor (beklenen {len(header)}, bulunan {len(row)})."
                )
            name = row[idx_name]
            if not name.strip():
                raise ValueError(f"Satır {line_no}: boş ölçüm/bölge adı.")

            ts: int | None = None
            if idx_ts is not None:
                raw_ts = row[idx_ts].strip()
                if raw_ts != "":
                    ts = _parse_int(raw_ts, "ns_since_start", line_no)

            if name in values:
                if row[idx_exec].strip() != "":
                    raise ValueError(
                        f"Satır {line_no}: {name} ölçüm satırı exec_time_ns taşımamalı."
                    )
                raw_v = row[idx_val].strip()
                if raw_v == "":
                    raise ValueError(f"Satır {line_no}: {name} değeri boş.")
                try:
                    val = float(raw_v)
                except ValueError as exc:
                    raise ValueError(
                        f"Satır {line_no}: {name} değeri sayı değil ({raw_v!r})."
                    ) from exc
                if not math.isfinite(val):
                    raise ValueError(
                        f"Satır {line_no}: {name} değeri sonlu değil ({raw_v!r})."
                    )
                if idx_ts is not None:
                    if ts is None:
                        raise ValueError(
                            f"Satır {line_no}: {name} satırında ns_since_start eksik."
                        )
                    prev = last_plot_ts.get(name)
                    if prev is not None and ts < prev:
                        raise ValueError(
                            f"Satır {line_no}: {name} zaman damgası geriye gitti ({ts} < {prev})."
                        )
                    last_plot_ts[name] = ts
                values[name].append(val)
            elif name == ZONE_NAME:
                raw_exec = row[idx_exec].strip()
                if raw_exec == "":
                    raise ValueError(f"Satır {line_no}: {ZONE_NAME} exec_time_ns boş.")
                exec_ns = _parse_int(raw_exec, "exec_time_ns", line_no)
                if exec_ns > 0:
                    zones += 1
                else:
                    partial_zones += 1
                    if partial_zones > 2:
                        raise ValueError(
                            f"Satır {line_no}: çok fazla sıfır/negatif sınırlı {ZONE_NAME} bölgesi ({partial_zones})."
                        )
    except csv.Error as exc:
        raise ValueError(f"CSV ayrıştırma hatası: {exc}") from exc

    if row_count == 0:
        raise ValueError("CSV başlık dışında veri satırı içermiyor.")

    fps = values["mathot FPS"]
    times = values["mathot frame ms"]
    draws = values["mathot draw calls"]
    if not zones or not times or len(times) != len(fps) or len(times) != len(draws):
        raise ValueError("CPU bölgeleri veya aynı sayıda üç ölçüm dizisi bulunamadı.")

    for index, (rate, ms, count) in enumerate(zip(fps, times, draws)):
        # CSV'de değerler altı ondalığa yuvarlanır.
        if (
            not (ms > 0 and rate > 0 and count == 2)
            or not math.isclose(ms * rate, 1000.0, rel_tol=1e-5)
        ):
            raise ValueError(f"Tutarsız örnek {index} ({rate} FPS, {ms} ms, {count} çizim).")

    return {
        "zones": zones,
        "partial_zones": partial_zones,
        "samples": len(times),
        "median_ms": statistics.median(times),
        "median_fps": statistics.median(fps),
    }


def main(argv: list[str] | None = None) -> int:
    parser = _ErrorParser(description=__doc__)
    parser.add_argument("csv_file")
    args = parser.parse_args(argv)
    try:
        stats = inspect_tracy_csv(args.csv_file)
    except (ValueError, OSError, csv.Error) as exc:
        sys.stderr.write(f"Hata: {exc}\n")
        return 2
    print(
        f"{stats['zones']} CPU bölgesi, {stats['samples']} ölçüm, "
        f"ortanca {stats['median_ms']:.3f} ms, {stats['median_fps']:.2f} FPS, "
        "her karede 2 çizim."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
