#ifndef MT_TEST_TTF_FIXTURE_H
#define MT_TEST_TTF_FIXTURE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
  int16_t x0;
  int16_t y0;
  int16_t x1;
  int16_t y1;
} TtfGlyphRect;

typedef struct {
  uint8_t *data;
  size_t len;
  size_t cap;
} TtfTestBuf;

static void ttf_buf_free(TtfTestBuf *b) {
  free(b->data);
  b->data = NULL;
  b->len = 0u;
  b->cap = 0u;
}

static bool ttf_buf_reserve(TtfTestBuf *b, size_t extra) {
  if (b->len + extra <= b->cap)
    return true;
  size_t next = b->cap ? b->cap * 2u : 256u;
  while (next < b->len + extra)
    next *= 2u;
  uint8_t *p = realloc(b->data, next);
  if (!p)
    return false;
  b->data = p;
  b->cap = next;
  return true;
}

static bool ttf_put_u8(TtfTestBuf *b, uint8_t v) {
  if (!ttf_buf_reserve(b, 1u))
    return false;
  b->data[b->len++] = v;
  return true;
}

static bool ttf_put_u16(TtfTestBuf *b, uint16_t v) {
  return ttf_put_u8(b, (uint8_t)(v >> 8u)) &&
         ttf_put_u8(b, (uint8_t)(v & 0xFFu));
}

static bool ttf_put_i16(TtfTestBuf *b, int16_t v) {
  return ttf_put_u16(b, (uint16_t)v);
}

static bool ttf_put_u32(TtfTestBuf *b, uint32_t v) {
  return ttf_put_u16(b, (uint16_t)(v >> 16u)) &&
         ttf_put_u16(b, (uint16_t)(v & 0xFFFFu));
}

static bool ttf_put_bytes(TtfTestBuf *b, const uint8_t *src, size_t n) {
  if (!ttf_buf_reserve(b, n))
    return false;
  for (size_t i = 0u; i < n; ++i)
    b->data[b->len + i] = src[i];
  b->len += n;
  return true;
}

static bool ttf_append_rect_glyph(TtfTestBuf *glyf, TtfGlyphRect r) {
  // Simple TrueType glyph with 1 rectangular contour (4 on-curve points,
  // clockwise winding for filled exterior).
  const int16_t dx[4] = {r.x0, 0, (int16_t)(r.x1 - r.x0), 0};
  const int16_t dy[4] = {r.y0, (int16_t)(r.y1 - r.y0), 0,
                         (int16_t)(r.y0 - r.y1)};
  bool ok = ttf_put_i16(glyf, 1) && ttf_put_i16(glyf, r.x0) &&
            ttf_put_i16(glyf, r.y0) && ttf_put_i16(glyf, r.x1) &&
            ttf_put_i16(glyf, r.y1) && ttf_put_u16(glyf, 3u) &&
            ttf_put_u16(glyf, 0u);
  // 4 on-curve flags: bit0=1 (on-curve), 16-bit deltas (bits 1,2,4,5 = 0).
  for (int i = 0; i < 4 && ok; ++i)
    ok = ttf_put_u8(glyf, 0x01u);
  for (int i = 0; i < 4 && ok; ++i)
    ok = ttf_put_i16(glyf, dx[i]);
  for (int i = 0; i < 4 && ok; ++i)
    ok = ttf_put_i16(glyf, dy[i]);
  // Pad to even length for short loca format.
  if (ok && (glyf->len & 1u) != 0u)
    ok = ttf_put_u8(glyf, 0u);
  return ok;
}

static uint32_t ttf_table_checksum(const uint8_t *data, size_t len) {
  uint32_t sum = 0u;
  for (size_t i = 0u; i < len; i += 4u) {
    uint32_t w = 0u;
    for (size_t j = 0u; j < 4u; ++j) {
      w <<= 8u;
      if (i + j < len)
        w |= data[i + j];
    }
    sum += w;
  }
  return sum;
}

