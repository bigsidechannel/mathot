#include "ui_internal.h"
#include <mathot/ui.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum {
  GLYPH_COLS = 5,
  GLYPH_STEP_X = 6,
  GLYPH_ROWS = 11,
  LINE_STEP_Y = 13,
};

bool mt_ui_decode_utf8(const char **cursor, uint32_t *out) {
  const uint8_t *p = (const uint8_t *)*cursor;
  const uint8_t b0 = p[0];
  if (b0 < 0x80u) {
    *out = b0;
    *cursor += 1;
    return true;
  }
  if ((b0 & 0xE0u) == 0xC0u) {
    const uint8_t b1 = p[1];
    if ((b1 & 0xC0u) != 0x80u)
      return false;
    const uint32_t cp = ((uint32_t)(b0 & 0x1Fu) << 6u) | (uint32_t)(b1 & 0x3Fu);
    if (cp < 0x80u)
      return false;
    *out = cp;
    *cursor += 2;
    return true;
  }
  if ((b0 & 0xF0u) == 0xE0u) {
    const uint8_t b1 = p[1], b2 = p[2];
    if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u)
      return false;
    const uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12u) |
                        ((uint32_t)(b1 & 0x3Fu) << 6u) | (uint32_t)(b2 & 0x3Fu);
    if (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu))
      return false;
    *out = cp;
    *cursor += 3;
    return true;
  }
  if ((b0 & 0xF8u) == 0xF0u) {
    const uint8_t b1 = p[1], b2 = p[2], b3 = p[3];
    if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u)
      return false;
    const uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18u) |
                        ((uint32_t)(b1 & 0x3Fu) << 12u) |
                        ((uint32_t)(b2 & 0x3Fu) << 6u) | (uint32_t)(b3 & 0x3Fu);
    if (cp < 0x10000u || cp > 0x10FFFFu)
      return false;
    *out = cp;
    *cursor += 4;
    return true;
  }
  return false;
}

MtResult mt_ui_text_measure(const char *utf8, float scale, MtVec2 *out) {
  if (!utf8 || !out || !isfinite(scale) || scale <= 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_measure",
                   "Invalid text, scale or output");
  if (!*utf8) {
    *out = (MtVec2){0, 0};
    return MT_SUCCESS;
  }
  size_t line_chars = 0, max_chars = 0, lines = 1;
  const char *cursor = utf8;
  while (*cursor) {
    uint32_t cp = 0;
    if (!mt_ui_decode_utf8(&cursor, &cp))
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_measure",
                     "Invalid UTF-8 byte sequence");
    if (cp == '\n') {
      if (line_chars > max_chars)
        max_chars = line_chars;
      line_chars = 0;
      ++lines;
    } else if (cp != '\r') {
      ++line_chars;
    }
  }
  if (line_chars > max_chars)
    max_chars = line_chars;
  const float width =
      max_chars ? (float)(max_chars * GLYPH_STEP_X - 1u) * scale : 0.0f;
  const float height = (float)((lines - 1u) * LINE_STEP_Y + GLYPH_ROWS) * scale;
  if (!isfinite(width) || !isfinite(height))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_measure",
                   "Measured text size overflow");
  *out = (MtVec2){width, height};
  return MT_SUCCESS;
}

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} WrapBuf;

static bool wrap_buf_reserve(WrapBuf *b, size_t extra) {
  if (extra > SIZE_MAX - b->len - 1u)
    return false;
  const size_t need = b->len + extra + 1u;
  if (need <= b->cap)
    return true;
  size_t next = b->cap ? b->cap : 64u;
  while (next < need) {
    if (next > SIZE_MAX / 2u) {
      next = need;
      break;
    }
    next *= 2u;
  }
  char *grown = realloc(b->data, next);
  if (!grown)
    return false;
  b->data = grown;
  b->cap = next;
  return true;
}

static void copy_bytes(char *dst, const char *src, size_t n) {
  for (size_t i = 0; i < n; ++i)
    dst[i] = src[i];
}

