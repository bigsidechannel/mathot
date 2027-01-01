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
REPO = "https://github.com/melihbaha/mathot"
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
            url = REPO + "/blob/main/docs/ROADMAP.md"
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
    txt(30, 82, "2.0 kabul ölçütleri", 36, weight=700)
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


def future_catalog(text, packs):
    """Read GH definitions once. Multiple deliveries may cover the same goal."""
    areas, goals = {}, {}
    current = None
    for line in text.splitlines():
        if line.startswith("### Alan "):
            num, title = line[9:].split(" · ", 1)
            if not re.fullmatch(r"[0-9]{2}", num) or num in areas or not title.strip():
                raise ValueError(line)
            current = num
            title, short = title.rsplit(" <!-- ", 1)
            if not short.endswith(" -->") or not short[:-4].strip() or len(short[:-4]) > 34:
                raise ValueError(line)
            areas[num] = dict(short=f"{num}   {short[:-4]}", area=f"{num} · {title}", items=[])
        elif line.lstrip().startswith("-") and re.search(r"GH-\d", line):
            match = re.fullmatch(r"- \*\*`(GH-([0-9]{2})\.[0-9]{2})` · (.+?):\*\* (.+)", line)
            if not match:
                raise ValueError(line)
            ident, num, title, detail = match.groups()
            if num != current or ident in goals or not detail.strip():
                raise ValueError(ident)
            item = dict(id=ident, name=title.replace("`", ""), state="planned", date="-",
                        ref="Hedef kataloğu", url=f"{REPO}/blob/main/docs/GELECEK_HEDEFLERI.md",
                        note=detail, waves=[])
            goals[ident] = item
            areas[num]["items"].append(item)
    if not goals or any(not group["items"] for group in areas.values()):
        raise ValueError("Boş hedef kataloğu veya alan")
    priority = ["planned", "blocked", "active", "ready", "done"]
    for pack in packs.values():
        for ident in set(re.findall(r"\bGH-\d+(?:\.\d+)*", pack["name"])):
            if ident not in goals:
                raise ValueError(f'{pack["id"]} · bilinmeyen hedef {ident}')
            item = goals[ident]
            item["waves"].append(pack["id"])
            item["state"] = max(item["state"], pack["state"], key=priority.index)
            item.update(ref=", ".join(item["waves"]), url=pack["url"])
    return list(areas.values())


def coverage(groups, end):
    items = [item for group in groups for item in group["items"]]
    total = len(items)
    done = sum(item["state"] == "done" for item in items)
    ratio = f"%{100*done/total:.1f}".replace(".", ",")
    height = 170 + 44 * len(groups)
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1080 {height}" width="1080" height="{height}" role="img">',
           f'<title>Mathot 2.1 → 3.0+ · {done}/{total} hedefe tamamlanmış paket bağlı</title>',
           f'<rect width="1080" height="{height}" fill="#0d1117" rx="14"/>',
           '<g font-family="DejaVu Sans,sans-serif" fill="#eef5ff">',
           '<text x="30" y="47" font-size="30" font-weight="bold">2.1 → 3.0+   /   Paket kapsamı</text>',
           f'<text x="1050" y="47" text-anchor="end" fill="#42d392" font-size="32">{done}/{total}   ·   {ratio}</text>',
           f'<text x="30" y="80" font-size="18">{end:%d.%m.%Y}   ·   {len(groups)} alan   ·   {total-done} hedefte tamamlanmış paket kaydı yok</text>',
           '<text x="30" y="109" font-size="16" fill="#b1bfd0">Her hedef bir kez sayılır. Yeşil bölüm en az bir paket teslimini gösterir. Tam kabul ayrıca değerlendirilir.</text>']
    report = ["# Mathot 2.1 → 3.0+ hedef kapsamı", "",
              f"{end:%d.%m.%Y} · {len(groups)} alan · {done}/{total} ({ratio}) · {total-done} hedefte tamamlanmış paket kaydı yok.", "",
              "[Hedef tanımları](../GELECEK_HEDEFLERI.md) · [Paket kanıtları](../DALGA_KUYRUGU.md) · [Hesap yöntemi](README.md)", "",
              "Paket sütunu tüm bağlantıları içerir. Kapsam için en az bir tamamlanmış paket yeterlidir. Tam kabul ayrıca değerlendirilir.", ""]
    for i, group in enumerate(groups):
        area, rows = group["area"], group["items"]
        n = sum(row["state"] == "done" for row in rows)
        y = 152 + i*44
        svg.extend([f'<text x="30" y="{y}" font-size="18">{escape(group["short"])}</text>',
                    f'<rect x="485" y="{y-14}" width="420" height="14" rx="4" fill="#34445b"/>',
                    f'<rect x="485" y="{y-14}" width="{420*n/len(rows):.2f}" height="14" rx="4" fill="#42d392"/>',
                    f'<text x="1050" y="{y}" text-anchor="end" font-size="17">{n}/{len(rows)}   %{100*n/len(rows):.0f}</text>'])
        report.extend([f"## {area} ({n}/{len(rows)})", "", "| Kimlik | Hedef | Paket | Durum |", "|---|---|---|---|"])
        for row in rows:
            status = "Teslim var" if row["state"] == "done" else STATES[row["state"]][0]
            name = row["name"].replace("|", r"\|")
            refs = ", ".join(row["waves"]) or "—"
            report.append(f'| {row["id"]} | {name} | {refs} | {status} |')
        report.append("")
    return "\n".join(svg + ["</g></svg>", ""]), "\n".join(report)


