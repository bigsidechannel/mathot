"""D7.23–D7.33 · CRC doğru olsa da bozuk piksel akışını ve paleti reddet."""
import ast
from pathlib import Path
import hashlib
import runpy
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "scripts"
TOOLS = ROOT / "tools"
sys.path.insert(0, str(SCRIPTS))
from studio_png import inflate_pixels, read_png, read_rgb8, read_rgb8_rows, read_rgb_rows


def chunk(kind, payload):
    return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))


def image(stream):
    header = struct.pack(">IIBBBBB", 1, 1, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", stream[:3]) + chunk(b"IDAT", stream[3:]) + chunk(b"IEND", b""))


def build_png(
    width, height, depth, color, raw_rows, *,
    interlace=0, extra_before=b"", plte=None, extra_after_plte=b"", extra_after_idat=b"",
):
    header = struct.pack(">IIBBBBB", width, height, depth, color, 0, 0, interlace)
    parts = [b"\x89PNG\r\n\x1a\n", chunk(b"IHDR", header), extra_before]
    if plte is not None:
        parts.append(chunk(b"PLTE", plte))
    parts.append(extra_after_plte)
    parts.append(chunk(b"IDAT", zlib.compress(raw_rows)))
    parts.append(extra_after_idat)
    parts.append(chunk(b"IEND", b""))
    return b"".join(parts)


class PixelStream(unittest.TestCase):
    def test_readers(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.png"
            good = zlib.compress(bytes(5))
            ui_checks = runpy.run_path(str(SCRIPTS / "studio_ui_check.py"))["checks"]
            for tool in ("teslim", "iki-sahne", "kurallar", "anim", "sprite-anim", "atlas-anim",
                         "ayirici", "eslik", "atlas", "kare-olcum", "guncelleme",
                         "zorder-hizala", "paketle-editor", "paket", "varlik-denetimi",
                         "atlas-aktar", "kalite-kontrol", "editor_art", "ui_check"):
                if tool == "ui_check":
                    readers = [ui_checks._read_png_validated]
                elif tool == "atlas-aktar":
                    module = runpy.run_path(str(SCRIPTS / "atlas-aktar.py"))
                    readers = [module["png_size"]]
                elif tool == "kalite-kontrol":
                    module = runpy.run_path(str(SCRIPTS / "kalite-kontrol.py"))
                    readers = [module["_validate_png_bytes"]]
                elif tool == "editor_art":
                    module = runpy.run_path(str(TOOLS / "editor_art.py"))
                    readers = [module["_validate_png_file"]]
                else:
                    module = runpy.run_path(str(SCRIPTS / f"studyo-{tool}.py"))
                    readers = [module.get("_validate_png_fixture") or module.get("_read_png_validated")
                               or module.get("_validate_png_file") or module["_decode_png_rgb8"]]
                    if tool == "teslim":
                        readers.append(module["read_png_rgba"])
                for reader in readers:
                    if reader.__name__ == "read_png_rgba" or tool in ("kare-olcum", "zorder-hizala", "atlas-aktar"):
                        args = (path,)
                    elif tool in ("guncelleme", "editor_art"):
                        args = (path, 1, 1)
                    else:
                        args = (path, tool)
                    path.write_bytes(image(good))
                    reader(*args)
                    if tool in ("kare-olcum", "zorder-hizala"):
                        reader(path, 1, 1)
                        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                            reader(path, 2, 1)
                    elif tool == "kalite-kontrol":
                        reader(path, "kalite-kontrol", expected_size=(1, 1))
                        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                            reader(path, "kalite-kontrol", expected_size=(2, 1))
                        path.write_bytes(build_png(1, 1, 8, 3, bytes(2), plte=bytes(3)))
                        with self.assertRaisesRegex(ValueError, "PNG"):
                            reader(path, "kalite-kontrol")
                        path.write_bytes(image(good))
                    elif tool == "editor_art":
                        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                            reader(path, 2, 1)
                        path.write_bytes(build_png(1, 1, 8, 3, bytes(2), plte=bytes(3)))
                        with self.assertRaisesRegex(ValueError, "PNG"):
                            reader(path, 1, 1)
                        path.write_bytes(image(good))
                    elif tool == "guncelleme":
                        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                            reader(path, 2, 1)
                        path.write_bytes(build_png(1, 1, 8, 2, bytes(4)))
                        with self.assertRaisesRegex(ValueError, "PNG"):
                            reader(path, 1, 1)
                        path.write_bytes(image(good))
                    # İki bitişik IDAT tek akıştır. Özel parçalar öncesinde
                    # veya sonrasında yer alabilir, aralarında bulunamaz.
                    png = image(good)
                    header, first, last = png[:33], png[33:48], png[48:]
                    text = chunk(b"tEXt", b"key\0value")
                    empty = chunk(b"IDAT", b"")
                    palette = chunk(b"PLTE", bytes(3))
                    path.write_bytes(header + text + first + empty + last[:-12] + text + last[-12:])
                    reader(*args)
                    invalid = {
                        "second_header": header + png[8:],
                        "split": header + first + text + last,
                        "empty_split": header + empty + text + first + last,
                        "late_palette": png[:-12] + palette + png[-12:],
                        "second_palette": header + palette * 2 + first + last,
                        "unknown_critical": header + chunk(b"TEST", b"") + first + last,
                        "trailing": png + png[-12:],
                    }
                    for case, data in invalid.items():
                        with self.subTest(tool=tool, reader=reader.__name__, case=case):
                            path.write_bytes(data)
                            with self.assertRaisesRegex(ValueError, "PNG"):
                                reader(*args)
                    for index, stream in enumerate((good + good, good + b"x", good[:-1],
                                                    zlib.compress(bytes(4)), zlib.compress(bytes(6)),
                                                    zlib.compress(b"\x05" + bytes(4)))):
                        with self.subTest(tool=tool, reader=reader.__name__, case=index):
                            path.write_bytes(image(stream))
                            with self.assertRaisesRegex(ValueError, "PNG"):
                                reader(*args)

    def test_rgb_key(self):
        # Sub filtresi sonrası komşu renk opak, tam eşleşen kırmızı saydam.
        key = chunk(b"tRNS", struct.pack(">HHH", 255, 0, 0))
        raw = bytes((1, 254, 0, 0, 1, 0, 0))
        expected = bytes((254, 0, 0, 255, 255, 0, 0, 0))
        tools = {name: runpy.run_path(str(SCRIPTS / f"studyo-{name}.py"))
                 for name in ("teslim", "kurallar", "anim", "sprite-anim", "atlas-anim", "ayirici", "atlas")}
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "key.png"
            for is_rgb, png in ((True, build_png(2, 1, 8, 2, raw, extra_before=key)),
                                (False, build_png(2, 1, 8, 6, bytes([0]) + expected))):
                path.write_bytes(png)
                self.assertEqual(tools["teslim"]["read_png_rgba"](path), (2, 1, expected))
                for name in ("kurallar", "anim", "ayirici"):
                    digest = tools[name]["_read_png_validated"](path, "key")[3]
                    self.assertEqual(digest, hashlib.sha256(expected).hexdigest())
                if is_rgb:
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        tools["atlas"]["_read_png_validated"](path, "key")
                else:
                    self.assertEqual(tools["atlas"]["_read_png_validated"](path, "key")[3], expected)
                for name in ("sprite-anim", "atlas-anim"):
                    center = tools[name]["_read_png_validated"](path, "key")[2]
                    self.assertEqual(center, (255, 0, 0, 0))
                    with self.assertRaises(RuntimeError):
                        tools[name]["_assert_center_color_rgba"](center, "red", "key", path)
        with self.assertRaisesRegex(ValueError, "PNG"):
            read_png(build_png(2, 1, 8, 2, raw, extra_before=key, plte=bytes(3)), "order")

        bad_key = chunk(b"tRNS", struct.pack(">HHH", 256, 0, 0))
        with self.assertRaisesRegex(ValueError, "tRNS"):
            read_png(build_png(2, 1, 8, 2, raw, extra_before=bad_key), "range")

    def test_filter_parity(self):
        # Aynı iki RGB satırının beş bağımsız filtre gösterimi.
        first = bytes((10, 20, 30, 40, 50, 60))
        second = bytes((20, 30, 40, 60, 70, 80))
        variants = (second, bytes((20, 30, 40, 40, 40, 40)), bytes((10, 10, 10, 20, 20, 20)),
                    bytes((15, 20, 25, 30, 30, 30)), bytes((10, 10, 10, 20, 20, 20)))
        header = chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 2, 8, 2, 0, 0, 0))
        readers = {name: runpy.run_path(str(SCRIPTS / f"studyo-{name}.py"))
                   for name in ("teslim", "kurallar", "anim", "sprite-anim", "atlas-anim",
                                "ayirici", "eslik", "atlas")}
        rgba_first = bytes((10, 20, 30, 255, 40, 50, 60, 255))
        rgba_second = bytes((20, 30, 40, 255, 60, 70, 80, 255))
        rgba_variants = (
            rgba_second,
            bytes((20, 30, 40, 255, 40, 40, 40, 0)),
            bytes((10, 10, 10, 0, 20, 20, 20, 0)),
            bytes((15, 20, 25, 128, 30, 30, 30, 0)),
            bytes((10, 10, 10, 0, 20, 20, 20, 0)),
        )
        rgba_header = chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 2, 8, 6, 0, 0, 0))
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "filters.png"
            for mode, row in enumerate(variants):
                with self.subTest(mode=mode):
                    stream = zlib.compress(bytes([0]) + first + bytes([mode]) + row)
                    path.write_bytes(b"\x89PNG\r\n\x1a\n" + header + chunk(b"IDAT", stream) + chunk(b"IEND", b""))
                    rgba = bytes((10, 20, 30, 255, 40, 50, 60, 255, 20, 30, 40, 255, 60, 70, 80, 255))
                    self.assertEqual(readers["teslim"]["read_png_rgba"](path), (2, 2, rgba))
                    for name in ("kurallar", "anim", "ayirici"):
                        digest = readers[name]["_read_png_validated"](path, "test")[3]
                        self.assertEqual(digest, hashlib.sha256(first + second).hexdigest())
                    self.assertEqual(readers["eslik"]["_decode_png_rgb8"](path, "test")[3], first + second)
                    for name in ("sprite-anim", "atlas-anim"):
                        center = readers[name]["_read_png_validated"](path, "test")[2]
                        self.assertEqual(center, (60, 70, 80, 255))
            for mode, row in enumerate(rgba_variants):
                with self.subTest(atlas_rgba_mode=mode):
                    stream = zlib.compress(bytes([0]) + rgba_first + bytes([mode]) + row)
                    path.write_bytes(b"\x89PNG\r\n\x1a\n" + rgba_header + chunk(b"IDAT", stream) + chunk(b"IEND", b""))
                    _, _, _, pixels, px_sha = readers["atlas"]["_read_png_validated"](path, "test")
                    self.assertEqual(pixels, rgba_first + rgba_second)
                    self.assertEqual(px_sha, hashlib.sha256(rgba_first + rgba_second).hexdigest())

    def test_indexed_palette_bounds(self):
        teslim = runpy.run_path(str(SCRIPTS / "studyo-teslim.py"))["_validate_png_fixture"]
        iki_sahne = runpy.run_path(str(SCRIPTS / "studyo-iki-sahne.py"))["_validate_png_fixture"]
        paketle_editor = runpy.run_path(str(SCRIPTS / "studyo-paketle-editor.py"))["_validate_png_fixture"]
        paket = runpy.run_path(str(SCRIPTS / "studyo-paket.py"))["_validate_png_fixture"]
        varlik = runpy.run_path(str(SCRIPTS / "studyo-varlik-denetimi.py"))["_validate_png_fixture"]
        atlas_aktar = runpy.run_path(str(SCRIPTS / "atlas-aktar.py"))["png_size"]
        kurallar = runpy.run_path(str(SCRIPTS / "studyo-kurallar.py"))["_read_png_validated"]
        ayirici = runpy.run_path(str(SCRIPTS / "studyo-ayirici.py"))["_read_png_validated"]
        eslik = runpy.run_path(str(SCRIPTS / "studyo-eslik.py"))["_decode_png_rgb8"]
        ui_check = runpy.run_path(str(SCRIPTS / "studio_ui_check.py"))["checks"]._read_png_validated

        # 3x3 Adam7 düzeni:
        # pass 0 (0,0,8,8): 1x1 -> stride 2
        # pass 2 (0,4,4,8): boş
        # pass 3 (2,0,4,4): 1x1 -> stride 2
        # pass 4 (0,2,2,4): 2x1 -> stride 2
        # pass 5 (1,0,2,2): 1x2 -> stride 2 each
        # pass 6 (0,1,1,2): 3x1 -> stride 2
        adam7_valid = (
            b"\x00\x3f"      # pass 0: pixel=0, padding=111111
            + b"\x00\x7f"    # pass 3: pixel=1, padding=111111
            + b"\x00\x1f"    # pass 4: pixels=0,1, padding=1111
            + b"\x00\x3f"    # pass 5 row 0: pixel=0, padding=111111
            + b"\x00\x7f"    # pass 5 row 1: pixel=1, padding=111111
            + b"\x00\x13"    # pass 6: pixels=0,1,0, padding=11
        )
        adam7_oob_pass6 = adam7_valid[:-1] + b"\x18"  # pass 6: pixels=0,1,2 (oob)

        valid_non_interlaced = {
            "idx_d1_pad_1entry": build_png(3, 2, 1, 3, b"\x00\x1f\x00\x1f", plte=bytes(3)),
            "idx_d1_mixed_2entry": build_png(3, 1, 1, 3, b"\x00\xa0", plte=bytes(6)),
            "idx_d2_pad_3entry": build_png(5, 1, 2, 3, b"\x00\x1a\xbf", plte=bytes(9)),
            "idx_d4_pad_3entry": build_png(3, 1, 4, 3, b"\x00\x12\x2f", plte=bytes(9)),
            "idx_d4_full_16entry": build_png(4, 1, 4, 3, b"\x00\x0f\x1e", plte=bytes(16 * 3)),
            "idx_d8_sub_2entry": build_png(2, 1, 8, 3, b"\x01\x01\xff", plte=bytes(6)),
            "idx_d8_full_256entry": build_png(2, 1, 8, 3, b"\x00\x00\xff", plte=bytes(256 * 3)),
            "idx_trns_1": build_png(
                2, 1, 8, 3, b"\x00\x00\x01", plte=bytes(6),
                extra_after_plte=chunk(b"tRNS", b"\x00"),
            ),
            "idx_trns_full": build_png(
                2, 1, 8, 3, b"\x00\x00\x01", plte=bytes(6),
                extra_after_plte=chunk(b"tRNS", b"\x00\x80"),
            ),
            "gray_d1": build_png(3, 1, 1, 0, b"\x00\xa0"),
            "gray_d2": build_png(5, 1, 2, 0, b"\x00\x1b\xc0"),
            "gray_d4": build_png(3, 1, 4, 0, b"\x00\x12\xf0"),
        }
        adam7_png = build_png(3, 3, 2, 3, adam7_valid, interlace=1, plte=bytes(6))

        invalid_cases = {
            "missing_plte_d1": build_png(1, 1, 1, 3, b"\x00\x00"),
            "missing_plte_d2": build_png(1, 1, 2, 3, b"\x00\x00"),
            "missing_plte_d4": build_png(1, 1, 4, 3, b"\x00\x00"),
            "missing_plte_d8": build_png(1, 1, 8, 3, b"\x00\x00"),
            "empty_plte": build_png(1, 1, 8, 3, b"\x00\x00", plte=b""),
            "bad_plte_len": build_png(1, 1, 8, 3, b"\x00\x00", plte=bytes(4)),
            "oversized_plte_257": build_png(1, 1, 8, 3, b"\x00\x00", plte=bytes(257 * 3)),
            "plte_gt_d1": build_png(1, 1, 1, 3, b"\x00\x00", plte=bytes(3 * 3)),
            "plte_gt_d2": build_png(1, 1, 2, 3, b"\x00\x00", plte=bytes(5 * 3)),
            "plte_gt_d4": build_png(1, 1, 4, 3, b"\x00\x00", plte=bytes(17 * 3)),
            "plte_on_gray": build_png(1, 1, 8, 0, b"\x00\x00", plte=bytes(3)),
            "plte_on_gray_alpha": build_png(1, 1, 8, 4, b"\x00\x00\x00", plte=bytes(3)),
            "indexed_depth_16": build_png(1, 1, 16, 3, b"\x00\x00\x00", plte=bytes(3)),
            "oob_d1": build_png(3, 1, 1, 3, b"\x00\x20", plte=bytes(3)),
            "oob_d2_full": build_png(4, 1, 2, 3, b"\x00\x18", plte=bytes(6)),
            "oob_d2_tail": build_png(5, 1, 2, 3, b"\x00\x1a\xc0", plte=bytes(9)),
            "oob_d4_full": build_png(3, 1, 4, 3, b"\x00\x13\x00", plte=bytes(9)),
            "oob_d4_tail": build_png(3, 1, 4, 3, b"\x00\x12\x30", plte=bytes(9)),
            "oob_d8_raw": build_png(2, 1, 8, 3, b"\x00\x00\x02", plte=bytes(6)),
            "oob_d8_sub_filter": build_png(2, 1, 8, 3, b"\x01\x01\x01", plte=bytes(6)),
            "oob_adam7_pass6": build_png(3, 3, 2, 3, adam7_oob_pass6, interlace=1, plte=bytes(6)),
            "trns_before_plte": build_png(
                1, 1, 8, 3, b"\x00\x00", plte=bytes(6),
                extra_before=chunk(b"tRNS", b"\x00"),
            ),
            "trns_gt_plte": build_png(
                1, 1, 8, 3, b"\x00\x00", plte=bytes(6),
                extra_after_plte=chunk(b"tRNS", b"\x00\x01\x02"),
            ),
            "trns_duplicate": build_png(
                1, 1, 8, 3, b"\x00\x00", plte=bytes(6),
                extra_after_plte=chunk(b"tRNS", b"\x00") * 2,
            ),
            "trns_after_idat": build_png(
                1, 1, 8, 3, b"\x00\x00", plte=bytes(6),
                extra_after_idat=chunk(b"tRNS", b"\x00"),
            ),
            "trns_on_rgba": build_png(
                1, 1, 8, 6, b"\x00\x00\x00\x00\x00",
                extra_before=chunk(b"tRNS", b"\x00"),
            ),
        }

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "indexed.png"
            for case, data in valid_non_interlaced.items():
                with self.subTest(valid=case):
                    read_png(data, case, rgb8=False, allow_interlace=True)
                    path.write_bytes(data)
                    teslim(path, case)
                    iki_sahne(path, case)
                    paketle_editor(path, case)
                    paket(path, case)
                    varlik(path, case)
                    atlas_aktar(path)
                    kurallar(path, case, require_rgb_8bit=False)
                    ayirici(path, case, require_rgb_8bit=False)
                    eslik(path, case)
                    ui_check(path, case, require_rgb_8bit=False)

            with self.subTest(valid="adam7_indexed"):
                read_png(adam7_png, "adam7", rgb8=False, allow_interlace=True)
                path.write_bytes(adam7_png)
                teslim(path, "adam7")
                iki_sahne(path, "adam7")
                paketle_editor(path, "adam7")
                paket(path, "adam7")
                varlik(path, "adam7")
                atlas_aktar(path)
                for reader in (kurallar, ayirici, ui_check):
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        reader(path, "adam7", require_rgb_8bit=False)
                with self.assertRaisesRegex(ValueError, "PNG"):
                    eslik(path, "adam7")

            repo_indexed = ROOT / "docs/editor-before.png"
            if repo_indexed.is_file():
                with self.subTest(valid="repo_editor_before"):
                    read_png(repo_indexed.read_bytes(), repo_indexed, rgb8=False, allow_interlace=True)

            for case, data in invalid_cases.items():
                with self.subTest(invalid=case):
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        read_png(data, case, rgb8=False, allow_interlace=True)
                    path.write_bytes(data)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        teslim(path, case)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        iki_sahne(path, case)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        paketle_editor(path, case)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        paket(path, case)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        varlik(path, case)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        atlas_aktar(path)
                    for reader in (kurallar, ayirici, ui_check):
                        with self.assertRaisesRegex(ValueError, "PNG"):
                            reader(path, case, require_rgb_8bit=False)
                    with self.assertRaisesRegex(ValueError, "PNG"):
                        eslik(path, case)

    def test_read_png_expected_size(self):
        png = build_png(2, 1, 8, 2, bytes(7))
        self.assertEqual(read_png(png, "ok", expected_size=(2, 1))[:3], (2, 1, 24))
        huge = (
            b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", 8192, 8192, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", b"x")
            + chunk(b"IEND", b"")
        )
        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
            read_png(huge, "mismatch", expected_size=(1360, 824))
        with patch("studio_png.MAX_FILTERED_BYTES", 4):
            with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                read_png(png, "mismatch_before_inflate", expected_size=(1, 1))
        for bad_size in ((0, 1), (True, 1), (1,)):
            with self.subTest(bad_size=bad_size):
                with self.assertRaisesRegex(ValueError, "boyutu"):
                    read_png(png, "bad_size", expected_size=bad_size)

    def test_read_png_max_dim(self):
        png = build_png(2, 1, 8, 2, bytes(7))
        self.assertEqual(read_png(png, "ok", max_dim=2)[:3], (2, 1, 24))
        oversized = (
            b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", 16385, 1, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", b"x")
            + chunk(b"IEND", b"")
        )
        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
            read_png(oversized, "oversized", max_dim=16384)
        with patch("studio_png.MAX_FILTERED_BYTES", 4):
            with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                read_png(png, "over_before_inflate", max_dim=1)
        for bad_max in (0, -1, True, "16"):
            with self.subTest(bad_max=bad_max):
                with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                    read_png(png, "bad_max", max_dim=bad_max)
        atlas_validate = runpy.run_path(str(SCRIPTS / "atlas-aktar.py"))["_validate_png_bytes"]
        with self.assertRaisesRegex(ValueError, "PNG boyutu"):
            atlas_validate(oversized, "atlas_oversized")

    def test_no_unbounded_zlib_decompress_in_scripts(self):
        found = []
        for directory in (SCRIPTS, TOOLS):
            for py_file in sorted(directory.glob("*.py")):
                tree = ast.parse(py_file.read_text(encoding="utf-8"), filename=str(py_file))
                for node in ast.walk(tree):
                    if (isinstance(node, ast.Call)
                            and isinstance(node.func, ast.Attribute)
                            and node.func.attr == "decompress"
                            and isinstance(node.func.value, ast.Name)
                            and node.func.value.id == "zlib"):
                        found.append(f"{py_file.relative_to(ROOT).as_posix()}:{node.lineno}")
        self.assertEqual(found, [])

    def test_read_rgb8_formats(self):
        eslik = runpy.run_path(str(SCRIPTS / "studyo-eslik.py"))["_decode_png_rgb8"]
        plte4 = bytes((10, 20, 30, 200, 100, 50, 1, 2, 3, 250, 240, 230))
        cases = {
            "rgb8": (
                build_png(2, 1, 8, 2, bytes((0, 12, 34, 56, 78, 90, 123))),
                2, 1, bytes((12, 34, 56, 78, 90, 123)),
            ),
            "rgba8": (
                build_png(2, 1, 8, 6, bytes((0, 12, 34, 56, 0, 78, 90, 123, 128))),
                2, 1, bytes((12, 34, 56, 78, 90, 123)),
            ),
            "idx_d1_pad": (
                build_png(3, 1, 1, 3, bytes((0, 0b10111111)), plte=plte4[:6]),
                3, 1, bytes((200, 100, 50, 10, 20, 30, 200, 100, 50)),
            ),
            "idx_d2_pad": (
                build_png(3, 1, 2, 3, bytes((0, 0b00_11_01_11)), plte=plte4),
                3, 1, bytes((10, 20, 30, 250, 240, 230, 200, 100, 50)),
            ),
            "idx_d4_pad": (
                build_png(3, 1, 4, 3, bytes((0, 0x13, 0x2f)), plte=plte4),
                3, 1, bytes((200, 100, 50, 250, 240, 230, 1, 2, 3)),
            ),
            "idx_d8_sub": (
                build_png(2, 1, 8, 3, bytes((1, 1, 2)), plte=plte4),
                2, 1, bytes((200, 100, 50, 250, 240, 230)),
            ),
            "gray_d1": (
                build_png(2, 1, 1, 0, bytes((0, 0b10111111))),
                2, 1, bytes((255, 255, 255, 0, 0, 0)),
            ),
            "gray_d2": (
                build_png(4, 1, 2, 0, bytes((0, 0b00_01_10_11))),
                4, 1, bytes((0, 0, 0, 85, 85, 85, 170, 170, 170, 255, 255, 255)),
            ),
            "gray_d4": (
                build_png(2, 1, 4, 0, bytes((0, 0x0f))),
                2, 1, bytes((0, 0, 0, 255, 255, 255)),
            ),
            "gray_d8": (
                build_png(2, 1, 8, 0, bytes((0, 0, 128))),
                2, 1, bytes((0, 0, 0, 128, 128, 128)),
            ),
            "gray_d16": (
                build_png(2, 1, 16, 0, b"\x00" + struct.pack(">HH", 0, 65535)),
                2, 1, bytes((0, 0, 0, 255, 255, 255)),
            ),
            "gray_alpha_d8": (
                build_png(2, 1, 8, 4, bytes((0, 42, 0, 200, 255))),
                2, 1, bytes((42, 42, 42, 200, 200, 200)),
            ),
            "gray_alpha_d16": (
                build_png(1, 1, 16, 4, b"\x00" + struct.pack(">HH", 32896, 1000)),
                1, 1, bytes((128, 128, 128)),
            ),
            "rgb16": (
                build_png(1, 1, 16, 2, b"\x00" + struct.pack(">HHH", 0, 32896, 65535)),
                1, 1, bytes((0, 128, 255)),
            ),
            "rgba16": (
                build_png(1, 1, 16, 6, b"\x00" + struct.pack(">HHHH", 65535, 32896, 0, 5000)),
                1, 1, bytes((255, 128, 0)),
            ),
        }
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "fmt.png"
            for name, (png, ew, eh, expected) in cases.items():
                with self.subTest(fmt=name):
                    self.assertEqual(read_rgb8(png, name), (ew, eh, expected))
                    path.write_bytes(png)
                    w, h, raw_bytes, rgb = eslik(path, name)
                    self.assertEqual((w, h, raw_bytes, rgb), (ew, eh, png, expected))

    def test_read_rgb8_region(self):
        def filter_row(mode, row, prev, bpp):
            out = bytearray(len(row))
            for i, val in enumerate(row):
                left = row[i - bpp] if i >= bpp else 0
                up = prev[i]
                ul = prev[i - bpp] if i >= bpp else 0
                if mode == 0:
                    pred = 0
                elif mode == 1:
                    pred = left
                elif mode == 2:
                    pred = up
                elif mode == 3:
                    pred = (left + up) >> 1
                else:
                    p = left + up - ul
                    pa, pb, pc = abs(p - left), abs(p - up), abs(p - ul)
                    pred = left if (pa <= pb and pa <= pc) else (up if pb <= pc else ul)
                out[i] = (val - pred) & 0xFF
            return bytes((mode,)) + bytes(out)

        def encode_filtered_rows(rows, bpp, mode):
            prev = bytes(len(rows[0]))
            buf = bytearray()
            for row in rows:
                buf.extend(filter_row(mode, row, prev, bpp))
                prev = row
            return bytes(buf)

        def slice_full(rgb, full_w, rx, ry, rw, rh):
            out = bytearray()
            for y in range(ry, ry + rh):
                s = (y * full_w + rx) * 3
                out.extend(rgb[s : s + rw * 3])
            return bytes(out)

        w, h = 6, 4
        plte4 = bytes((10, 20, 30, 200, 100, 50, 1, 2, 3, 250, 240, 230))
        rgb_rows_src = [bytes(((x * 37 + y * 53) & 255 for x in range(w * 3))) for y in range(h)]
        rgba_rows_src = [bytes(((x * 29 + y * 41) & 255 for x in range(w * 4))) for y in range(h)]
        idx8_rows_src = [bytes(((x + y) % 4 for x in range(w))) for y in range(h)]
        cases = {}
        for mode in range(5):
            cases[f"rgb8_f{mode}"] = build_png(w, h, 8, 2, encode_filtered_rows(rgb_rows_src, 3, mode))
            cases[f"rgba8_f{mode}"] = build_png(w, h, 8, 6, encode_filtered_rows(rgba_rows_src, 4, mode))
        cases.update({
            "idx_d1": build_png(w, h, 1, 3, b"".join(bytes((0, 0b10110111)) for _ in range(h)), plte=plte4[:6]),
            "idx_d2": build_png(w, h, 2, 3, b"".join(bytes((0, 0b00_11_01_10, 0b01_11_11_11)) for _ in range(h)), plte=plte4),
            "idx_d4": build_png(w, h, 4, 3, b"".join(bytes((0, 0x13, 0x20, 0x31)) for _ in range(h)), plte=plte4),
            "idx_d8": build_png(w, h, 8, 3, encode_filtered_rows(idx8_rows_src, 1, 1), plte=plte4),
            "gray_d1": build_png(w, h, 1, 0, b"".join(bytes((0, 0b10101011 if y % 2 else 0b01010111)) for y in range(h))),
            "gray_d2": build_png(w, h, 2, 0, b"".join(bytes((0, 0b00_01_10_11, 0b10_01_11_11)) for _ in range(h))),
            "gray_d4": build_png(w, h, 4, 0, b"".join(bytes((0, 0x0f, 0x38, 0x5c)) for _ in range(h))),
            "gray_d8": build_png(w, h, 8, 0, b"".join(bytes((0, *(x * 31 + y * 17 & 255 for x in range(w)))) for y in range(h))),
            "gray_d16": build_png(w, h, 16, 0, b"".join(b"\x00" + b"".join(struct.pack(">H", ((x * 9001 + y * 12345) & 65535)) for x in range(w)) for y in range(h))),
            "ga_d8": build_png(w, h, 8, 4, b"".join(bytes((0, *((x * 23 + y * 19) & 255 for x in range(w * 2)))) for y in range(h))),
            "ga_d16": build_png(w, h, 16, 4, b"".join(b"\x00" + b"".join(struct.pack(">HH", ((x * 7001 + y * 5003) & 65535), 1000) for x in range(w)) for y in range(h))),
            "rgb16": build_png(w, h, 16, 2, b"".join(b"\x00" + b"".join(struct.pack(">HHH", (x * 4000) & 65535, (y * 15000) & 65535, ((x + y) * 6000) & 65535) for x in range(w)) for y in range(h))),
            "rgba16": build_png(w, h, 16, 6, b"".join(b"\x00" + b"".join(struct.pack(">HHHH", (x * 5000) & 65535, (y * 12000) & 65535, ((x + y) * 3000) & 65535, 32768) for x in range(w)) for y in range(h))),
        })
        for name, png in cases.items():
            full_w, full_h, full_rgb = read_rgb8(png, name)
            self.assertEqual((full_w, full_h), (w, h))
            for region in ((1, 1, 4, 2), (3, 1, 3, 2)):
                rx, ry, rw, rh = region
                expected = slice_full(full_rgb, full_w, rx, ry, rw, rh)
                with self.subTest(fmt=name, region=region):
                    self.assertEqual(read_rgb8(png, name, region=region), (rw, rh, expected))
                    rrw, rrh, rows = read_rgb8_rows(png, name, region=region)
                    self.assertEqual((rrw, rrh, b"".join(rows)), (rw, rh, expected))

        # 10x2 1-bit gri: tam RGB8 çıktısı 60 B (>24), filtreli veri 6 B (<=24).
        wide_gray = build_png(10, 2, 1, 0, bytes((0, 0xFF, 0xFF, 0, 0b10101010, 0b11000000)))
        with patch("studio_png.MAX_FILTERED_BYTES", 24):
            with self.assertRaisesRegex(ValueError, "PNG dönüşüm"):
                read_rgb8(wide_gray, "full")
            _, _, crop_ok = read_rgb8(wide_gray, "fit", region=(1, 1, 8, 1))
            expected_bits = [0, 1, 0, 1, 0, 1, 0, 1]
            self.assertEqual(crop_ok, bytes(v * 255 for v in expected_bits for _ in range(3)))
            with self.assertRaisesRegex(ValueError, "PNG dönüşüm"):
                read_rgb8(wide_gray, "over", region=(0, 1, 9, 1))
            with self.assertRaisesRegex(ValueError, "PNG boyutu"):
                read_rgb8_rows(wide_gray, "mismatch", expected_size=(8, 2))

        for bad_region in ((-1, 0, 2, 1), (0, 0, 0, 1), (True, 0, 2, 1), (4, 0, 3, 1), (0, 3, 2, 2), (0, 0, 2)):
            with self.subTest(bad_region=bad_region):
                with self.assertRaisesRegex(ValueError, "PNG kırpma"):
                    read_rgb8_rows(cases["rgb8_f0"], "bad_region", region=bad_region)

        # Kırpma alanı dışındaki bozuk veri de reddedilmeli.
        oob_pal = build_png(4, 4, 8, 3, b"".join(bytes((0, 0, 0, 0, 1 if y == 3 else 0)) for y in range(4)), plte=bytes(3))
        bad_flt = build_png(4, 4, 8, 2, b"".join(bytes((5 if y == 3 else 0,)) + bytes(12) for y in range(4)))
        good_stream = zlib.compress(b"".join(bytes((0,)) + bytes(12) for _ in range(4)))
        extra_zlib = (
            b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", 4, 4, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", good_stream + b"x")
            + chunk(b"IEND", b"")
        )
        for label, bad_png in (("oob_pal", oob_pal), ("bad_flt", bad_flt), ("extra_zlib", extra_zlib)):
            with self.subTest(outside_corrupt=label):
                with self.assertRaisesRegex(ValueError, "PNG"):
                    rw, rh, rows = read_rgb8_rows(bad_png, label, region=(0, 0, 4, 2))
                    list(rows)

    def test_output_limit(self):
        # Her örnek küçük kalır. Sınırın kendisi ve bir bayt üzeri sınanır.
        gray = build_png(8, 1, 1, 0, bytes((0, 85)))
        indexed = build_png(8, 1, 1, 3, bytes((0, 85)), plte=bytes(6))
        for png in (gray, indexed):
            with patch("studio_png.MAX_FILTERED_BYTES", 24):
                self.assertEqual(len(read_rgb8(png, "exact")[2]), 24)
            with patch("studio_png.MAX_FILTERED_BYTES", 23):
                read_png(png, "raw", rgb8=False)
                with self.assertRaisesRegex(ValueError, "PNG dönüşüm"):
                    read_rgb8(png, "rgb")
        rgb = build_png(2, 1, 8, 2, bytes(7))
        keyed = build_png(2, 1, 8, 2, bytes(7), extra_before=chunk(b"tRNS", bytes(6)))
        with patch("studio_png.MAX_FILTERED_BYTES", 7):
            self.assertEqual(list(read_rgb_rows(rgb, "rgb")[2]), [bytes(6)])
            for png, force in ((rgb, True), (keyed, False)):
                with self.assertRaisesRegex(ValueError, "PNG dönüşüm"):
                    read_rgb_rows(png, "rgba", force_rgba=force)
        with patch("studio_png.MAX_FILTERED_BYTES", 8):
            self.assertEqual(list(read_rgb_rows(keyed, "key")[2]), [bytes(8)])

    def test_layout(self):
        # 3×3 Adam7, 1 bit gri. Dolu geçişlerde 1, 1, 1, 2, 1 satır.
        raw = bytes(12)
        self.assertEqual(inflate_pixels(zlib.compress(raw), 3, 3, 1, 0, 1, "adam7"), raw)
        with self.assertRaisesRegex(ValueError, "PNG"):
            inflate_pixels(zlib.compress(bytes(5)), 1, 1, 4, 6, 0, "depth")
        with self.assertRaisesRegex(ValueError, "sınır"):
            inflate_pixels(b"", 2**31-1, 2**31-1, 8, 6, 0, "size")
        for label, kwargs in (
            ("pal_zero", dict(width=1, height=1, depth=1, color=3, interlace=0, palette_entries=0)),
            ("pal_bool", dict(width=1, height=1, depth=1, color=3, interlace=0, palette_entries=True)),
            ("pal_over", dict(width=1, height=1, depth=1, color=3, interlace=0, palette_entries=3)),
            ("pal_rgba", dict(width=1, height=1, depth=8, color=6, interlace=0, palette_entries=1)),
        ):
            with self.subTest(label=label):
                with self.assertRaisesRegex(ValueError, "PNG"):
                    inflate_pixels(zlib.compress(bytes(5)), path=label, **kwargs)

    def test_test_verisi_uses_studio_png(self):
        script = (SCRIPTS / "test-verisi.sh").read_text(encoding="utf-8")
        self.assertIn("from studio_png import read_png", script)
        self.assertIn("expected_size=(16, 12)", script)
        self.assertNotIn(r"\x89PNG", script)
        self.assertNotIn("zlib.decompress", script)
        for name in ("red.png", "green.png"):
            fixture = ROOT / "tests" / "fixtures" / "images" / name
            with self.subTest(fixture=name):
                w, h, bits, _ = read_png(fixture.read_bytes(), fixture, expected_size=(16, 12))
                self.assertEqual((w, h, bits), (16, 12, 24))


if __name__ == "__main__":
    unittest.main()