static bool wrap_buf_append(WrapBuf *b, const char *src, size_t n) {
  if (n == 0)
    return true;
  if (!wrap_buf_reserve(b, n))
    return false;
  copy_bytes(b->data + b->len, src, n);
  b->len += n;
  b->data[b->len] = '\0';
  return true;
}

typedef struct {
  size_t line_start;
  size_t max_cols;
} WrapLineCtx;

static bool wrap_apply_ellipsis(WrapBuf *b, WrapLineCtx ctx, size_t *cur_cols,
                                size_t *max_line_cols) {
  const size_t ell_len = ctx.max_cols >= 3u ? 3u : 1u;
  const size_t keep_cols = ctx.max_cols - ell_len;
  const char *p = b->data + ctx.line_start;
  const char *end = b->data + b->len;
  size_t kept = 0;
  while (p < end && kept < keep_cols) {
    uint32_t cp = 0;
    if (!mt_ui_decode_utf8(&p, &cp))
      break;
    ++kept;
  }
  b->len = ctx.line_start + (size_t)(p - (b->data + ctx.line_start));
  if (b->data)
    b->data[b->len] = '\0';
  static const char kDots[3] = {'.', '.', '.'};
  if (!wrap_buf_append(b, kDots, ell_len))
    return false;
  *cur_cols = kept + ell_len;
  if (*cur_cols > *max_line_cols)
    *max_line_cols = *cur_cols;
  return true;
}