def studio_progress(packs):
    """Count verified deliveries per phase, independent of earlier GH coverage."""
    phases = [
        ("D15", "Engine neutrality"),
        ("D16", "Rendering and assets"),
        ("D19", "Public SDK and fonts"),
        ("D17", "Studio workspace"),
        ("D18", "Distribution and docs"),
    ]
    rows = []
    for wave, label in phases:
        states = [p["state"] for key, p in packs.items() if key.startswith(wave + ".")]
        if not states:
            raise ValueError(f"Studio programında eksik dalga {wave}")
        rows.append((label, states.count("done"), len(states)))
    total = sum(n for _, _, n in rows)
    done = sum(d for _, d, _ in rows)
    svg = [
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1080 305" width="1080" height="305" role="img">',
        f'<title>Mathot 2.1 · {done}/{total} packages verified</title>',
        '<rect width="1080" height="305" rx="14" fill="#0d1117"/>',
        '<g font-family="DejaVu Sans,sans-serif" font-size="20" fill="#eef5ff">',
        '<text x="32" y="46" font-size="25" font-weight="bold">Mathot 2.1   /   Implementation plan</text>',
        f'<text x="1048" y="46" text-anchor="end" fill="#42d392">{done}/{total} verified</text>',
    ]
    for index, (label, count, size) in enumerate(rows, 1):
        y = 46 + 45 * index
        svg.append(f'<text x="32" y="{y}" fill="#a8b8ce">0{index}</text>')
        svg.append(f'<text x="85" y="{y}">{escape(label)}</text>')
        for k in range(size):
            color = "#42d392" if k < count else "#34445b"
            svg.append(f'<rect x="{358+580*k/size:.1f}" y="{y-15}" width="{580/size-5:.1f}" height="16" rx="3" fill="{color}"/>')
        svg.append(f'<text x="1048" y="{y}" text-anchor="end">{count}/{size}</text>')
    return "\n".join(svg + ["</g></svg>", ""])


def build():
    packs = packages((ROOT / "docs/DALGA_KUYRUGU.md").read_text(encoding="utf8"))
    with (BASE / "kriterler.tsv").open(encoding="utf8") as f:
        reader = csv.reader(f, delimiter="\t")
        if next(reader) != "id alan durum tarih kaynak kabul".split():
            raise ValueError("Kriter başlıkları")
        groups = catalog(reader, packs)
    end = date.fromisoformat((BASE / "tarih.txt").read_text().strip())
    future = future_catalog((ROOT / "docs/GELECEK_HEDEFLERI.md").read_text(encoding="utf8"), packs)
    readme = (ROOT / "README.md").read_text(encoding="utf8")
    for link in ("docs/atlas/studio.svg", "docs/atlas/future.svg", "docs/atlas/progress.svg", "docs/atlas/HEDEFLER.md"):
        if f"]({link})" not in readme:
            raise ValueError(f"README bağlantısı eksik {link}")
    chart, report = coverage(future, end)
    data = dict(groups=groups, future=future, packs=list(packs.values()), states=STATES,
                end=end.isoformat(), stats=stats(groups, end))
    template = (BASE / "panel.html.in").read_text(encoding="utf8")
    encoded = json.dumps(data, ensure_ascii=False).replace("<", r"\u003c")
    return {"studio.svg": studio_progress(packs), "future.svg": chart, "HEDEFLER.md": report,
            "progress.svg": svg(groups, data["packs"], end), "index.html": template.replace("@DATA@", encoded)}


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
