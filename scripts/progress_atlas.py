"""Mathot Progress Atlas. Yalnız standart kitaplık kullanır."""
import argparse
import csv
from datetime import date, timedelta
from html import escape
import json
from pathlib import Path
import re
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / "docs/atlas"
REPO = "https://github.com/bigsidechannel/mathot"
STATES = {
    "done": ("Tamamlandı", "#42d392"),
    "ready": ("Test bekliyor", "#60b7ff"),
    "active": ("Geliştiriliyor", "#ffbf57"),
    "planned": ("Planlandı", "#65748a"),
    "blocked": ("Engel var", "#ff777b"),
    "human": ("İnsan / cihaz", "#c79aff"),
    "unknown": ("Kanıt aranıyor", "#34445b"),
}
MARKS = {"x": "done", " ": "planned", "~": "active", "!": "blocked", "?": "ready"}


def packages(text):
    result = {}
    for line in text.splitlines():
        if not re.match(r"^(?:\| D\d+\.|- \[.\] D\d+\.)", line):
            continue
        if line.startswith("|"):
            ident, mark, label, commit, proof = (s.strip() for s in line.strip("|").split("|", 4))
            mark = mark.strip("`")
            commit = commit.strip("`")
            if mark == "[x]" and (not re.fullmatch("[a-f0-9]{7,40}", commit) or proof in ("", "-")):
                raise ValueError(ident)
            note = f"{commit} · {proof}"
        else:
            mark, ident, label = line[2:5], *line[6:].split(" ", 1)
            note = label
        if not re.fullmatch(r"D\d+\.\d+", ident) or ident in result or mark not in [f"[{m}]" for m in MARKS]:
            raise ValueError(line)
        label, note = label.replace("`", ""), note.replace("`", "")
        result[ident] = dict(id=ident, name=label, state=MARKS[mark[1]], note=note,
                             ref="Dalga kuyruğu", url=f"{REPO}/blob/main/docs/DALGA_KUYRUGU.md")
    if not result:
        raise ValueError("Paket bulunamadı")
    return result


def catalog(rows, packs):
    groups = {}
    ids = set()
    for row in rows:
        ident, area, state, stamp, ref, label = row
        num = int(ident[:2])
        if not re.fullmatch(r"\d{2}\.\d{2}", ident) or ident in ids or not label.strip() or state not in STATES:
            raise ValueError(ident)
        ids.add(ident)
        group = groups.setdefault(num, {"area": area, "items": []})
        if not area or group["area"] != area:
            raise ValueError(area)
        note = ""
        if ref in packs:
            item = packs[ref]
            state = item["state"]
            note, url = item["note"], item["url"]
        elif re.fullmatch(r"#[1-9]\d*", ref):
            url = REPO + "/issues/" + ref[1:]
            note = "GitHub iş kapanışı" if state == "done" else "İş kaydı"
        elif ref == "plan" and state != "done":
            url = REPO + "/blob/main/docs/2D_MOTOR_YOL_HARITASI.md"
            note = "Yol haritası · doğrulama kaydı eklenmedi"
        else:
            raise ValueError(f"{ident} kaynak eksik: {ref}")
        if state == "done":
            if ref == "#96" or date.fromisoformat(stamp).isoformat() != stamp:
                raise ValueError(ident)
        elif stamp != "-":
            raise ValueError(f"{ident} tamamlanmadan tarih verilmiş")
        group["items"].append(dict(id=ident, name=label, state=state, date=stamp,
                                    ref=ref, url=url, note=note))
    if set(groups) != set(range(1, 14)):
        raise ValueError("13 alan bekleniyor")
    return [groups[i] for i in sorted(groups)]


def stats(groups, end):
    items = [item for g in groups for item in g["items"]]
    dates = sorted(date.fromisoformat(i["date"]) for i in items if i["state"] == "done")
    if dates and dates[-1] > end:
        raise ValueError("Rapor tarihinden sonra kapanış")
    return len(items), len(dates), sum(end - d < timedelta(days=7) for d in dates), [
        [d.isoformat(), dates.count(d)] for d in sorted(set(dates))]


