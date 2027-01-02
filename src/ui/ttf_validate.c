#include "ttf_validate.h"
#include <mathot/ui.h>
#include <stdint.h>

typedef struct {
  const uint8_t *ptr;
  size_t len;
} TtfSlice;

typedef struct {
  size_t off;
  size_t len;
} ByteRange;

typedef struct {
  TtfSlice head;
  TtfSlice hhea;
  TtfSlice maxp;
  TtfSlice hmtx;
  TtfSlice cmap;
  TtfSlice loca;
  TtfSlice glyf;
  TtfSlice kern;
  bool has_kern;
} TtfTables;

enum {
  TTF_MAX_TABLES = 64,
  TTF_MAX_COMPOSITE_DEPTH = 16,
  TTF_MAX_COMPOSITE_PARTS = 64,
  TTF_TAG_HEAD = 0x68656164u,
  TTF_TAG_HHEA = 0x68686561u,
  TTF_TAG_MAXP = 0x6D617870u,
  TTF_TAG_HMTX = 0x686D7478u,
  TTF_TAG_CMAP = 0x636D6170u,
  TTF_TAG_LOCA = 0x6C6F6361u,
  TTF_TAG_GLYF = 0x676C7966u,
  TTF_TAG_KERN = 0x6B65726Eu,
  TTF_TAG_CFF = 0x43464620u,
  TTF_TAG_CFF2 = 0x43464632u,
};

static bool read_u8(TtfSlice s, size_t off, uint8_t *out) {
  if (off >= s.len)
    return false;
  *out = s.ptr[off];
  return true;
}

static bool read_u16(TtfSlice s, size_t off, uint16_t *out) {
  if (off > s.len || s.len - off < 2u)
    return false;
  *out = (uint16_t)(((unsigned)s.ptr[off] << 8u) | (unsigned)s.ptr[off + 1u]);
  return true;
}

static bool read_i16(TtfSlice s, size_t off, int16_t *out) {
  uint16_t v = 0;
  if (!read_u16(s, off, &v))
    return false;
  *out = (int16_t)v;
  return true;
}

static bool read_u32(TtfSlice s, size_t off, uint32_t *out) {
  if (off > s.len || s.len - off < 4u)
    return false;
  *out = ((uint32_t)s.ptr[off] << 24u) | ((uint32_t)s.ptr[off + 1u] << 16u) |
         ((uint32_t)s.ptr[off + 2u] << 8u) | (uint32_t)s.ptr[off + 3u];
  return true;
}

static bool subslice(TtfSlice parent, ByteRange range, TtfSlice *out) {
  if (range.off > parent.len || range.len > parent.len - range.off)
    return false;
  *out = (TtfSlice){parent.ptr + range.off, range.len};
  return true;
}

static bool assign_table(TtfSlice *slot, TtfSlice value) {
  if (slot->ptr != NULL)
    return false;
  *slot = value;
  return true;
}

static bool parse_directory(TtfSlice file, TtfTables *out) {
  uint32_t sfnt = 0;
  uint16_t num_tables = 0;
  if (!read_u32(file, 0u, &sfnt) || !read_u16(file, 4u, &num_tables))
    return false;
  if (sfnt != 0x00010000u && sfnt != 0x74727565u)
    return false;
  if (num_tables == 0u || num_tables > TTF_MAX_TABLES)
    return false;
  const size_t dir_end = 12u + (size_t)num_tables * 16u;
  if (dir_end > file.len)
    return false;

  for (uint16_t i = 0; i < num_tables; ++i) {
    const size_t rec = 12u + (size_t)i * 16u;
    uint32_t tag = 0;
    uint32_t off = 0;
    uint32_t len = 0;
    if (!read_u32(file, rec, &tag) || !read_u32(file, rec + 8u, &off) ||
        !read_u32(file, rec + 12u, &len))
      return false;
    TtfSlice tbl = {0};
    if (!subslice(file, (ByteRange){off, len}, &tbl))
      return false;
    switch (tag) {
    case TTF_TAG_HEAD:
      if (!assign_table(&out->head, tbl))
        return false;
      break;
    case TTF_TAG_HHEA:
      if (!assign_table(&out->hhea, tbl))
        return false;
      break;
    case TTF_TAG_MAXP:
      if (!assign_table(&out->maxp, tbl))
        return false;
      break;
    case TTF_TAG_HMTX:
      if (!assign_table(&out->hmtx, tbl))
        return false;
      break;
    case TTF_TAG_CMAP:
      if (!assign_table(&out->cmap, tbl))
        return false;
      break;
    case TTF_TAG_LOCA:
      if (!assign_table(&out->loca, tbl))
        return false;
      break;
    case TTF_TAG_GLYF:
      if (!assign_table(&out->glyf, tbl))
        return false;
      break;
    case TTF_TAG_KERN:
      if (!assign_table(&out->kern, tbl))
        return false;
      out->has_kern = true;
      break;
    case TTF_TAG_CFF:
    case TTF_TAG_CFF2:
      return false;
    default:
      break;
    }
  }
  return out->head.ptr && out->hhea.ptr && out->maxp.ptr && out->hmtx.ptr &&
         out->cmap.ptr && out->loca.ptr && out->glyf.ptr;
}

