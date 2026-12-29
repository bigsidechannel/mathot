"""D7.7: sahne-birlestir.py ve atlas-aktar.py çakışma, bozuk girdi ve bayt koruma regresyon testi."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

REPO = Path(__file__).resolve().parents[1]
MERGER = REPO / "scripts" / "sahne-birlestir.py"
ATLAS = REPO / "scripts" / "atlas-aktar.py"


def fnv1a_64(data: bytes) -> str:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x}"


def fhex(val: float) -> str:
    return struct.pack(">f", val).hex()


def make_scene_bytes(rows: list[tuple]) -> bytes:
    lines = [
        f"{nid}|{pid}|{fhex(x)}|{fhex(y)}|{fhex(rad)}|{fhex(sx)}|{fhex(sy)}|{vis}|{name}|{asset}"
        for nid, pid, x, y, rad, sx, sy, vis, name, asset in rows
    ]
    body = ("\n".join(lines) + ("\n" if lines else "")).encode("utf-8")
    return f"mathot-scene-v1\nchecksum={fnv1a_64(body)}\n".encode("utf-8") + body


def write_scene(path: Path, rows: list[tuple]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(make_scene_bytes(rows))


def snapshot(root: Path) -> dict[str, bytes]:
    if not root.exists():
        return {}
    return {
        p.relative_to(root).as_posix(): p.read_bytes()
        for p in sorted(root.rglob("*"))
        if p.is_file() and not p.is_symlink()
    }


def make_chunk(tag: bytes, data: bytes, *, bad_crc: bool = False) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    if bad_crc:
        crc ^= 0x1
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def make_png_bytes(
    w: int,
    h: int,
    color: tuple[int, int, int, int],
    *,
    bad_crc: bool = False,
    corrupt_idat: bool = False,
    trailing: bytes = b"",
) -> bytes:
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    raw_rows = (b"\x00" + bytes(color) * w) * h
    idat_data = b"bozuk-zlib-verisi" if corrupt_idat else zlib.compress(raw_rows)
    return (
        b"\x89PNG\r\n\x1a\n"
        + make_chunk(b"IHDR", ihdr)
        + make_chunk(b"IDAT", idat_data, bad_crc=bad_crc)
        + make_chunk(b"IEND", b"")
        + trailing
    )


def run_expect_fail(cmd: list[str], label: str, *, allow_stdout_json: bool = False) -> str:
    res = subprocess.run(cmd, capture_output=True, text=True, timeout=20)
    combined = res.stdout + res.stderr
    if res.returncode == 0 or "Hata:" not in combined:
        raise AssertionError(f"{label} reddedilmedi (rc={res.returncode}):\n{combined}")
    if allow_stdout_json:
        json.loads(res.stdout)
    return combined


def verify_scene_checksum(path: Path) -> list[str]:
    raw = path.read_bytes()
    hdr = b"mathot-scene-v1\nchecksum="
    if not raw.startswith(hdr):
        raise AssertionError(f"Geçersiz çıktı başlığı: {path}")
    checksum = raw[len(hdr):len(hdr) + 16].decode("ascii")
    body = raw[len(hdr) + 17:]
    if fnv1a_64(body) != checksum:
        raise AssertionError(f"Çıktı FNV-1a sağlama toplamı hatalı: {path}")
    return body.decode("utf-8").splitlines()


def check_merger(root: Path) -> None:
    work = root / "merge"
    work.mkdir()
    base = work / "base.mtscene"
    left = work / "left.mtscene"
    right = work / "right.mtscene"
    out = work / "out.mtscene"

    base_rows = [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Player", "assets/player.png"),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Box", "assets/box.png"),
        (3, 0, 2.0, 0.0, 0.0, 1.0, 1.0, 1, "Goal", "assets/goal.png"),
        (4, 0, 3.0, 0.0, 0.0, 1.0, 1.0, 1, "Enemy", "assets/enemy.png"),
        (5, 0, 4.0, 0.0, 0.0, 1.0, 1.0, 1, "Coin", "assets/coin.png"),
    ]
    left_rows = [
        (1, 0, 1.5, 0.0, 0.0, 1.0, 1.0, 1, "Player", "assets/player.png"),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Box", "assets/box.png"),
        (3, 0, 4.0, 0.0, 0.0, 1.0, 1.0, 1, "Goal", "assets/goal.png"),
        # 4 silindi (sağ düzenledi)
        (5, 0, 5.5, 0.0, 0.0, 1.0, 1.0, 1, "Coin", "assets/coin.png"),
        (6, 0, 6.0, 0.0, 0.0, 1.0, 1.0, 1, "NewLeft", "assets/left.png"),
    ]
    right_rows = [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Player", "assets/player.png"),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Crate", "assets/box.png"),
        (3, 0, 5.0, 0.0, 0.0, 1.0, 1.0, 1, "Goal", "assets/goal.png"),
        (4, 0, 3.5, 0.0, 0.0, 1.0, 1.0, 1, "Enemy", "assets/enemy.png"),
        # 5 silindi (sol düzenledi)
        (6, 0, 6.0, 0.0, 0.0, 1.0, 1.0, 1, "NewRight", "assets/right.png"),
    ]
    write_scene(base, base_rows)
    write_scene(left, left_rows)
    write_scene(right, right_rows)
    sentinel = make_scene_bytes([(9, 0, 9.0, 9.0, 0.0, 1.0, 1.0, 1, "Sentinel", "")])
    out.write_bytes(sentinel)
    before = snapshot(work)

    if fhex(1.0) != "3f800000" or fhex(4.0) != "40800000":
        raise AssertionError("fhex C scene.c büyük uçlu IEEE-754 biçimiyle uyuşmuyor")

    # 1. --cancel mevcut çıktıyı ve girdileri bayt düzeyinde korur.
    r_cancel = subprocess.run(
        [sys.executable, str(MERGER), "--base", str(base), "--left", str(left),
         "--right", str(right), "--out", str(out), "--cancel", "--json"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rep_cancel = json.loads(r_cancel.stdout)
    if (
        rep_cancel["changed_ids"] != [1, 2, 3, 4, 5, 6]
        or len(rep_cancel["field_conflicts"]) != 2
        or len(rep_cancel["delete_edit_conflicts"]) != 2
        or rep_cancel["hierarchy_conflicts"] != []
        or rep_cancel["written"] is not False
        or snapshot(work) != before
    ):
        raise AssertionError(f"--cancel raporu veya bayt koruma hatalı:\n{r_cancel.stdout}")

    # 2. --out verilmeden salt karşılaştırma 0 ile çıkar ve dosyaları değiştirmez.
    r_diff = subprocess.run(
        [sys.executable, str(MERGER), "--base", str(base), "--left", str(left),
         "--right", str(right), "--json"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if json.loads(r_diff.stdout)["written"] is not False or snapshot(work) != before:
        raise AssertionError("Salt karşılaştırma dosyaları değiştirdi")

    # 3. Çözülmemiş çakışma --out varken sıfır dışı çıkar ve mevcut çıktıyı korur.
    run_expect_fail(
        [sys.executable, str(MERGER), "--base", str(base), "--left", str(left),
         "--right", str(right), "--out", str(out), "--json"],
        "çözülmemiş çakışma",
        allow_stdout_json=True,
    )
    if snapshot(work) != before:
        raise AssertionError("Çözülmemiş çakışma sonrası dosya baytları değişti")

    # 4. Geçersiz --choose biçimleri ve alan çakışmasına yanlış seçim reddedilir.
    bad_choices = [
        ["3"],
        ["abc=left"],
        ["0=left"],
        ["3=gecersiz"],
        ["3=left", "3=right"],
        ["3=keep"],
        ["3=delete"],
        ["6=keep"],
        ["6=delete"],
    ]
    for opts in bad_choices:
        cmd = [sys.executable, str(MERGER), "--base", str(base), "--left", str(left),
               "--right", str(right), "--out", str(out)]
        for o in opts:
            cmd.extend(["--choose", o])
        run_expect_fail(cmd, f"geçersiz --choose {opts}")
        if snapshot(work) != before:
            raise AssertionError(f"Geçersiz --choose sonrası bayt değişimi: {opts}")

    # 5. Tüm çakışmalar geçerli seçildiğinde atomik çıktı ve sağlama toplamı doğrulanır.
    r_ok = subprocess.run(
        [sys.executable, str(MERGER), "--base", str(base), "--left", str(left),
         "--right", str(right), "--out", str(out),
         "--choose", "3=right", "--choose", "4=keep",
         "--choose", "5=delete", "--choose", "6=right", "--json"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    rep_ok = json.loads(r_ok.stdout)
    out_lines = verify_scene_checksum(out)
    if (
        rep_ok["written"] is not True
        or rep_ok["merged_count"] != 5
        or len(out_lines) != 5
        or not out_lines[1].endswith("|Crate|assets/box.png")
        or not out_lines[2].startswith(f"3|0|{fhex(5.0)}|")
        or not out_lines[4].endswith("|NewRight|assets/right.png")
    ):
        raise AssertionError(f"Geçerli birleştirme çıktısı hatalı:\n{r_ok.stdout}\n{out_lines}")

    # 6. Birleşik ebeveyn grafiği çakışmaları (missing_parent ve parent_cycle) engellenir.
    hier = root / "merge_hier"
    hier.mkdir()
    hb = hier / "base.mtscene"
    hl = hier / "left.mtscene"
    hr = hier / "right.mtscene"
    ho = hier / "out.mtscene"
    ho.write_bytes(sentinel)

    # 6a. Sol ebeveyni (1) silerken sağ yeni çocuğu (2) 1'e bağladı.
    write_scene(hb, [(1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Root", "")])
    write_scene(hl, [])
    write_scene(hr, [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Root", ""),
        (2, 1, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Child", ""),
    ])
    hb_snap = snapshot(hier)
    run_expect_fail(
        [sys.executable, str(MERGER), "--base", str(hb), "--left", str(hl),
         "--right", str(hr), "--out", str(ho), "--json"],
        "eksik ebeveyn birleşmesi",
        allow_stdout_json=True,
    )
    if snapshot(hier) != hb_snap:
        raise AssertionError("missing_parent birleşmesi çıktıyı değiştirdi")

    # 6b. Silme/düzenleme çakışmasında ebeveyn için delete seçilince çocuk yetim kalır.
    write_scene(hb, [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Root", ""),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Child", ""),
    ])
    write_scene(hl, [(2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Child", "")])
    write_scene(hr, [
        (1, 0, 2.0, 0.0, 0.0, 1.0, 1.0, 1, "Root", ""),
        (2, 1, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "Child", ""),
    ])
    hb_snap = snapshot(hier)
    run_expect_fail(
        [sys.executable, str(MERGER), "--base", str(hb), "--left", str(hl),
         "--right", str(hr), "--out", str(ho), "--choose", "1=delete", "--json"],
        "delete sonrası yetim çocuk",
        allow_stdout_json=True,
    )
    if snapshot(hier) != hb_snap:
        raise AssertionError("yetim çocuk birleşmesi çıktıyı değiştirdi")

    # 6c. Dallar arası ebeveyn döngüsü: sol 1->2, sağ 2->1.
    write_scene(hb, [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "A", ""),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "B", ""),
    ])
    write_scene(hl, [
        (1, 2, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "A", ""),
        (2, 0, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "B", ""),
    ])
    write_scene(hr, [
        (1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "A", ""),
        (2, 1, 1.0, 0.0, 0.0, 1.0, 1.0, 1, "B", ""),
    ])
    hb_snap = snapshot(hier)
    r_cyc = subprocess.run(
        [sys.executable, str(MERGER), "--base", str(hb), "--left", str(hl),
         "--right", str(hr), "--out", str(ho), "--json"],
        capture_output=True, text=True, timeout=20,
    )
    if (
        r_cyc.returncode == 0
        or "Hata:" not in r_cyc.stderr
        or len(json.loads(r_cyc.stdout)["hierarchy_conflicts"]) != 2
        or snapshot(hier) != hb_snap
    ):
        raise AssertionError(f"parent_cycle denetimi hatalı:\n{r_cyc.stdout}\n{r_cyc.stderr}")

    # 7. Bozuk sahne girdi matrisi.
    bad_dir = root / "merge_bad"
    bad_dir.mkdir()
    good_s = bad_dir / "good.mtscene"
    bad_out = bad_dir / "out.mtscene"
    write_scene(good_s, [(1, 0, 0.0, 0.0, 0.0, 1.0, 1.0, 1, "Ok", "")])
    bad_out.write_bytes(sentinel)
    out_dir = bad_dir / "out_dir"
    out_dir.mkdir()

    run_expect_fail(
        [sys.executable, str(MERGER), "--base", str(bad_dir / "missing.mtscene"),
         "--left", str(good_s), "--right", str(good_s), "--out", str(bad_out)],
        "eksik sahne",
    )
    run_expect_fail(
        [sys.executable, str(MERGER), "--base", str(out_dir),
         "--left", str(good_s), "--right", str(good_s), "--out", str(bad_out)],
        "dizin --base",
    )
    run_expect_fail(
        [sys.executable, str(MERGER), "--base", str(good_s),
         "--left", str(good_s), "--right", str(good_s), "--out", str(out_dir)],
        "dizin --out",
    )

    def raw_scene(body: bytes, tag: str = "mathot-scene-v1", csum: str | None = None) -> bytes:
        s = fnv1a_64(body) if csum is None else csum
        return f"{tag}\nchecksum={s}\n".encode("utf-8") + body

    valid_line = f"1|0|{fhex(0.0)}|{fhex(0.0)}|{fhex(0.0)}|{fhex(1.0)}|{fhex(1.0)}|1|Ok|\n".encode()
    bad_payloads = {
        "nul": valid_line + b"\x00",
        "bad_utf8": b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|\xff|\n",
        "bad_tag": raw_scene(valid_line, tag="mathot-scene-v2"),
        "bad_checksum": raw_scene(valid_line, csum="0000000000000000"),
        "no_trailing_nl": raw_scene(valid_line[:-1]),
        "blank_line": raw_scene(valid_line + b"\n"),
        "nine_cols": raw_scene(b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Ok\n"),
        "eleven_cols": raw_scene(valid_line[:-1] + b"|extra\n"),
        "id_zero": raw_scene(b"0|0|00000000|00000000|00000000|3f800000|3f800000|1|Ok|\n"),
        "dup_id": raw_scene(valid_line + valid_line),
        "self_parent": raw_scene(b"1|1|00000000|00000000|00000000|3f800000|3f800000|1|Ok|\n"),
        "missing_parent": raw_scene(b"1|9|00000000|00000000|00000000|3f800000|3f800000|1|Ok|\n"),
        "cycle": raw_scene(
            b"1|2|00000000|00000000|00000000|3f800000|3f800000|1|A|\n"
            b"2|1|00000000|00000000|00000000|3f800000|3f800000|1|B|\n"
        ),
        "bad_hex": raw_scene(b"1|0|0000000g|00000000|00000000|3f800000|3f800000|1|Ok|\n"),
        "nan": raw_scene(b"1|0|7fc00000|00000000|00000000|3f800000|3f800000|1|Ok|\n"),
        "inf": raw_scene(b"1|0|7f800000|00000000|00000000|3f800000|3f800000|1|Ok|\n"),
        "bad_visible": raw_scene(b"1|0|00000000|00000000|00000000|3f800000|3f800000|2|Ok|\n"),
        "empty_name": raw_scene(b"1|0|00000000|00000000|00000000|3f800000|3f800000|1||\n"),
        "long_name": raw_scene(
            f"1|0|00000000|00000000|00000000|3f800000|3f800000|1|{'a' * 96}|\n".encode()
        ),
        "traversal_asset": raw_scene(
            b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Ok|../x.png\n"
        ),
        "abs_asset": raw_scene(
            b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Ok|/x.png\n"
        ),
        "backslash_asset": raw_scene(
            b"1|0|00000000|00000000|00000000|3f800000|3f800000|1|Ok|a\\b.png\n"
        ),
    }
    for label, payload in bad_payloads.items():
        bad_file = bad_dir / f"{label}.mtscene"
        bad_file.write_bytes(payload)
        before_bad = snapshot(bad_dir)
        run_expect_fail(
            [sys.executable, str(MERGER), "--base", str(bad_file),
             "--left", str(good_s), "--right", str(good_s), "--out", str(bad_out)],
            f"bozuk sahne ({label})",
        )
        if snapshot(bad_dir) != before_bad or bad_out.read_bytes() != sentinel:
            raise AssertionError(f"Bozuk sahne ({label}) bayt korumayı ihlal etti")


def check_atlas(root: Path) -> None:
    work = root / "atlas"
    work.mkdir()
    img = work / "hero.png"
    atlas = work / "hero.atlas"
    v1_bytes = make_png_bytes(72, 72, (200, 80, 40, 255))
    v2_bytes = make_png_bytes(72, 72, (40, 200, 120, 255))
    v3_bytes = make_png_bytes(72, 72, (40, 100, 220, 255))
    v1_src = work / "hero_v1.png"
    v2_src = work / "hero_v2.png"
    v3_src = work / "hero_v3.png"
    v1_src.write_bytes(v1_bytes)
    v2_src.write_bytes(v2_bytes)
    v3_src.write_bytes(v3_bytes)

    # 1. --init ile v1 atlas oluştur ve doğrula.
    r_init = subprocess.run(
        [sys.executable, str(ATLAS), "--atlas", str(atlas), "--init", str(v1_src),
         "--cell-w", "32", "--cell-h", "32", "--margin", "2", "--spacing", "4",
         "--frames", "walk_0,walk_1,jump_0",
         "--clip", "walk=walk_0,walk_1", "--clip", "jump=jump_0",
         "--pivot", "walk_1=0.4,0.9"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    init_doc = json.loads(r_init.stdout)
    # --init kaynak adı hero_v1.png olduğundan testi hero.png üzerinden de doğrula.
    img.write_bytes(v1_bytes)
    init_doc["image"] = "hero.png"
    atlas.write_text(json.dumps(init_doc, ensure_ascii=False, indent=2), encoding="utf-8")
    v1_atlas_bytes = atlas.read_bytes()

    # 2. Henüz .bak yokken başarısız --reimport geride .bak veya .tmp bırakmamalı.
    bad_hdr_only = work / "hdr_only.png"
    bad_hdr_only.write_bytes(v2_bytes[:24])
    before_nobak = snapshot(work)
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(atlas), "--reimport", str(bad_hdr_only),
         "--cell-w", "32", "--cell-h", "32", "--margin", "2", "--spacing", "4",
         "--frames", "walk_0,walk_1,jump_0"],
        "24 bayt kesik PNG (.bak yokken)",
    )
    if snapshot(work) != before_nobak:
        raise AssertionError(".bak yokken başarısız reimport dosya bıraktı veya değiştirdi")

    # 3. Geçerli v1 -> v2 yeniden içe aktarım (.bak içinde v1 saklanır).
    r_re = subprocess.run(
        [sys.executable, str(ATLAS), "--atlas", str(atlas), "--reimport", str(v2_src),
         "--cell-w", "32", "--cell-h", "32", "--margin", "2", "--spacing", "4",
         "--frames", "jump_0,walk_1,walk_0"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    re_doc = json.loads(r_re.stdout)
    bak_img = Path(str(img) + ".bak")
    bak_atlas = Path(str(atlas) + ".bak")
    if (
        re_doc["resolved_clips"] != {"walk": [2, 1], "jump": [0]}
        or re_doc["frames"][1]["pivot"] != [0.4, 0.9]
        or re_doc["broken_clips"] != {}
        or img.read_bytes() != v2_bytes
        or bak_img.read_bytes() != v1_bytes
        or bak_atlas.read_bytes() != v1_atlas_bytes
    ):
        raise AssertionError(f"v1->v2 reimport veya .bak hatalı:\n{r_re.stdout}")

    # 4. Hatalı reimport denemeleri v2'yi ve .bak içindeki v1 yedeğini korumalı.
    bad_crc = work / "bad_crc.png"
    bad_crc.write_bytes(make_png_bytes(72, 72, (1, 2, 3, 255), bad_crc=True))
    bad_idat = work / "bad_idat.png"
    bad_idat.write_bytes(make_png_bytes(72, 72, (1, 2, 3, 255), corrupt_idat=True))
    bad_trail = work / "bad_trail.png"
    bad_trail.write_bytes(make_png_bytes(72, 72, (1, 2, 3, 255), trailing=b"X"))
    fx_ihdr = struct.pack(">IIBBBBB", 72, 72, 8, 6, 0, 0, 0)
    fx_stream = zlib.compress((b"\x00" + bytes((1, 2, 3, 255)) * 72) * 72, 1)
    bad_trailing_zlib = work / "bad_trailing_zlib.png"
    bad_trailing_zlib.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + make_chunk(b"IHDR", fx_ihdr)
        + make_chunk(b"IDAT", fx_stream + b"x")
        + make_chunk(b"IEND", b"")
    )
    bad_split_idat = work / "bad_split_idat.png"
    bad_split_idat.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + make_chunk(b"IHDR", fx_ihdr)
        + make_chunk(b"IDAT", fx_stream[:8])
        + make_chunk(b"tEXt", b"k\x00v")
        + make_chunk(b"IDAT", fx_stream[8:])
        + make_chunk(b"IEND", b"")
    )
    bad_oob_palette = work / "bad_oob_palette.png"
    bad_oob_palette.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + make_chunk(b"IHDR", struct.pack(">IIBBBBB", 72, 72, 8, 3, 0, 0, 0))
        + make_chunk(b"PLTE", bytes(6))
        + make_chunk(b"IDAT", zlib.compress((b"\x00" + b"\x02" + b"\x00" * 71) * 72, 1))
        + make_chunk(b"IEND", b"")
    )
    bad_oversized_dim = work / "bad_oversized_dim.png"
    bad_oversized_dim.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + make_chunk(b"IHDR", struct.pack(">IIBBBBB", 16385, 1, 8, 6, 0, 0, 0))
        + make_chunk(b"IDAT", b"x")
        + make_chunk(b"IEND", b"")
    )
    v2_snap = snapshot(work)

    bad_reimports = [
        ("kesik PNG", bad_hdr_only, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("bozuk CRC", bad_crc, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("bozuk IDAT", bad_idat, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("IEND sonrası veri", bad_trail, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("ek zlib akışı", bad_trailing_zlib, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("bölünmüş IDAT", bad_split_idat, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("sınır dışı palet", bad_oob_palette, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("aşırı PNG boyutu", bad_oversized_dim, "32", "32", "2", "4", "walk_0,walk_1,jump_0", False),
        ("sıfır hücre", v3_src, "0", "32", "2", "4", "walk_0", False),
        ("negatif margin", v3_src, "32", "32", "-1", "4", "walk_0", False),
        ("ızgaraya sığmayan kare", v3_src, "32", "32", "2", "4", "a,b,c,d,e", False),
        ("yinelenen kare kimliği", v3_src, "32", "32", "2", "4", "walk_0,walk_0", False),
        ("geçersiz kare kimliği", v3_src, "32", "32", "2", "4", "bad/id,walk_1", False),
        ("strict-clips kırık klip", v3_src, "32", "32", "2", "4", "walk_0,walk_1", True),
    ]
    for label, png, cw, ch, mg, sp, frames, strict in bad_reimports:
        cmd = [sys.executable, str(ATLAS), "--atlas", str(atlas), "--reimport", str(png),
               "--cell-w", cw, "--cell-h", ch, "--margin", mg, "--spacing", sp,
               "--frames", frames]
        if strict:
            cmd.append("--strict-clips")
        run_expect_fail(cmd, f"hatalı reimport ({label})")
        if snapshot(work) != v2_snap:
            raise AssertionError(f"Hatalı reimport ({label}) v2 veya .bak baytlarını bozdu")

    # 5. --rollback v1 görsel ve atlas baytlarını eksiksiz geri getirmeli.
    r_rb = subprocess.run(
        [sys.executable, str(ATLAS), "--atlas", str(atlas), "--rollback"],
        capture_output=True, text=True, check=True, timeout=20,
    )
    if (
        json.loads(r_rb.stdout)["image_sha256"] != hashlib.sha256(v1_bytes).hexdigest()
        or img.read_bytes() != v1_bytes
        or atlas.read_bytes() != v1_atlas_bytes
    ):
        raise AssertionError("Rollback sonrası v1 baytları eşleşmedi")

    # 6. CLI doğrulama ve geçersiz pivot / bozuk .atlas / bozuk .bak / symlink koruması.
    run_expect_fail([sys.executable, str(ATLAS), "--atlas", str(atlas)], "eylemsiz CLI")
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(atlas), "--rollback",
         "--reimport", str(v2_src), "--cell-w", "32", "--cell-h", "32", "--frames", "a"],
        "çelişen CLI bayrakları",
    )
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(work / "piv.atlas"), "--init", str(v1_src),
         "--cell-w", "32", "--cell-h", "32", "--frames", "a", "--pivot", "a=1.5,0.5"],
        "aralık dışı pivot",
    )

    bad_dir = root / "atlas_bad"
    bad_dir.mkdir()
    outside_png = root / "outside.png"
    outside_png.write_bytes(v1_bytes)
    esc_atlas = bad_dir / "esc.atlas"
    esc_doc = dict(init_doc)
    esc_doc["image"] = "../outside.png"
    esc_atlas.write_text(json.dumps(esc_doc), encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(esc_atlas), "--reimport", str(v2_src),
         "--cell-w", "32", "--cell-h", "32", "--frames", "walk_0"],
        "dizin kaçışı image",
    )
    json_bad = bad_dir / "bad.atlas"
    json_bad.write_text("{bozuk-json", encoding="utf-8")
    run_expect_fail([sys.executable, str(ATLAS), "--atlas", str(json_bad), "--rollback"], "bozuk JSON")

    link_img = bad_dir / "link.png"
    os.symlink(outside_png, link_img)
    link_atlas = bad_dir / "link.atlas"
    link_doc = dict(init_doc)
    link_doc["image"] = "link.png"
    link_atlas.write_text(json.dumps(link_doc), encoding="utf-8")
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(link_atlas), "--reimport", str(v2_src),
         "--cell-w", "32", "--cell-h", "32", "--frames", "walk_0"],
        "symlink atlas görseli",
    )

    # Bozuk .bak durumunda rollback hedef dosyaları değiştirmemeli.
    rb_dir = root / "atlas_bad_bak"
    rb_dir.mkdir()
    cur_img = rb_dir / "hero.png"
    cur_atlas = rb_dir / "hero.atlas"
    cur_img.write_bytes(v2_bytes)
    cur_atlas.write_text(json.dumps(re_doc, ensure_ascii=False, indent=2), encoding="utf-8")
    no_bak_snap = snapshot(rb_dir)
    run_expect_fail([sys.executable, str(ATLAS), "--atlas", str(cur_atlas), "--rollback"], ".bak eksik")
    if snapshot(rb_dir) != no_bak_snap:
        raise AssertionError(".bak eksik rollback hedefi değiştirdi")

    Path(str(cur_img) + ".bak").write_bytes(v3_bytes)  # v1 sha256 ile uyuşmaz
    Path(str(cur_atlas) + ".bak").write_bytes(v1_atlas_bytes)
    bad_bak_snap = snapshot(rb_dir)
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(cur_atlas), "--rollback"],
        ".bak SHA-256 uyuşmazlığı",
    )
    if snapshot(rb_dir) != bad_bak_snap:
        raise AssertionError("Bozuk .bak rollback hedefi değiştirdi")

    Path(str(cur_img) + ".bak").write_bytes(v1_bytes[:24])
    bad_bak_snap2 = snapshot(rb_dir)
    run_expect_fail(
        [sys.executable, str(ATLAS), "--atlas", str(cur_atlas), "--rollback"],
        "kesik PNG .bak",
    )
    if snapshot(rb_dir) != bad_bak_snap2:
        raise AssertionError("Kesik PNG .bak rollback hedefi değiştirdi")


def main() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        check_merger(root)
        check_atlas(root)
    print("MERGE_ATLAS_CTEST_OK merger=conflicts+hierarchy+corrupt atlas=png+bak+rollback")


if __name__ == "__main__":
    main()