MtResult mt_ui_text_wrap(const char *utf8, MtUiTextWrapSpec spec, char *out,
                         size_t capacity, MtUiTextLayout *layout) {
  if (!utf8 || !isfinite(spec.scale) || spec.scale <= 0.0f ||
      !isfinite(spec.max_width) || spec.max_width <= 0.0f ||
      (out == NULL && capacity > 0))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_wrap",
                   "Invalid text, wrap specification or buffer");
  const double max_cols_d =
      floor(((double)spec.max_width / (double)spec.scale + 1.0) /
            (double)GLYPH_STEP_X);
  if (!isfinite(max_cols_d) || max_cols_d < 1.0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_wrap",
                   "Wrap width is too narrow for a single glyph");
  const size_t max_cols = max_cols_d > (double)(SIZE_MAX / 2u)
                              ? (SIZE_MAX / 2u)
                              : (size_t)max_cols_d;

  const char *check = utf8;
  while (*check) {
    uint32_t cp = 0;
    if (!mt_ui_decode_utf8(&check, &cp))
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_wrap",
                     "Invalid UTF-8 byte sequence");
  }

  if (!*utf8) {
    if (out && capacity == 0)
      return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "text_wrap",
                     "Output buffer too small");
    if (out)
      out[0] = '\0';
    if (layout)
      *layout = (MtUiTextLayout){0};
    return MT_SUCCESS;
  }

  WrapBuf buf = {0};
  if (!wrap_buf_reserve(&buf, 0))
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "text_wrap",
                   "Cannot allocate wrap buffer");
  buf.data[0] = '\0';

  size_t line_count = 1u;
  size_t line_start = 0;
  size_t cur_cols = 0;
  size_t max_line_cols = 0;
  bool truncated = false;
  bool pending_space = false;
  bool ok = true;

  const char *p = utf8;
  while (ok && *p) {
    if (*p == '\r') {
      ++p;
      continue;
    }
    if (*p == '\n') {
      ++p;
      pending_space = false;
      if (cur_cols > max_line_cols)
        max_line_cols = cur_cols;
      const char *rest = p;
      while (*rest == '\r')
        ++rest;
      if (spec.max_lines > 0 && line_count >= spec.max_lines) {
        if (*rest != '\0') {
          ok = wrap_apply_ellipsis(&buf, (WrapLineCtx){line_start, max_cols},
                                   &cur_cols, &max_line_cols);
          truncated = true;
        }
        break;
      }
      ok = wrap_buf_append(&buf, "\n", 1u);
      ++line_count;
      line_start = buf.len;
      cur_cols = 0;
      continue;
    }
    if (*p == ' ' || *p == '\t') {
      while (*p == ' ' || *p == '\t')
        ++p;
      if (cur_cols > 0)
        pending_space = true;
      continue;
    }

    const char *wstart = p;
    size_t wcols = 0;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
      uint32_t cp = 0;
      mt_ui_decode_utf8(&p, &cp);
      ++wcols;
    }
    const size_t wbytes = (size_t)(p - wstart);

    if (wcols <= max_cols) {
      if (cur_cols == 0) {
        ok = wrap_buf_append(&buf, wstart, wbytes);
        cur_cols = wcols;
      } else if (pending_space && cur_cols + 1u + wcols <= max_cols) {
        ok = wrap_buf_append(&buf, " ", 1u) &&
             wrap_buf_append(&buf, wstart, wbytes);
        cur_cols += 1u + wcols;
      } else if (!pending_space && cur_cols + wcols <= max_cols) {
        ok = wrap_buf_append(&buf, wstart, wbytes);
        cur_cols += wcols;
      } else {
        if (cur_cols > max_line_cols)
          max_line_cols = cur_cols;
        if (spec.max_lines > 0 && line_count >= spec.max_lines) {
          ok = wrap_apply_ellipsis(&buf, (WrapLineCtx){line_start, max_cols},
                                   &cur_cols, &max_line_cols);
          truncated = true;
          break;
        }
        ok = wrap_buf_append(&buf, "\n", 1u) &&
             wrap_buf_append(&buf, wstart, wbytes);
        ++line_count;
        line_start = buf.len - wbytes;
        cur_cols = wcols;
      }
      pending_space = false;
      continue;
    }

    if (cur_cols > 0) {
      if (cur_cols > max_line_cols)
        max_line_cols = cur_cols;
      if (spec.max_lines > 0 && line_count >= spec.max_lines) {
        ok = wrap_apply_ellipsis(&buf, (WrapLineCtx){line_start, max_cols},
                                 &cur_cols, &max_line_cols);
        truncated = true;
        break;
      }
      ok = wrap_buf_append(&buf, "\n", 1u);
      ++line_count;
      line_start = buf.len;
      cur_cols = 0;
    }
    pending_space = false;

    const char *wp = wstart;
    while (ok && wp < p) {
      if (cur_cols == max_cols) {
        if (cur_cols > max_line_cols)
          max_line_cols = cur_cols;
        if (spec.max_lines > 0 && line_count >= spec.max_lines) {
          ok = wrap_apply_ellipsis(&buf, (WrapLineCtx){line_start, max_cols},
                                   &cur_cols, &max_line_cols);
          truncated = true;
          break;
        }
        if (!wrap_buf_append(&buf, "\n", 1u)) {
          ok = false;
          break;
        }
        ++line_count;
        line_start = buf.len;
        cur_cols = 0;
      }
      const char *cp_start = wp;
      uint32_t cp = 0;
      mt_ui_decode_utf8(&wp, &cp);
      ok = wrap_buf_append(&buf, cp_start, (size_t)(wp - cp_start));
      ++cur_cols;
    }
    if (truncated)
      break;
  }

  if (!ok) {
    free(buf.data);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "text_wrap",
                   "Cannot grow wrap buffer");
  }
  if (cur_cols > max_line_cols)
    max_line_cols = cur_cols;
  if (buf.len == 0 && !truncated)
    line_count = 0;
  const float bw = line_count > 0 && max_line_cols > 0
                       ? (float)(max_line_cols * GLYPH_STEP_X - 1u) * spec.scale
                       : 0.0f;
  const float bh =
      line_count > 0
          ? (float)((line_count - 1u) * LINE_STEP_Y + GLYPH_ROWS) * spec.scale
          : 0.0f;
  if (!isfinite(bw) || !isfinite(bh)) {
    free(buf.data);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_wrap",
                   "Wrapped text size overflow");
  }
  if (out && capacity <= buf.len) {
    free(buf.data);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "text_wrap",
                   "Output buffer too small for wrapped text");
  }
  if (out) {
    if (buf.len > 0)
      copy_bytes(out, buf.data, buf.len);
    out[buf.len] = '\0';
  }
  if (layout) {
    *layout = (MtUiTextLayout){
        .line_count = line_count,
        .bytes_needed = buf.len,
        .bounds = {bw, bh},
        .truncated = truncated,
    };
  }
  free(buf.data);
  return MT_SUCCESS;
}