static bool validate_cmap_format4(TtfSlice sub) {
  uint16_t sub_len = 0;
  uint16_t seg_count_x2 = 0;
  if (!read_u16(sub, 2u, &sub_len) || !read_u16(sub, 6u, &seg_count_x2))
    return false;
  if (sub_len < 16u || sub_len > sub.len || seg_count_x2 < 2u ||
      (seg_count_x2 & 1u) != 0u)
    return false;
  const size_t seg_count = (size_t)seg_count_x2 / 2u;
  const size_t end_off = 14u;
  const size_t start_off = end_off + (size_t)seg_count_x2 + 2u;
  const size_t delta_off = start_off + (size_t)seg_count_x2;
  const size_t range_off = delta_off + (size_t)seg_count_x2;
  const size_t arrays_end = range_off + (size_t)seg_count_x2;
  if (arrays_end > sub_len)
    return false;

  for (size_t i = 0; i < seg_count; ++i) {
    uint16_t end_c = 0;
    uint16_t start_c = 0;
    uint16_t ro = 0;
    if (!read_u16(sub, end_off + i * 2u, &end_c) ||
        !read_u16(sub, start_off + i * 2u, &start_c) ||
        !read_u16(sub, range_off + i * 2u, &ro))
      return false;
    if (start_c > end_c)
      return false;
    if (ro != 0u) {
      if ((ro & 1u) != 0u)
        return false;
      const size_t ro_pos = range_off + i * 2u;
      const size_t span = (size_t)(end_c - start_c) * 2u;
      if (ro_pos + (size_t)ro + span + 2u > sub_len)
        return false;
    }
  }
  return true;
}

static bool validate_cmap_subtable(TtfSlice sub) {
  uint16_t fmt = 0;
  if (!read_u16(sub, 0u, &fmt))
    return false;
  if (fmt == 0u) {
    uint16_t sub_len = 0;
    return read_u16(sub, 2u, &sub_len) && sub_len >= 262u && sub_len <= sub.len;
  }
  if (fmt == 4u)
    return validate_cmap_format4(sub);
  if (fmt == 6u) {
    uint16_t sub_len = 0;
    uint16_t entry_count = 0;
    if (!read_u16(sub, 2u, &sub_len) || !read_u16(sub, 8u, &entry_count))
      return false;
    return sub_len <= sub.len && 10u + (size_t)entry_count * 2u <= sub_len;
  }
  if (fmt == 12u || fmt == 13u) {
    uint32_t sub_len = 0;
    uint32_t n_groups = 0;
    if (!read_u32(sub, 4u, &sub_len) || !read_u32(sub, 12u, &n_groups))
      return false;
    if (sub_len < 16u || sub_len > sub.len)
      return false;
    const size_t max_groups = ((size_t)sub_len - 16u) / 12u;
    return (size_t)n_groups <= max_groups;
  }
  return true;
}

static bool validate_cmap(TtfSlice cmap) {
  uint16_t num_subtables = 0;
  if (!read_u16(cmap, 2u, &num_subtables) || num_subtables == 0u)
    return false;
  if (4u + (size_t)num_subtables * 8u > cmap.len)
    return false;

  bool has_unicode = false;
  for (uint16_t i = 0; i < num_subtables; ++i) {
    const size_t rec = 4u + (size_t)i * 8u;
    uint16_t plat = 0;
    uint16_t enc = 0;
    uint32_t sub_off = 0;
    if (!read_u16(cmap, rec, &plat) || !read_u16(cmap, rec + 2u, &enc) ||
        !read_u32(cmap, rec + 4u, &sub_off))
      return false;
    if (sub_off >= cmap.len)
      return false;
    TtfSlice sub = {0};
    if (!subslice(cmap, (ByteRange){sub_off, cmap.len - sub_off}, &sub))
      return false;
    const bool selected_unicode =
        (plat == 0u) || (plat == 3u && (enc == 0u || enc == 1u || enc == 10u));
    if (selected_unicode) {
      uint16_t fmt = 0;
      if (!read_u16(sub, 0u, &fmt))
        return false;
      if (fmt != 0u && fmt != 4u && fmt != 6u && fmt != 12u && fmt != 13u)
        return false;
      if (!validate_cmap_subtable(sub))
        return false;
      has_unicode = true;
    }
  }
  return has_unicode;
}

