"""mathot_scenes için tracy-csvexport -u -p çıktısını denetle."""
import argparse
import csv
import math
import statistics

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("csv_file")
args = parser.parse_args()
values = {"mathot FPS": [], "mathot frame ms": [], "mathot draw calls": []}
zones = 0
with open(args.csv_file, encoding="utf-8", newline="") as source:
    for row in csv.DictReader(source):
        name = row["name"]
        if name in values:
            values[name].append(float(row["value"]))
        elif name == "mathot CPU frame" and int(row["exec_time_ns"]) > 0:
            zones += 1
fps = values["mathot FPS"]
times = values["mathot frame ms"]
draws = values["mathot draw calls"]
if not zones or not times or len(times) != len(fps) or len(times) != len(draws):
    parser.error("CPU bölgeleri veya aynı sayıda üç ölçüm dizisi bulunamadı.")
for index, (rate, ms, count) in enumerate(zip(fps, times, draws)):
    # CSV'de değerler altı ondalığa yuvarlanır.
    if (not (ms > 0 and rate > 0 and count == 2)
            or not math.isclose(ms * rate, 1000, rel_tol=1e-5)):
        parser.error(f"Tutarsız örnek {index} ({rate} FPS, {ms} ms, {count} çizim).")
print(f"{zones} CPU bölgesi, {len(times)} ölçüm, ortanca {statistics.median(times):.3f} ms, "
      f"{statistics.median(fps):.2f} FPS, her karede 2 çizim.")