bool mt_ui_embedded_has_glyph(uint32_t cp) {
  if (cp == ' ' || cp == '\t' || cp == 'i' || cp == 0x0131u || cp == 0x0130u ||
      cp == 0x00C7u || cp == 0x00E7u || cp == 0x015Eu || cp == 0x015Fu ||
      cp == 0x011Eu || cp == 0x011Fu || cp == 0x00D6u || cp == 0x00F6u ||
      cp == 0x00DCu || cp == 0x00FCu || cp == 0x00B0u)
    return true;
  if (cp >= 'a' && cp <= 'z')
    cp -= 'a' - 'A';
  if ((cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9'))
    return true;
  switch (cp) {
  case '.':
  case ',':
  case ':':
  case ';':
  case '!':
  case '?':
  case '-':
  case '+':
  case '=':
  case '/':
  case '%':
  case '(':
  case ')':
  case '[':
  case ']':
  case '_':
  case '>':
  case '<':
  case '\'':
  case '"':
    return true;
  default:
    return false;
  }
}

#ifdef MATHOT_HAS_GRAPHICS
// 5x7 temel ASCII glifleri (satır 2..8'e yerleştirilir).
static const uint8_t ascii_glyphs[128][GLYPH_COLS] = {
    ['A'] = {126, 9, 9, 9, 126},    ['B'] = {127, 73, 73, 73, 54},
    ['C'] = {62, 65, 65, 65, 34},   ['D'] = {127, 65, 65, 34, 28},
    ['E'] = {127, 73, 73, 73, 65},  ['F'] = {127, 9, 9, 9, 1},
    ['G'] = {62, 65, 73, 73, 58},   ['H'] = {127, 8, 8, 8, 127},
    ['I'] = {65, 65, 127, 65, 65},  ['J'] = {32, 64, 65, 63, 1},
    ['K'] = {127, 8, 20, 34, 65},   ['L'] = {127, 64, 64, 64, 64},
    ['M'] = {127, 2, 12, 2, 127},   ['N'] = {127, 4, 8, 16, 127},
    ['O'] = {62, 65, 65, 65, 62},   ['P'] = {127, 9, 9, 9, 6},
    ['Q'] = {62, 65, 81, 33, 94},   ['R'] = {127, 9, 25, 41, 70},
    ['S'] = {38, 73, 73, 73, 50},   ['T'] = {1, 1, 127, 1, 1},
    ['U'] = {63, 64, 64, 64, 63},   ['V'] = {15, 48, 64, 48, 15},
    ['W'] = {127, 32, 24, 32, 127}, ['X'] = {99, 20, 8, 20, 99},
    ['Y'] = {7, 8, 112, 8, 7},      ['Z'] = {97, 81, 73, 69, 67},
    ['0'] = {62, 81, 73, 69, 62},   ['1'] = {0, 66, 127, 64, 0},
    ['2'] = {98, 81, 73, 73, 70},   ['3'] = {34, 65, 73, 73, 54},
    ['4'] = {24, 20, 18, 127, 16},  ['5'] = {39, 69, 69, 69, 57},
    ['6'] = {62, 73, 73, 73, 50},   ['7'] = {1, 1, 113, 9, 7},
    ['8'] = {54, 73, 73, 73, 54},   ['9'] = {38, 73, 73, 73, 62},
    ['.'] = {0, 96, 96, 0, 0},      [','] = {0, 160, 96, 0, 0},
    [':'] = {0, 54, 54, 0, 0},      [';'] = {0, 86, 54, 0, 0},
    ['!'] = {0, 0, 95, 0, 0},       ['?'] = {2, 1, 81, 9, 6},
    ['-'] = {8, 8, 8, 8, 8},        ['+'] = {8, 8, 62, 8, 8},
    ['='] = {20, 20, 20, 20, 20},   ['/'] = {64, 48, 8, 6, 1},
    ['%'] = {35, 19, 8, 100, 98},   ['('] = {0, 28, 34, 65, 0},
    [')'] = {0, 65, 34, 28, 0},     ['['] = {0, 127, 65, 65, 0},
    [']'] = {0, 65, 65, 127, 0},    ['_'] = {64, 64, 64, 64, 64},
    ['>'] = {0, 34, 20, 8, 0},      ['<'] = {0, 8, 20, 34, 0},
    ['\''] = {0, 0, 7, 0, 0},       ['"'] = {0, 7, 0, 7, 0},
};

static void load_ascii(uint16_t cols[GLYPH_COLS], unsigned code) {
  for (unsigned c = 0; c < GLYPH_COLS; ++c)
    cols[c] = (uint16_t)((unsigned)ascii_glyphs[code][c] << 2u);
}

static void glyph_bits(uint32_t cp, uint16_t cols[GLYPH_COLS]) {
  for (unsigned c = 0; c < GLYPH_COLS; ++c)
    cols[c] = 0;
  if (cp == ' ' || cp == '\t')
    return;
  if (cp == 'i') {
    // Küçük noktalı i: satır 0 nokta, satır 4..8 gövde.
    cols[2] = (uint16_t)((0x7Cu << 2u) | 0x0001u);
    return;
  }
  if (cp == 0x0131u) {
    // Türkçe küçük noktasız ı: üst nokta yok, satır 4..8 gövde.
    cols[2] = (uint16_t)(0x7Cu << 2u);
    return;
  }
  if (cp == 0x0130u) {
    // Türkçe büyük noktalı İ: satır 0 nokta + I gövdesi.
    load_ascii(cols, 'I');
    cols[2] |= 0x0001u;
    return;
  }
  if (cp == 0x00C7u || cp == 0x00E7u) {
    // Ç / ç: C gövdesi + alt çengel (satır 9-10).
    load_ascii(cols, 'C');
    cols[2] |= 0x0600u;
    cols[1] |= 0x0400u;
    return;
  }
  if (cp == 0x015Eu || cp == 0x015Fu) {
    // Ş / ş: S gövdesi + alt çengel (satır 9-10).
    load_ascii(cols, 'S');
    cols[2] |= 0x0600u;
    cols[1] |= 0x0400u;
    return;
  }
  if (cp == 0x011Eu || cp == 0x011Fu) {
    // Ğ / ğ: G gövdesi + üst breve (satır 0-1).
    load_ascii(cols, 'G');
    cols[1] |= 0x0001u;
    cols[2] |= 0x0002u;
    cols[3] |= 0x0001u;
    return;
  }
  if (cp == 0x00D6u || cp == 0x00F6u) {
    // Ö / ö: O gövdesi + çift nokta (satır 0).
    load_ascii(cols, 'O');
    cols[1] |= 0x0001u;
    cols[3] |= 0x0001u;
    return;
  }
  if (cp == 0x00DCu || cp == 0x00FCu) {
    // Ü / ü: U gövdesi + çift nokta (satır 0).
    load_ascii(cols, 'U');
    cols[1] |= 0x0001u;
    cols[3] |= 0x0001u;
    return;
  }
  if (cp == 0x00B0u) {
    // Derece işareti (°): üst kısımda küçük halka.
    cols[1] = 0x001Cu;
    cols[2] = 0x0014u;
    cols[3] = 0x001Cu;
    return;
  }
  if (cp >= 'a' && cp <= 'z')
    cp -= 'a' - 'A';
  if (cp < 128u) {
    bool any = false;
    for (unsigned c = 0; c < GLYPH_COLS; ++c)
      any = any || ascii_glyphs[cp][c] != 0;
    if (any) {
      load_ascii(cols, (unsigned)cp);
      return;
    }
  }
  load_ascii(cols, '?');
}

static size_t emit_glyph(uint32_t cp, MtVec2 origin, float scale, MtColor color,
                         MtLine2 *out) {
  uint16_t cols[GLYPH_COLS];
  glyph_bits(cp, cols);
  size_t written = 0;
  for (unsigned c = 0; c < GLYPH_COLS; ++c) {
    const uint16_t bits = cols[c];
    for (unsigned row = 0; row < GLYPH_ROWS; ++row) {
      if ((bits & (1u << row)) == 0)
        continue;
      const unsigned top = row;
      while (row + 1u < GLYPH_ROWS && (bits & (1u << (row + 1u))) != 0)
        ++row;
      if (out) {
        const float cx = origin.x + ((float)c + 0.5f) * scale;
        out[written] =
            (MtLine2){.start = {cx, origin.y + (float)top * scale},
                      .end = {cx, origin.y + (float)(row + 1u) * scale},
                      .color = color,
                      .thickness = scale,
                      .screen_space = true};
      }
      ++written;
    }
  }
  return written;
}

MtResult mt_ui_text(MtRenderer *renderer, MtVec2 position, float scale,
                    const char *utf8, MtColor color) {
  if (!renderer || !utf8 || !isfinite(position.x) || !isfinite(position.y) ||
      !isfinite(scale) || scale <= 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text",
                   "Invalid renderer, position, scale or text");
  size_t total = 0;
  const char *cursor = utf8;
  while (*cursor) {
    uint32_t cp = 0;
    if (!mt_ui_decode_utf8(&cursor, &cp))
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text",
                     "Invalid UTF-8 byte sequence");
    if (cp != '\n' && cp != '\r')
      total += emit_glyph(cp, (MtVec2){0, 0}, scale, color, NULL);
  }
  if (!total)
    return MT_SUCCESS;
  MtLine2 *lines = calloc(total, sizeof(*lines));
  if (!lines)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "text",
                   "Cannot allocate text geometry");
  MtVec2 pen = position;
  size_t offset = 0;
  cursor = utf8;
  while (*cursor) {
    uint32_t cp = 0;
    mt_ui_decode_utf8(&cursor, &cp);
    if (cp == '\n') {
      pen.x = position.x;
      pen.y += (float)LINE_STEP_Y * scale;
    } else if (cp != '\r') {
      offset += emit_glyph(cp, pen, scale, color, lines + offset);
      pen.x += (float)GLYPH_STEP_X * scale;
    }
  }
  MtResult result =
      mt_renderer_lines(renderer, (MtCamera2){.zoom = 1}, lines, offset);
  free(lines);
  return result;
}

