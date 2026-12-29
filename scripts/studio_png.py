"""Stüdyo araçları için PNG satır boyutu ve tek zlib akışı denetimi."""
import struct
import zlib

# 8K RGBA8 görüntüye ve filtre baytlarına yer bırak.
MAX_FILTERED_BYTES = 160 * 1024 * 1024
FORMATS = {
    0: (1, (1, 2, 4, 8, 16)), 2: (3, (8, 16)), 3: (1, (1, 2, 4, 8)),
    4: (2, (8, 16)), 6: (4, (8, 16)),
}
ADAM7 = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4),
         (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))


def _pixel_layout(width, height, bits, interlace):
    layout = []
    for x, y, dx, dy in ADAM7 if interlace else ((0, 0, 1, 1),):
        if x < width and y < height:
            columns = (width - x + dx - 1) // dx
            rows = (height - y + dy - 1) // dy
            layout.append((columns, rows, 1 + (columns * bits + 7) // 8))
    return layout


def _check_palette_indices(raw, layout, depth, palette_entries, path):
    if palette_entries >= (1 << depth):
        return
    view = memoryview(raw)
    offset = 0
    if depth == 8:
        for columns, rows, stride in layout:
            end = offset + rows * stride
            for row in pixel_rows(columns, rows, depth, view[offset:end]):
                if max(row) >= palette_entries:
                    raise ValueError(f"PNG palet indeksi sınır dışında: {path}")
            offset = end
        return
    mask = (1 << depth) - 1
    per_byte = 8 // depth
    shifts = tuple(range(8 - depth, -1, -depth))
    bad_full = frozenset(
        byte for byte in range(256)
        if any(((byte >> shift) & mask) >= palette_entries for shift in shifts)
    )
    for columns, rows, stride in layout:
        end = offset + rows * stride
        full_bytes, rem = divmod(columns, per_byte)
        rem_shifts = shifts[:rem]
        for row in pixel_rows(columns, rows, depth, view[offset:end]):
            if full_bytes and not bad_full.isdisjoint(row[:full_bytes]):
                raise ValueError(f"PNG palet indeksi sınır dışında: {path}")
            if rem:
                last = row[full_bytes]
                if any(((last >> shift) & mask) >= palette_entries for shift in rem_shifts):
                    raise ValueError(f"PNG palet indeksi sınır dışında: {path}")
        offset = end


def inflate_pixels(data, width, height, depth, color, interlace, path, *, palette_entries=None):
    """Boyutu başlıktan hesapla, fazladan tek baytta bile açmayı durdur."""
    if (width < 1 or height < 1 or interlace not in (0, 1)
            or color not in FORMATS or depth not in FORMATS[color][1]):
        raise ValueError(f"Geçersiz PNG piksel biçimi: {path}")
    if palette_entries is not None and (
            color != 3 or isinstance(palette_entries, bool)
            or not isinstance(palette_entries, int)
            or not (1 <= palette_entries <= (1 << depth))):
        raise ValueError(f"Geçersiz PNG PLTE: {path}")
    bits = FORMATS[color][0] * depth
    layout = _pixel_layout(width, height, bits, interlace)
    size = sum(rows * stride for _, rows, stride in layout)
    if size > MAX_FILTERED_BYTES:
        raise ValueError(f"PNG açılmış veri sınırı aşıldı: {path}")
    decoder = zlib.decompressobj()
    try:
        raw = decoder.decompress(data, size + 1)
    except zlib.error as exc:
        raise ValueError(f"PNG IDAT açılamadı: {path}") from exc
    if len(raw) != size or not decoder.eof or decoder.unused_data or decoder.unconsumed_tail:
        raise ValueError(f"PNG IDAT eksik, fazla veya boyutla uyuşmuyor: {path}")
    offset = 0
    for _, rows, stride in layout:
        end = offset + rows * stride
        if any(raw[i] > 4 for i in range(offset, end, stride)):
            raise ValueError(f"Geçersiz PNG satır filtresi: {path}")
        offset = end
    if palette_entries is not None:
        _check_palette_indices(raw, layout, depth, palette_entries, path)
    return raw


def read_png(data, path, *, rgb8=True, allow_interlace=False, expected_size=None, max_dim=None):
    """Biçimi doğrula ve özgün filtreli veriyi döndür."""
    width, height, depth, color, raw, _, _ = _parse_png(
        data, path, rgb8, allow_interlace, expected_size=expected_size, max_dim=max_dim,
    )
    return width, height, FORMATS[color][0] * depth, raw


def _validate_region(region, width, height, path):
    if region is None:
        return 0, 0, width, height
    if not isinstance(region, (tuple, list)) or len(region) != 4:
        raise ValueError(f"Geçersiz PNG kırpma alanı: {path}")
    rx, ry, rw, rh = region
    if (any(isinstance(v, bool) or not isinstance(v, int) for v in (rx, ry, rw, rh))
            or rx < 0 or ry < 0 or rw < 1 or rh < 1):
        raise ValueError(f"Geçersiz PNG kırpma alanı: {path}")
    if rx + rw > width or ry + rh > height:
        raise ValueError(
            f"PNG kırpma alanı görüntü sınırını aşıyor: "
            f"{rw}x{rh}+{rx}+{ry} > {width}x{height} ({path})"
        )
    return rx, ry, rw, rh


def _validate_expected_size(expected_size, width, height, path):
    if expected_size is None:
        return
    if not isinstance(expected_size, (tuple, list)) or len(expected_size) != 2:
        raise ValueError(f"Geçersiz beklenen PNG boyutu: {path}")
    ew, eh = expected_size
    if (any(isinstance(v, bool) or not isinstance(v, int) for v in (ew, eh))
            or ew < 1 or eh < 1):
        raise ValueError(f"Geçersiz beklenen PNG boyutu: {path}")
    if (width, height) != (ew, eh):
        raise ValueError(f"PNG boyutu beklenenden farklı: {width}x{height} != {ew}x{eh} ({path})")


def _validate_max_dim(max_dim, width, height, path):
    if max_dim is None:
        return
    if isinstance(max_dim, bool) or not isinstance(max_dim, int) or max_dim < 1:
        raise ValueError(f"Geçersiz azami PNG boyutu: {path}")
    if width > max_dim or height > max_dim:
        raise ValueError(f"PNG boyutu sınırı aşıyor: {width}x{height} > {max_dim} ({path})")


def _parse_png(
    data, path, rgb8, allow_interlace, *,
    output_channels=0, region=None, expected_size=None, max_dim=None,
):
    """Parçaları sırayla denetle ve filtreli satırları tek akıştan aç."""
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError(f"Geçersiz PNG imzası: {path}")
    offset = 8
    palette_entries = 0
    palette = b""
    trns = False
    key = None
    started = finished = False
    compressed = bytearray()
    while offset + 12 <= len(data):
        length, kind = struct.unpack_from(">I4s", data, offset)
        end = offset + 8 + length
        if length > 0x7fffffff or end + 4 > len(data) or not kind.isalpha():
            raise ValueError(f"Geçersiz PNG parçası: {path}")
        payload = memoryview(data)[offset + 8:end]
        if zlib.crc32(payload, zlib.crc32(kind)) != struct.unpack_from(">I", data, end)[0]:
            raise ValueError(f"PNG CRC32 uyuşmuyor: {path}")
        if offset == 8:
            if kind != b"IHDR" or length != 13:
                raise ValueError(f"PNG ilk parça IHDR olmalı: {path}")
            width, height, depth, color, comp, filt, interlace = struct.unpack(">IIBBBBB", payload)
            if (not width or not height or comp or filt or color not in FORMATS
                    or depth not in FORMATS[color][1] or interlace not in (0, 1)
                    or (interlace and not allow_interlace)
                    or (rgb8 and (depth != 8 or color not in (2, 6)))):
                raise ValueError(f"Desteklenmeyen PNG biçimi: {path}")
        elif kind == b"IHDR":
            raise ValueError(f"Yinelenen PNG IHDR: {path}")
        elif kind == b"PLTE":
            if (palette_entries or trns or started or color in (0, 4) or not length or length % 3
                    or length > 768 or (color == 3 and length // 3 > 1 << depth)):
                raise ValueError(f"Geçersiz PNG PLTE: {path}")
            palette_entries = length // 3
            palette = bytes(payload)
        elif kind == b"tRNS":
            if (trns or started or color in (4, 6)
                    or (color == 0 and length != 2)
                    or (color == 2 and length != 6)
                    or (color == 3 and (not palette_entries or length > palette_entries))):
                raise ValueError(f"Geçersiz PNG tRNS: {path}")
            if color == 2 and depth == 8:
                samples = struct.unpack(">HHH", payload)
                if max(samples) > 255:
                    raise ValueError(f"Geçersiz PNG tRNS rengi: {path}")
                key = bytes(samples)
            trns = True
        elif kind == b"IDAT":
            if finished or (color == 3 and not palette_entries):
                raise ValueError(f"Geçersiz PNG IDAT sırası: {path}")
            started = True
            compressed.extend(payload)
        elif kind == b"IEND":
            if length or end + 4 != len(data) or not compressed:
                raise ValueError(f"Geçersiz PNG sonu: {path}")
            _validate_expected_size(expected_size, width, height, path)
            _validate_max_dim(max_dim, width, height, path)
            _, _, out_w, out_h = _validate_region(region, width, height, path)
            # Düşük bit derinliğinde açılmış veri küçükken RGB çıktısı
            # 24 kat büyüyebilir. Satırları açmadan önce hedefi de sınırla.
            channels = 4 if rgb8 and key is not None and output_channels else output_channels
            if out_w * out_h * channels > MAX_FILTERED_BYTES:
                raise ValueError(f"PNG dönüşüm boyutu sınırı aşıldı: {path}")
            raw = inflate_pixels(
                compressed, width, height, depth, color, interlace, path,
                palette_entries=palette_entries if color == 3 else None,
            )
            return width, height, depth, color, raw, palette, key
        elif kind[:1].isupper():
            raise ValueError(f"Bilinmeyen kritik PNG parçası {kind!r}: {path}")
        elif started:
            finished = True
        offset = end + 4
    raise ValueError(f"PNG IEND eksik: {path}")


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def pixel_rows(width, height, bits, raw, *, row_limit=None):
    """Geçişsiz görüntünün filtrelerini çözüp satırları sırayla döndür."""
    stride = (width * bits + 7) // 8
    bpp = max(1, bits // 8)
    prev = bytearray(stride)
    cur = bytearray(stride)
    off = 0
    limit = height if row_limit is None else min(height, row_limit)
    for _ in range(limit):
        flt = raw[off]
        off += 1
        line = raw[off : off + stride]
        off += stride
        if flt == 0:
            cur[:] = line
        elif flt == 1:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + left) & 0xFF
        elif flt == 2:
            for i in range(stride):
                cur[i] = (line[i] + prev[i]) & 0xFF
        elif flt == 3:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif flt == 4:
            for i in range(stride):
                left = cur[i - bpp] if i >= bpp else 0
                up = prev[i]
                ul = prev[i - bpp] if i >= bpp else 0
                cur[i] = (line[i] + _paeth(left, up, ul)) & 0xFF
        else:
            raise ValueError(f"Bilinmeyen PNG filtresi: {flt}")
        yield bytes(cur)
        prev, cur = cur, prev


def _rgba_rows(rows, key):
    for row in rows:
        rgba = bytearray([255]) * (len(row) // 3 * 4)
        for channel in range(3):
            rgba[channel::4] = row[channel::3]
        if key is not None:
            for i in range(0, len(row), 3):
                if row[i:i + 3] == key:
                    rgba[i // 3 * 4 + 3] = 0
        yield bytes(rgba)


def read_rgb_rows(data, path, *, force_rgba=False):
    """RGB8 satırlarını çöz. Saydam renk varsa filtre çözümünden sonra alfa ekle."""
    width, height, depth, color, raw, _, key = _parse_png(
        data, path, True, False, output_channels=4 if force_rgba else 3,
    )
    bits = FORMATS[color][0] * depth
    rows = pixel_rows(width, height, bits, raw)
    if bits == 24 and (force_rgba or key is not None):
        rows = _rgba_rows(rows, key)
    return width, height, rows


def _sample_to_u8(val: int, bit_depth: int) -> int:
    if bit_depth == 8:
        return val
    if bit_depth == 16:
        return (val + 128) // 257
    max_val = (1 << bit_depth) - 1
    return (val * 255 + (max_val // 2)) // max_val


def _unpack_samples_slice(row: bytes, start: int, count: int, bit_depth: int):
    """Geniş satırlarda yalnız seçili aralığın örneklerini sırayla üret."""
    if bit_depth == 8:
        yield from row[start : start + count]
    elif bit_depth == 16:
        view = memoryview(row)[start * 2 : (start + count) * 2]
        for (value,) in struct.iter_unpack(">H", view):
            yield value
    else:
        per_byte = 8 // bit_depth
        mask = (1 << bit_depth) - 1
        for i in range(start, start + count):
            shift = 8 - bit_depth * ((i % per_byte) + 1)
            yield (row[i // per_byte] >> shift) & mask


def _unpack_samples(row: bytes, count: int, bit_depth: int):
    """Geniş satırlarda piksel başına ayrı bir tamsayı listesi oluşturma."""
    yield from _unpack_samples_slice(row, 0, count, bit_depth)


def _row_to_rgb8_slice(
    row: bytes, rx: int, rw: int, depth: int, color: int, palette: bytes,
) -> bytes:
    """Satırın yalnız [rx, rx+rw) aralığını 8-bit RGB baytlarına dönüştür."""
    if color == 2 and depth == 8:
        return bytes(row[rx * 3 : (rx + rw) * 3])
    if color == 6 and depth == 8:
        sub = memoryview(row)[rx * 4 : (rx + rw) * 4]
        out = bytearray(rw * 3)
        out[0::3] = sub[0::4]
        out[1::3] = sub[1::4]
        out[2::3] = sub[2::4]
        return bytes(out)
    if color == 0 and depth == 8:
        sub = memoryview(row)[rx : rx + rw]
        out = bytearray(rw * 3)
        out[0::3] = sub
        out[1::3] = sub
        out[2::3] = sub
        return bytes(out)
    if color == 4 and depth == 8:
        sub = memoryview(row)[rx * 2 : (rx + rw) * 2]
        gray = sub[0::2]
        out = bytearray(rw * 3)
        out[0::3] = gray
        out[1::3] = gray
        out[2::3] = gray
        return bytes(out)
    out = bytearray(rw * 3)
    dst = 0
    if color == 3:
        for idx in _unpack_samples_slice(row, rx, rw, depth):
            pi = idx * 3
            out[dst : dst + 3] = palette[pi : pi + 3]
            dst += 3
    elif color == 0:
        for s_val in _unpack_samples_slice(row, rx, rw, depth):
            g = _sample_to_u8(s_val, depth)
            out[dst] = g
            out[dst + 1] = g
            out[dst + 2] = g
            dst += 3
    elif color == 4:
        sub = memoryview(row)[rx * 4 : (rx + rw) * 4]
        for (gray,) in struct.iter_unpack(">H2x", sub):
            g = _sample_to_u8(gray, 16)
            out[dst] = g
            out[dst + 1] = g
            out[dst + 2] = g
            dst += 3
    else:
        # 16 bit RGB/RGBA. Eşlik aracı yalnızca renk kanallarını karşılaştırır.
        step = 6 if color == 2 else 8
        fmt = ">HHH" if color == 2 else ">HHH2x"
        sub = memoryview(row)[rx * step : (rx + rw) * step]
        for r, g, b in struct.iter_unpack(fmt, sub):
            out[dst] = _sample_to_u8(r, 16)
            out[dst + 1] = _sample_to_u8(g, 16)
            out[dst + 2] = _sample_to_u8(b, 16)
            dst += 3
    return bytes(out)


def read_rgb8_rows(data, path, *, region=None, expected_size=None):
    """Geçişsiz PNG'yi doğrula ve yalnız seçili alanın RGB8 satırlarını üret."""
    width, height, depth, color, raw, palette, _ = _parse_png(
        data, path, False, False, output_channels=3, region=region, expected_size=expected_size,
    )
    rx, ry, rw, rh = _validate_region(region, width, height, path)
    bits = FORMATS[color][0] * depth

    def _rows():
        for y, row in enumerate(pixel_rows(width, height, bits, raw, row_limit=ry + rh)):
            if y < ry:
                continue
            yield _row_to_rgb8_slice(row, rx, rw, depth, color, palette)

    return rw, rh, _rows()


def read_rgb8(data, path, *, region=None, expected_size=None) -> tuple[int, int, bytes]:
    """Geçişsiz PNG görüntüsünü doğrula ve 8-bit RGB bayt dizisine çöz."""
    rw, rh, rows = read_rgb8_rows(data, path, region=region, expected_size=expected_size)
    row_bytes = rw * 3
    rgb = bytearray(rh * row_bytes)
    dst = 0
    for row in rows:
        rgb[dst : dst + row_bytes] = row
        dst += row_bytes
    return rw, rh, bytes(rgb)