def svg(groups, packs, end):
    total, done, week, events = stats(groups, end)
    width, gap = 1080, 38
    columns = min(12, max(len(g["items"]) for g in groups))
    step = min(gap, 450 // columns)
    rows = max((len(g["items"]) + columns - 1) // columns for g in groups)
    pitch = 62 + rows * step
    bottom = 178 + 7 * pitch
    height = bottom + 112
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}" role="img">',
             f'<title>Mathot Progress Atlas · {done}/{total} kayıtlı ölçüt</title>',
             f'<rect width="{width}" height="{height}" rx="14" fill="#0d1117"/>',
             '<g font-family="DejaVu Sans, sans-serif">']

    def txt(x, y, value, size=16, color="#eef5ff", weight=400, anchor="start"):
        parts.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{color}" text-anchor="{anchor}">{escape(str(value))}</text>')

    def rect(x, y, w, h, color, r=3):
        parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{color}"/>')

    mint, muted = STATES["done"][1], "#b1bfd0"
    txt(30, 36, "MATHOT    /    VULKAN  1.3    +    C23", 16, mint, 700)
    txt(30, 82, "2D motor hedefleri", 36, weight=700)
    txt(30, 112, f"{end:%d.%m.%Y}    ·    13 alan    ·    Son 7 günde +{week} ölçüt", 17, muted)
    txt(1050, 73, f"%{100*done/total:.1f}".replace(".", ","), 52, mint, 700, "end")
    txt(1050, 109, f"{done}/{total} tamamlandı    ·    {total-done} açık", 19, muted, 400, "end")
    items = [t for g in groups for t in g["items"]]
    dx = 1020 / total
    for i, t in enumerate(items):
        rect(30+i*dx, 129, dx*.84, 11, STATES[t["state"]][1], 1)
    x = 30
    for state, (name, color) in STATES.items():
        count = sum(t["state"] == state for t in items)
        if count:
            rect(x, 154, 14, 14, color)
            txt(x+21, 167, f"{name} ({count})", 14, muted)
            x += 36 + 8 * (len(name) + len(str(count)) + 3)
    for i, group in enumerate(groups):
        cells = group["items"]
        x, y = 30 + i % 2 * 516, 184 + i // 2 * pitch
        rect(x, y, 504, pitch-9, "#161d27", 6)
        txt(x+14, y+28, f"{i+1:02}", 16, muted, 700)
        txt(x+48, y+28, group["area"], 18, weight=700)
        n = sum(t["state"] == "done" for t in cells)
        txt(x+488, y+28, f"{n}/{len(cells)}   %{100*n/len(cells):.0f}", 17, mint, 700, "end")
        for k, t in enumerate(cells):
            cx, cy = x+14+(k%columns)*step, y+42+(k//columns)*step
            name, color = STATES[t["state"]]
            title = f'{t["id"]} · {t["name"]} · {name} · {t["ref"]}'
            parts.append(f'<g id="goal-{t["id"]}"><title>{escape(title)}</title>')
            rect(cx, cy, step-4, step-4, color)
            ink = "#eef5ff" if t["state"] in ("unknown", "planned") else "#071d23"
            txt(cx+(step-4)/2, cy+(step-4)/2+5, t["id"][-2:], 15, ink, 700, "middle")
            parts.append("</g>")
    y = bottom - pitch + 6
    rect(546, y, 504, pitch-9, "#161d27", 6)
    txt(560, y+28, "Birikimli ilerleme", 18, weight=700)
    n = 0
    for i, (day, count) in enumerate(events):
        n += count
        w = 462/len(events)
        h = 31*n/done
        x = 560+i*w
        parts.append(f'<g><title>{day} · {n}/{total}</title>')
        rect(x, y+70-h, w*.85, h, mint, 1)
        parts.append("</g>")
    if events:
        for day, x, anchor in [(events[0][0],560,"start"),(events[-1][0],1034,"end")]:
            txt(x, y+86, day[8:]+"."+day[5:7], 13, muted, anchor=anchor)
    txt(30, bottom+32, "Geliştirme paketleri", 17, weight=700)
    txt(1050, bottom+32, f'{sum(p["state"]=="done" for p in packs)}/{len(packs)}   ·   Hedef oranına dahil edilmez', 16, muted, anchor="end")
    dx = 1020/len(packs)
    for i, p in enumerate(packs):
        rect(30+i*dx, bottom+46, dx*.82, 14, STATES[p["state"]][1], 1)
    txt(30, bottom+92, "Her numaralı kare bir kabul ölçütü. Alan ve kare numarası birlikte kayıt kodunu verir (ör. 06.05).", 16, muted)
    return "\n".join(parts+["</g></svg>",""])


def build():
    packs = packages((ROOT / "docs/DALGA_KUYRUGU.md").read_text(encoding="utf8"))
    with (BASE / "kriterler.tsv").open(encoding="utf8") as f:
        reader = csv.reader(f, delimiter="\t")
        if next(reader) != "id alan durum tarih kaynak kabul".split():
            raise ValueError("Kriter başlıkları")
        groups = catalog(reader, packs)
    end = date.fromisoformat((BASE / "tarih.txt").read_text().strip())
    data = dict(groups=groups, packs=list(packs.values()), states=STATES,
                end=end.isoformat(), stats=stats(groups, end))
    template = (BASE / "panel.html.in").read_text(encoding="utf8")
    encoded = json.dumps(data, ensure_ascii=False).replace("<", r"\u003c")
    return {"progress.svg": svg(groups, data["packs"], end), "index.html": template.replace("@DATA@", encoded)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for name, content in build().items():
        path = BASE / name
        if path.is_symlink():
            raise SystemExit(f"Bağlantı reddedildi: {path}")
        if path.exists() and path.read_text(encoding="utf8") == content:
            continue
        if args.check:
            raise SystemExit(f"Atlas güncel değil: {name}")
        with tempfile.TemporaryDirectory(dir=BASE) as d:
            target = Path(d) / name
            target.write_text(content, encoding="utf8")
            target.replace(path)
    print("Mathot Progress Atlas OK")


if __name__ == "__main__":
    main()