MtResult mt_ui_text_wrapped(MtRenderer *renderer, MtRect bounds, float scale,
                            const char *utf8, MtColor color) {
  if (!renderer || !utf8 || !isfinite(bounds.x) || !isfinite(bounds.y) ||
      !isfinite(bounds.width) || !isfinite(bounds.height) ||
      bounds.width <= 0.0f || bounds.height <= 0.0f || !isfinite(scale) ||
      scale <= 0.0f)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_wrapped",
                   "Invalid renderer, bounds, scale or text");
  const float min_h = (float)GLYPH_ROWS * scale;
  if (bounds.height < min_h)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "text_wrapped",
                   "Bounds height too small for a single text line");
  const double extra_lines = floor(((double)bounds.height - (double)min_h) /
                                   ((double)LINE_STEP_Y * (double)scale));
  const size_t max_lines = 1u + (extra_lines > 0.0 ? (size_t)extra_lines : 0u);
  const MtUiTextWrapSpec spec = {
      .scale = scale,
      .max_width = bounds.width,
      .max_lines = max_lines,
  };
  MtUiTextLayout layout = {0};
  MtResult res = mt_ui_text_wrap(utf8, spec, NULL, 0, &layout);
  if (res != MT_SUCCESS)
    return res;
  if (layout.bytes_needed == 0)
    return MT_SUCCESS;
  char *buf = malloc(layout.bytes_needed + 1u);
  if (!buf)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "text_wrapped",
                   "Cannot allocate wrapped text buffer");
  res = mt_ui_text_wrap(utf8, spec, buf, layout.bytes_needed + 1u, &layout);
  if (res == MT_SUCCESS)
    res = mt_ui_text(renderer, (MtVec2){bounds.x, bounds.y}, scale, buf, color);
  free(buf);
  return res;
}
#endif