typedef struct {
  const TtfTables *tables;
  uint16_t loc_fmt;
  uint16_t num_glyphs;
} GlyphCtx;

typedef struct {
  uint16_t gid;
  unsigned depth;
} GlyphVisit;

static bool glyph_slice(const GlyphCtx *ctx, uint16_t gid, TtfSlice *out) {
  uint32_t off0 = 0;
  uint32_t off1 = 0;
  if (ctx->loc_fmt == 0u) {
    uint16_t a = 0;
    uint16_t b = 0;
    if (!read_u16(ctx->tables->loca, (size_t)gid * 2u, &a) ||
        !read_u16(ctx->tables->loca, ((size_t)gid + 1u) * 2u, &b))
      return false;
    off0 = (uint32_t)a * 2u;
    off1 = (uint32_t)b * 2u;
  } else {
    if (!read_u32(ctx->tables->loca, (size_t)gid * 4u, &off0) ||
        !read_u32(ctx->tables->loca, ((size_t)gid + 1u) * 4u, &off1))
      return false;
  }
  if (off0 > off1 || off1 > ctx->tables->glyf.len)
    return false;
  return subslice(ctx->tables->glyf, (ByteRange){off0, off1 - off0}, out);
}

static bool validate_simple_glyph(TtfSlice glyph, uint16_t num_contours) {
  const size_t ends_bytes = (size_t)num_contours * 2u;
  if (10u + ends_bytes + 2u > glyph.len)
    return false;
  uint16_t prev_end = 0;
  for (uint16_t c = 0; c < num_contours; ++c) {
    uint16_t cur_end = 0;
    if (!read_u16(glyph, 10u + (size_t)c * 2u, &cur_end))
      return false;
    if (c > 0u && cur_end < prev_end)
      return false;
    prev_end = cur_end;
  }
  const size_t num_pts = (size_t)prev_end + 1u;
  uint16_t ins_len = 0;
  if (!read_u16(glyph, 10u + ends_bytes, &ins_len))
    return false;
  size_t pos = 10u + ends_bytes + 2u;
  if ((size_t)ins_len > glyph.len - pos)
    return false;
  pos += (size_t)ins_len;

  size_t x_bytes = 0;
  size_t y_bytes = 0;
  size_t pt = 0;
  while (pt < num_pts) {
    uint8_t flag = 0;
    if (!read_u8(glyph, pos, &flag))
      return false;
    ++pos;
    size_t count = 1u;
    if ((flag & 0x08u) != 0u) {
      uint8_t rep = 0;
      if (!read_u8(glyph, pos, &rep))
        return false;
      ++pos;
      count += (size_t)rep;
    }
    if (count > num_pts - pt)
      return false;
    const size_t x_step =
        (flag & 0x02u) != 0u ? 1u : ((flag & 0x10u) != 0u ? 0u : 2u);
    const size_t y_step =
        (flag & 0x04u) != 0u ? 1u : ((flag & 0x20u) != 0u ? 0u : 2u);
    x_bytes += count * x_step;
    y_bytes += count * y_step;
    pt += count;
  }
  return x_bytes <= glyph.len - pos && y_bytes <= glyph.len - pos - x_bytes;
}