// Builds a minimal, strictly valid TrueType font supporting:
// - ASCII 0x20..0x7E (when full_set=true) or only 'A'..'C' (when
// full_set=false)
// - Turkish letters (Ç, Ğ, İ, Ö, Ş, Ü, ç, ğ, ı, ö, ş, ü) when full_set=true
// - Kerning pair ('A', 'V') = -150 FUnits when full_set=true
// Deliberately omits U+2603 (SNOWMAN) to exercise missing-glyph fallback.
static bool ttf_build_test_font(TtfTestBuf *out, bool full_set) {
  *out = (TtfTestBuf){0};

  // Codepoint list (sorted ascending for cmap format 4 segments).
  uint16_t cps[128];
  size_t cp_count = 0u;
  if (full_set) {
    for (uint16_t c = 0x20u; c <= 0x7Eu; ++c)
      cps[cp_count++] = c;
    static const uint16_t tr_cps[] = {
        0x00C7u, 0x00D6u, 0x00DCu, 0x00E7u, 0x00F6u, 0x00FCu,
        0x011Eu, 0x011Fu, 0x0130u, 0x0131u, 0x015Eu, 0x015Fu,
    };
    for (size_t i = 0u; i < sizeof(tr_cps) / sizeof(tr_cps[0]); ++i)
      cps[cp_count++] = tr_cps[i];
  } else {
    // Minimal font with empty .notdef and no '?' to test synthetic fallback!
    cps[cp_count++] = 'A';
    cps[cp_count++] = 'B';
    cps[cp_count++] = 'C';
  }
  const uint16_t num_glyphs = (uint16_t)(cp_count + 1u); // glyph 0 = .notdef

  // 1. Build glyf + loca (short offsets) + hmtx.
  TtfTestBuf glyf = {0};
  TtfTestBuf loca = {0};
  TtfTestBuf hmtx = {0};
  bool ok = true;

  // Glyph 0 (.notdef): visible box in full_set, empty in minimal set.
  ok = ok && ttf_put_u16(&loca, (uint16_t)(glyf.len / 2u));
  if (full_set)
    ok = ok && ttf_append_rect_glyph(&glyf, (TtfGlyphRect){100, 0, 500, 700});
  ok = ok && ttf_put_u16(&hmtx, 600u) && ttf_put_i16(&hmtx, 100);

  for (size_t i = 0u; i < cp_count && ok; ++i) {
    ok = ok && ttf_put_u16(&loca, (uint16_t)(glyf.len / 2u));
    const uint16_t c = cps[i];
    if (c == ' ') {
      ok = ok && ttf_put_u16(&hmtx, 350u) && ttf_put_i16(&hmtx, 0);
    } else {
      const int16_t w = (c == 'W' || c == 'M') ? 700 : 480;
      const int16_t top = (c >= 'a' && c <= 'z') ? 550 : 720;
      ok = ok && ttf_append_rect_glyph(
                     &glyf, (TtfGlyphRect){60, 0, (int16_t)(60 + w), top});
      ok = ok && ttf_put_u16(&hmtx, (uint16_t)(w + 140)) &&
           ttf_put_i16(&hmtx, 60);
    }
  }
  ok = ok && ttf_put_u16(&loca, (uint16_t)(glyf.len / 2u));

  // 2. Build cmap (format 4, 1 segment per contiguous run + 0xFFFF sentinel).
  // For simplicity, emit one segment per codepoint (cp_count <= 120).
  const uint16_t seg_count = (uint16_t)(cp_count + 1u);
  const uint16_t seg_x2 = (uint16_t)(seg_count * 2u);
  uint16_t search_range = 2u;
  uint16_t entry_sel = 0u;
  while (search_range * 2u <= seg_x2) {
    search_range *= 2u;
    ++entry_sel;
  }
  const uint16_t range_shift = (uint16_t)(seg_x2 - search_range);
  const uint16_t sub_len = (uint16_t)(16u + (size_t)seg_count * 8u);

  TtfTestBuf cmap = {0};
  ok = ok && ttf_put_u16(&cmap, 0u) && ttf_put_u16(&cmap, 1u) &&
       ttf_put_u16(&cmap, 3u) && ttf_put_u16(&cmap, 1u) &&
       ttf_put_u32(&cmap, 12u) && ttf_put_u16(&cmap, 4u) &&
       ttf_put_u16(&cmap, sub_len) && ttf_put_u16(&cmap, 0u) &&
       ttf_put_u16(&cmap, seg_x2) && ttf_put_u16(&cmap, search_range) &&
       ttf_put_u16(&cmap, entry_sel) && ttf_put_u16(&cmap, range_shift);
  for (size_t i = 0u; i < cp_count && ok; ++i)
    ok = ttf_put_u16(&cmap, cps[i]);
  ok = ok && ttf_put_u16(&cmap, 0xFFFFu) && ttf_put_u16(&cmap, 0u);
  for (size_t i = 0u; i < cp_count && ok; ++i)
    ok = ttf_put_u16(&cmap, cps[i]);
  ok = ok && ttf_put_u16(&cmap, 0xFFFFu);
  for (size_t i = 0u; i < cp_count && ok; ++i) {
    const uint16_t gid = (uint16_t)(i + 1u);
    const int16_t delta = (int16_t)((int)gid - (int)cps[i]);
    ok = ttf_put_i16(&cmap, delta);
  }
  ok = ok && ttf_put_i16(&cmap, 1);
  for (size_t i = 0u; i < seg_count && ok; ++i)
    ok = ttf_put_u16(&cmap, 0u);

  // 3. head (54 bytes).
  TtfTestBuf head = {0};
  ok = ok && ttf_put_u32(&head, 0x00010000u) &&
       ttf_put_u32(&head, 0x00010000u) && ttf_put_u32(&head, 0u) &&
       ttf_put_u32(&head, 0x5F0F3CF5u) && ttf_put_u16(&head, 0x000Bu) &&
       ttf_put_u16(&head, 1000u) && ttf_put_u32(&head, 0u) &&
       ttf_put_u32(&head, 0u) && ttf_put_u32(&head, 0u) &&
       ttf_put_u32(&head, 0u) && ttf_put_i16(&head, 0) &&
       ttf_put_i16(&head, -200) && ttf_put_i16(&head, 840) &&
       ttf_put_i16(&head, 800) && ttf_put_u16(&head, 0u) &&
       ttf_put_u16(&head, 8u) && ttf_put_i16(&head, 2) &&
       ttf_put_i16(&head, 0) && ttf_put_i16(&head, 0);

  // 4. hhea (36 bytes).
  TtfTestBuf hhea = {0};
  ok = ok && ttf_put_u32(&hhea, 0x00010000u) && ttf_put_i16(&hhea, 800) &&
       ttf_put_i16(&hhea, -200) && ttf_put_i16(&hhea, 100) &&
       ttf_put_u16(&hhea, 840u) && ttf_put_i16(&hhea, 0) &&
       ttf_put_i16(&hhea, 0) && ttf_put_i16(&hhea, 840) &&
       ttf_put_i16(&hhea, 1) && ttf_put_i16(&hhea, 0) &&
       ttf_put_i16(&hhea, 0) && ttf_put_i16(&hhea, 0) &&
       ttf_put_i16(&hhea, 0) && ttf_put_i16(&hhea, 0) &&
       ttf_put_i16(&hhea, 0) && ttf_put_i16(&hhea, 0) &&
       ttf_put_u16(&hhea, num_glyphs);

  // 5. maxp (32 bytes, v1.0).
  TtfTestBuf maxp = {0};
  ok = ok && ttf_put_u32(&maxp, 0x00010000u) &&
       ttf_put_u16(&maxp, num_glyphs) && ttf_put_u16(&maxp, 4u) &&
       ttf_put_u16(&maxp, 1u) && ttf_put_u16(&maxp, 0u) &&
       ttf_put_u16(&maxp, 0u) && ttf_put_u16(&maxp, 1u) &&
       ttf_put_u16(&maxp, 0u) && ttf_put_u16(&maxp, 0u) &&
       ttf_put_u16(&maxp, 0u) && ttf_put_u16(&maxp, 0u) &&
       ttf_put_u16(&maxp, 0u) && ttf_put_u16(&maxp, 0u) &&
       ttf_put_u16(&maxp, 0u) && ttf_put_u16(&maxp, 0u);

  // 6. Optional kern table (format 0, pair ('A', 'V') = -150).
  TtfTestBuf kern = {0};
  if (full_set) {
    const uint16_t gid_a = (uint16_t)('A' - 0x20u + 1u);
    const uint16_t gid_v = (uint16_t)('V' - 0x20u + 1u);
    ok = ok && ttf_put_u16(&kern, 0u) && ttf_put_u16(&kern, 1u) &&
         ttf_put_u16(&kern, 0u) && ttf_put_u16(&kern, 20u) &&
         ttf_put_u16(&kern, 0x0001u) && ttf_put_u16(&kern, 1u) &&
         ttf_put_u16(&kern, 6u) && ttf_put_u16(&kern, 0u) &&
         ttf_put_u16(&kern, 0u) && ttf_put_u16(&kern, gid_a) &&
         ttf_put_u16(&kern, gid_v) && ttf_put_i16(&kern, -150);
  }

  // Assemble sorted SFNT table directory.
  struct {
    uint32_t tag;
    const TtfTestBuf *buf;
  } tables[8];
  size_t n_tables = 0u;
  tables[n_tables++] = (typeof(tables[0])){0x636D6170u, &cmap};
  tables[n_tables++] = (typeof(tables[0])){0x676C7966u, &glyf};
  tables[n_tables++] = (typeof(tables[0])){0x68656164u, &head};
  tables[n_tables++] = (typeof(tables[0])){0x68686561u, &hhea};
  tables[n_tables++] = (typeof(tables[0])){0x686D7478u, &hmtx};
  if (full_set)
    tables[n_tables++] = (typeof(tables[0])){0x6B65726Eu, &kern};
  tables[n_tables++] = (typeof(tables[0])){0x6C6F6361u, &loca};
  tables[n_tables++] = (typeof(tables[0])){0x6D617870u, &maxp};

  uint16_t t_sr = 16u;
  uint16_t t_es = 0u;
  while (t_sr * 2u <= (uint16_t)(n_tables * 16u)) {
    t_sr *= 2u;
    ++t_es;
  }
  const uint16_t t_rs = (uint16_t)(n_tables * 16u - t_sr);
  ok = ok && ttf_put_u32(out, 0x00010000u) &&
       ttf_put_u16(out, (uint16_t)n_tables) && ttf_put_u16(out, t_sr) &&
       ttf_put_u16(out, t_es) && ttf_put_u16(out, t_rs);

  uint32_t offset = (uint32_t)(12u + n_tables * 16u);
  for (size_t i = 0u; i < n_tables && ok; ++i) {
    const uint32_t csum =
        ttf_table_checksum(tables[i].buf->data, tables[i].buf->len);
    const uint32_t tlen = (uint32_t)tables[i].buf->len;
    ok = ok && ttf_put_u32(out, tables[i].tag) && ttf_put_u32(out, csum) &&
         ttf_put_u32(out, offset) && ttf_put_u32(out, tlen);
    offset += (tlen + 3u) & ~3u;
  }
  for (size_t i = 0u; i < n_tables && ok; ++i) {
    ok = ok && ttf_put_bytes(out, tables[i].buf->data, tables[i].buf->len);
    while (ok && (out->len & 3u) != 0u)
      ok = ttf_put_u8(out, 0u);
  }

  ttf_buf_free(&glyf);
  ttf_buf_free(&loca);
  ttf_buf_free(&hmtx);
  ttf_buf_free(&cmap);
  ttf_buf_free(&head);
  ttf_buf_free(&hhea);
  ttf_buf_free(&maxp);
  ttf_buf_free(&kern);
  if (!ok)
    ttf_buf_free(out);
  return ok;
}
#endif