static bool validate_glyph_recursive(const GlyphCtx *ctx, GlyphVisit visit) {
  if (visit.depth > TTF_MAX_COMPOSITE_DEPTH || visit.gid >= ctx->num_glyphs)
    return false;
  TtfSlice g = {0};
  if (!glyph_slice(ctx, visit.gid, &g))
    return false;
  if (g.len == 0u)
    return true;
  if (g.len < 10u)
    return false;
  int16_t num_contours = 0;
  if (!read_i16(g, 0u, &num_contours))
    return false;
  if (num_contours == 0)
    return true;
  if (num_contours > 0)
    return validate_simple_glyph(g, (uint16_t)num_contours);

  // Composite glyph: validate component stream and bounded recursion.
  size_t pos = 10u;
  bool more = true;
  unsigned parts = 0;
  while (more) {
    if (++parts > TTF_MAX_COMPOSITE_PARTS)
      return false;
    uint16_t flags = 0;
    uint16_t sub_gid = 0;
    if (!read_u16(g, pos, &flags) || !read_u16(g, pos + 2u, &sub_gid))
      return false;
    pos += 4u;
    const size_t arg_bytes = (flags & 0x0001u) != 0u ? 4u : 2u;
    size_t xform_bytes = 0u;
    if ((flags & 0x0008u) != 0u)
      xform_bytes = 2u;
    else if ((flags & 0x0040u) != 0u)
      xform_bytes = 4u;
    else if ((flags & 0x0080u) != 0u)
      xform_bytes = 8u;
    if (arg_bytes + xform_bytes > g.len - pos)
      return false;
    pos += arg_bytes + xform_bytes;
    if (!validate_glyph_recursive(ctx, (GlyphVisit){sub_gid, visit.depth + 1u}))
      return false;
    more = (flags & 0x0020u) != 0u;
  }
  return true;
}

static bool validate_kern(TtfSlice kern) {
  uint16_t version = 0;
  uint16_t n_tables = 0;
  if (!read_u16(kern, 0u, &version) || !read_u16(kern, 2u, &n_tables))
    return false;
  if (version != 0u)
    return true; // stb_truetype ignores non-v0 kern tables cleanly.
  size_t pos = 4u;
  for (uint16_t i = 0; i < n_tables; ++i) {
    uint16_t sub_len = 0;
    uint16_t coverage = 0;
    if (!read_u16(kern, pos + 2u, &sub_len) ||
        !read_u16(kern, pos + 4u, &coverage))
      return false;
    if (sub_len < 6u || (size_t)sub_len > kern.len - pos)
      return false;
    const uint8_t fmt = (uint8_t)(coverage >> 8u);
    if (fmt == 0u) {
      uint16_t n_pairs = 0;
      if (sub_len < 14u || !read_u16(kern, pos + 6u, &n_pairs))
        return false;
      if (14u + (size_t)n_pairs * 6u > (size_t)sub_len)
        return false;
    }
    pos += (size_t)sub_len;
  }
  return true;
}

bool mt_ttf_validate(const void *data, size_t bytes) {
  if (!data || bytes < 12u || bytes > (size_t)MT_FONT_MAX_BYTES)
    return false;
  const TtfSlice file = {(const uint8_t *)data, bytes};
  TtfTables t = {0};
  if (!parse_directory(file, &t))
    return false;

  if (t.head.len < 54u || t.hhea.len < 36u || t.maxp.len < 6u)
    return false;

  uint32_t magic = 0;
  uint16_t units_per_em = 0;
  uint16_t loc_fmt = 0;
  if (!read_u32(t.head, 12u, &magic) || !read_u16(t.head, 18u, &units_per_em) ||
      !read_u16(t.head, 50u, &loc_fmt))
    return false;
  if (magic != 0x5F0F3CF5u || units_per_em < 16u || units_per_em > 16384u ||
      loc_fmt > 1u)
    return false;

  int16_t ascent = 0;
  int16_t descent = 0;
  uint16_t num_hmetrics = 0;
  if (!read_i16(t.hhea, 4u, &ascent) || !read_i16(t.hhea, 6u, &descent) ||
      !read_u16(t.hhea, 34u, &num_hmetrics))
    return false;
  if (num_hmetrics == 0u || (int)ascent - (int)descent <= 0)
    return false;

  uint16_t num_glyphs = 0;
  if (!read_u16(t.maxp, 4u, &num_glyphs))
    return false;
  if (num_glyphs == 0u || num_hmetrics > num_glyphs)
    return false;

  const size_t need_hmtx =
      (size_t)num_hmetrics * 4u + (size_t)(num_glyphs - num_hmetrics) * 2u;
  if (t.hmtx.len < need_hmtx)
    return false;

  const size_t need_loca =
      ((size_t)num_glyphs + 1u) * (loc_fmt == 0u ? 2u : 4u);
  if (t.loca.len < need_loca)
    return false;

  if (!validate_cmap(t.cmap))
    return false;

  if (t.has_kern && !validate_kern(t.kern))
    return false;

  const GlyphCtx gctx = {&t, loc_fmt, num_glyphs};
  for (uint16_t g = 0; g < num_glyphs; ++g) {
    if (!validate_glyph_recursive(&gctx, (GlyphVisit){g, 0u}))
      return false;
  }
  return true;
}
