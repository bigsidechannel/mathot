#include "ttf_validate.h"
#include "ui_internal.h"
#include <mathot/ui.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef MATHOT_HAS_GRAPHICS

MtResult mt_font_load_file(const char *path, MtFontConfig config,
                           MtFont **out) {
  (void)path;
  (void)config;
  (void)out;
  return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "ui", "font_load_file",
                 "Custom font loading requires MATHOT_GRAPHICS");
}

MtResult mt_font_load_memory(const void *data, size_t bytes,
                             MtFontConfig config, MtFont **out) {
  (void)data;
  (void)bytes;
  (void)config;
  (void)out;
  return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "ui", "font_load_memory",
                 "Custom font loading requires MATHOT_GRAPHICS");
}

void mt_font_destroy(MtFont *font) { (void)font; }

MtResult mt_font_metrics(const MtFont *font, MtFontMetrics *out) {
  (void)font;
  (void)out;
  return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "ui", "font_metrics",
                 "Custom font metrics require MATHOT_GRAPHICS");
}

MtResult mt_font_measure(const MtFont *font, float scale, const char *utf8,
                         MtVec2 *out) {
  (void)font;
  (void)scale;
  (void)utf8;
  (void)out;
  return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "ui", "font_measure",
                 "Custom font measurement requires MATHOT_GRAPHICS");
}

bool mt_font_has_glyph(const MtFont *font, uint32_t codepoint) {
  (void)font;
  (void)codepoint;
  return false;
}

#else

#include "../renderer/renderer_hooks.h"

static void copy_u8(uint8_t *dst, const uint8_t *src, size_t n) {
  for (size_t i = 0u; i < n; ++i)
    dst[i] = src[i];
}

static void copy_chars(char *dst, const char *src, size_t n) {
  for (size_t i = 0u; i < n; ++i)
    dst[i] = src[i];
}

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

enum {
  FONT_ATLAS_INIT_DIM = 512,
  FONT_ATLAS_MAX_DIM = 2048,
  FONT_GLYPH_INIT_CAP = 128,
  FONT_FILE_CHUNK = 65536,
};

typedef struct {
  uint32_t codepoint;
  uint8_t occupied;
  bool has_bitmap;
  bool is_fallback;
  int glyph_index;
  float advance_x;
  int xoff;
  int yoff;
  uint16_t w;
  uint16_t h;
  uint16_t atlas_x;
  uint16_t atlas_y;
} FontGlyph;

struct MtFont {
  uint8_t *ttf_bytes;
  size_t ttf_size;
  stbtt_fontinfo info;
  float ttf_scale;
  MtFontMetrics metrics;

  FontGlyph *glyphs;
  size_t glyph_cap;
  size_t glyph_count;

  uint8_t *atlas_rgba;
  uint32_t atlas_w;
  uint32_t atlas_h;
  uint32_t cursor_x;
  uint32_t cursor_y;
  uint32_t shelf_h;
  bool atlas_dirty;

  MtRenderer *renderer;
  MtTexture atlas_tex;
  MtRendererCleanup cleanup_hook;
};

static bool valid_pixel_height(float pixel_height) {
  return isfinite(pixel_height) && pixel_height >= 1.0f &&
         pixel_height <= (float)MT_FONT_MAX_PIXEL_HEIGHT;
}

static bool valid_color(MtColor c) {
  return isfinite(c.r) && isfinite(c.g) && isfinite(c.b) && isfinite(c.a) &&
         c.r >= 0.0f && c.r <= 1.0f && c.g >= 0.0f && c.g <= 1.0f &&
         c.b >= 0.0f && c.b <= 1.0f && c.a >= 0.0f && c.a <= 1.0f;
}

static MtFontMetrics embedded_metrics(void) {
  return (MtFontMetrics){
      .pixel_height = 11.0f,
      .ascent = 9.0f,
      .descent = -2.0f,
      .line_gap = 2.0f,
      .line_height = 13.0f,
  };
}

static void font_detach_renderer_cb(MtRenderer *renderer, void *ctx) {
  MtFont *font = ctx;
  if (!font || font->renderer != renderer)
    return;
  if (font->atlas_tex.id != 0u) {
    (void)mt_texture_release(renderer, font->atlas_tex);
    font->atlas_tex = (MtTexture){0};
  }
  font->renderer = NULL;
  font->atlas_dirty = true;
}

static void font_detach_renderer(MtFont *font) {
  if (!font || !font->renderer)
    return;
  MtRenderer *r = font->renderer;
  mt_renderer_hook_detach(r, &font->cleanup_hook);
  if (font->atlas_tex.id != 0u) {
    (void)mt_texture_release(r, font->atlas_tex);
    font->atlas_tex = (MtTexture){0};
  }
  font->renderer = NULL;
  font->atlas_dirty = true;
}

static uint32_t hash_codepoint(uint32_t cp) {
  uint32_t x = cp ^ 0x9E3779B9u;
  x ^= x >> 16u;
  x *= 0x7FEB352Du;
  x ^= x >> 15u;
  x *= 0x846CA68Bu;
  x ^= x >> 16u;
  return x;
}

static FontGlyph *glyph_table_find(FontGlyph *table, size_t cap, uint32_t cp) {
  if (!table || cap == 0u)
    return NULL;
  const size_t mask = cap - 1u;
  size_t idx = (size_t)hash_codepoint(cp) & mask;
  for (size_t probe = 0; probe < cap; ++probe) {
    FontGlyph *slot = &table[idx];
    if (!slot->occupied)
      return NULL;
    if (slot->codepoint == cp)
      return slot;
    idx = (idx + 1u) & mask;
  }
  return NULL;
}

static bool glyph_table_grow(MtFont *font) {
  if (font->glyph_cap > SIZE_MAX / 2u)
    return false;
  const size_t new_cap =
      font->glyph_cap ? font->glyph_cap * 2u : (size_t)FONT_GLYPH_INIT_CAP;
  FontGlyph *fresh = calloc(new_cap, sizeof(*fresh));
  if (!fresh)
    return false;
  const size_t mask = new_cap - 1u;
  for (size_t i = 0; i < font->glyph_cap; ++i) {
    if (!font->glyphs[i].occupied)
      continue;
    size_t idx = (size_t)hash_codepoint(font->glyphs[i].codepoint) & mask;
    while (fresh[idx].occupied)
      idx = (idx + 1u) & mask;
    fresh[idx] = font->glyphs[i];
  }
  free(font->glyphs);
  font->glyphs = fresh;
  font->glyph_cap = new_cap;
  return true;
}

static FontGlyph *glyph_table_insert(MtFont *font, const FontGlyph *entry) {
  if (font->glyph_cap == 0u ||
      (font->glyph_count + 1u) * 10u >= font->glyph_cap * 7u) {
    if (!glyph_table_grow(font))
      return NULL;
  }
  const size_t mask = font->glyph_cap - 1u;
  size_t idx = (size_t)hash_codepoint(entry->codepoint) & mask;
  while (font->glyphs[idx].occupied &&
         font->glyphs[idx].codepoint != entry->codepoint)
    idx = (idx + 1u) & mask;
  if (!font->glyphs[idx].occupied)
    ++font->glyph_count;
  font->glyphs[idx] = *entry;
  font->glyphs[idx].occupied = 1u;
  return &font->glyphs[idx];
}

static void fill_white_transparent(uint8_t *rgba, size_t pixels) {
  for (size_t i = 0; i < pixels; ++i) {
    rgba[i * 4u + 0u] = 255u;
    rgba[i * 4u + 1u] = 255u;
    rgba[i * 4u + 2u] = 255u;
    rgba[i * 4u + 3u] = 0u;
  }
}

static bool atlas_init(MtFont *font) {
  if (font->atlas_rgba)
    return true;
  const size_t pixels =
      (size_t)FONT_ATLAS_INIT_DIM * (size_t)FONT_ATLAS_INIT_DIM;
  uint8_t *buf = malloc(pixels * 4u);
  if (!buf)
    return false;
  fill_white_transparent(buf, pixels);
  font->atlas_rgba = buf;
  font->atlas_w = FONT_ATLAS_INIT_DIM;
  font->atlas_h = FONT_ATLAS_INIT_DIM;
  font->cursor_x = 1u;
  font->cursor_y = 1u;
  font->shelf_h = 0u;
  font->atlas_dirty = true;
  return true;
}

static bool atlas_grow(MtFont *font) {
  if (font->atlas_w >= (uint32_t)FONT_ATLAS_MAX_DIM ||
      font->atlas_h >= (uint32_t)FONT_ATLAS_MAX_DIM)
    return false;
  const uint32_t new_w = font->atlas_w * 2u;
  const uint32_t new_h = font->atlas_h * 2u;
  const size_t pixels = (size_t)new_w * (size_t)new_h;
  uint8_t *buf = malloc(pixels * 4u);
  if (!buf)
    return false;
  fill_white_transparent(buf, pixels);
  for (uint32_t y = 0; y < font->atlas_h; ++y) {
    const size_t src_off = (size_t)y * (size_t)font->atlas_w * 4u;
    const size_t dst_off = (size_t)y * (size_t)new_w * 4u;
    copy_u8(buf + dst_off, font->atlas_rgba + src_off,
            (size_t)font->atlas_w * 4u);
  }
  free(font->atlas_rgba);
  font->atlas_rgba = buf;
  // Continue shelves right below the previously packed area so existing
  // glyph (atlas_x, atlas_y) coordinates remain valid.
  font->cursor_x = 1u;
  font->cursor_y = font->atlas_h;
  font->shelf_h = 0u;
  font->atlas_w = new_w;
  font->atlas_h = new_h;
  font->atlas_dirty = true;
  return true;
}

typedef struct {
  uint32_t bw;
  uint32_t bh;
} AtlasRectReq;

typedef struct {
  uint16_t x;
  uint16_t y;
} AtlasSlot;

static bool atlas_alloc(MtFont *font, AtlasRectReq req, AtlasSlot *out) {
  if (!atlas_init(font))
    return false;
  if (req.bw + 2u > (uint32_t)FONT_ATLAS_MAX_DIM ||
      req.bh + 2u > (uint32_t)FONT_ATLAS_MAX_DIM)
    return false;

  for (;;) {
    if (font->cursor_x + req.bw + 1u > font->atlas_w) {
      font->cursor_x = 1u;
      font->cursor_y += font->shelf_h + 1u;
      font->shelf_h = 0u;
    }
    if (font->cursor_y + req.bh + 1u <= font->atlas_h &&
        font->cursor_x + req.bw + 1u <= font->atlas_w) {
      out->x = (uint16_t)font->cursor_x;
      out->y = (uint16_t)font->cursor_y;
      font->cursor_x += req.bw + 1u;
      if (req.bh > font->shelf_h)
        font->shelf_h = req.bh;
      font->atlas_dirty = true;
      return true;
    }
    if (!atlas_grow(font))
      return false;
  }
}

typedef struct {
  int glyph_index;
  bool is_fallback;
  bool synthetic;
} ResolvedGlyph;

static ResolvedGlyph resolve_glyph(const MtFont *font, uint32_t cp) {
  if (cp <= 0x10FFFFu) {
    const int gid = stbtt_FindGlyphIndex(&font->info, (int)cp);
    if (gid != 0)
      return (ResolvedGlyph){.glyph_index = gid, .is_fallback = false};
  }
  if (cp == ' ' || cp == '\t') {
    const int space_gid = stbtt_FindGlyphIndex(&font->info, ' ');
    return (ResolvedGlyph){.glyph_index = space_gid,
                           .is_fallback = false,
                           .synthetic = (space_gid == 0)};
  }
  const int fffd = stbtt_FindGlyphIndex(&font->info, 0xFFFD);
  if (fffd != 0 && !stbtt_IsGlyphEmpty(&font->info, fffd))
    return (ResolvedGlyph){.glyph_index = fffd, .is_fallback = true};
  if (!stbtt_IsGlyphEmpty(&font->info, 0))
    return (ResolvedGlyph){.glyph_index = 0, .is_fallback = true};
  const int qmark = stbtt_FindGlyphIndex(&font->info, '?');
  if (qmark != 0 && !stbtt_IsGlyphEmpty(&font->info, qmark))
    return (ResolvedGlyph){.glyph_index = qmark, .is_fallback = true};
  return (ResolvedGlyph){
      .glyph_index = -1, .is_fallback = true, .synthetic = true};
}

static AtlasRectReq synthetic_box_dims(float pixel_height) {
  const float wf = roundf(pixel_height * 0.55f);
  const float hf = roundf(pixel_height * 0.75f);
  const uint32_t w = wf < 4.0f ? 4u : (uint32_t)wf;
  const uint32_t h = hf < 6.0f ? 6u : (uint32_t)hf;
  return (AtlasRectReq){.bw = w > 240u ? 240u : w, .bh = h > 240u ? 240u : h};
}

static void blit_synthetic_box(MtFont *font, AtlasSlot slot, AtlasRectReq dim) {
  uint32_t border = (uint32_t)roundf(font->metrics.pixel_height * 0.1f);
  if (border < 1u)
    border = 1u;
  if (border * 2u >= dim.bw)
    border = 1u;
  if (border * 2u >= dim.bh)
    border = 1u;
  for (uint32_t y = 0; y < dim.bh; ++y) {
    for (uint32_t x = 0; x < dim.bw; ++x) {
      const bool edge = x < border || x >= dim.bw - border || y < border ||
                        y >= dim.bh - border;
      const size_t dst = ((size_t)(slot.y + y) * (size_t)font->atlas_w +
                          (size_t)(slot.x + x)) *
                         4u;
      font->atlas_rgba[dst + 0u] = 255u;
      font->atlas_rgba[dst + 1u] = 255u;
      font->atlas_rgba[dst + 2u] = 255u;
      font->atlas_rgba[dst + 3u] = edge ? 255u : 0u;
    }
  }
}

static float glyph_advance_only(const MtFont *font, uint32_t cp, int *out_gid) {
  if (cp == '\t') {
    const float sp = glyph_advance_only(font, ' ', NULL);
    if (out_gid)
      *out_gid = 0;
    return sp * 4.0f;
  }
  const ResolvedGlyph rg = resolve_glyph(font, cp);
  if (out_gid)
    *out_gid = rg.glyph_index;
  if (rg.synthetic) {
    if (cp == ' ')
      return fmaxf(2.0f, font->metrics.pixel_height * 0.35f);
    const AtlasRectReq dim = synthetic_box_dims(font->metrics.pixel_height);
    return (float)(dim.bw + 2u);
  }
  int adv = 0;
  int lsb = 0;
  stbtt_GetGlyphHMetrics(&font->info, rg.glyph_index, &adv, &lsb);
  return (float)adv * font->ttf_scale;
}

static FontGlyph *font_cache_glyph(MtFont *font, uint32_t cp) {
  FontGlyph *cached = glyph_table_find(font->glyphs, font->glyph_cap, cp);
  if (cached)
    return cached;

  if (cp == '\t') {
    const FontGlyph entry = {
        .codepoint = cp,
        .has_bitmap = false,
        .is_fallback = false,
        .glyph_index = 0,
        .advance_x = glyph_advance_only(font, '\t', NULL),
    };
    return glyph_table_insert(font, &entry);
  }

  const ResolvedGlyph rg = resolve_glyph(font, cp);
  FontGlyph entry = {
      .codepoint = cp,
      .has_bitmap = false,
      .is_fallback = rg.is_fallback,
      .glyph_index = rg.glyph_index,
  };

  if (rg.synthetic) {
    if (cp == ' ') {
      entry.advance_x = fmaxf(2.0f, font->metrics.pixel_height * 0.35f);
      return glyph_table_insert(font, &entry);
    }
    const AtlasRectReq dim = synthetic_box_dims(font->metrics.pixel_height);
    AtlasSlot slot = {0};
    if (!atlas_alloc(font, dim, &slot))
      return NULL;
    blit_synthetic_box(font, slot, dim);
    entry.has_bitmap = true;
    entry.advance_x = (float)(dim.bw + 2u);
    entry.xoff = 1;
    entry.yoff = -(int)dim.bh;
    entry.w = (uint16_t)dim.bw;
    entry.h = (uint16_t)dim.bh;
    entry.atlas_x = slot.x;
    entry.atlas_y = slot.y;
    return glyph_table_insert(font, &entry);
  }

  int adv = 0;
  int lsb = 0;
  stbtt_GetGlyphHMetrics(&font->info, rg.glyph_index, &adv, &lsb);
  entry.advance_x = (float)adv * font->ttf_scale;

  int x0 = 0;
  int y0 = 0;
  int x1 = 0;
  int y1 = 0;
  stbtt_GetGlyphBitmapBox(&font->info, rg.glyph_index, font->ttf_scale,
                          font->ttf_scale, &x0, &y0, &x1, &y1);
  if (x1 > x0 && y1 > y0) {
    const uint32_t bw = (uint32_t)(x1 - x0);
    const uint32_t bh = (uint32_t)(y1 - y0);
    uint8_t *alpha_buf = calloc((size_t)bw * (size_t)bh, 1u);
    if (!alpha_buf)
      return NULL;
    stbtt_MakeGlyphBitmap(&font->info, alpha_buf, (int)bw, (int)bh, (int)bw,
                          font->ttf_scale, font->ttf_scale, rg.glyph_index);
    AtlasSlot slot = {0};
    if (!atlas_alloc(font, (AtlasRectReq){bw, bh}, &slot)) {
      free(alpha_buf);
      return NULL;
    }
    for (uint32_t y = 0; y < bh; ++y) {
      for (uint32_t x = 0; x < bw; ++x) {
        const size_t dst = ((size_t)(slot.y + y) * (size_t)font->atlas_w +
                            (size_t)(slot.x + x)) *
                           4u;
        font->atlas_rgba[dst + 0u] = 255u;
        font->atlas_rgba[dst + 1u] = 255u;
        font->atlas_rgba[dst + 2u] = 255u;
        font->atlas_rgba[dst + 3u] = alpha_buf[(size_t)y * (size_t)bw + x];
      }
    }
    free(alpha_buf);
    entry.has_bitmap = true;
    entry.xoff = x0;
    entry.yoff = y0;
    entry.w = (uint16_t)bw;
    entry.h = (uint16_t)bh;
    entry.atlas_x = slot.x;
    entry.atlas_y = slot.y;
  }

  return glyph_table_insert(font, &entry);
}

static MtResult font_sync_atlas_texture(MtRenderer *renderer, MtFont *font) {
  if (!font->atlas_rgba)
    return MT_SUCCESS;
  if (font->renderer == renderer && font->atlas_tex.id != 0u &&
      !font->atlas_dirty)
    return MT_SUCCESS;

  const MtImage img = {
      .rgba = font->atlas_rgba,
      .width = font->atlas_w,
      .height = font->atlas_h,
  };
  MtTexture next_tex = {0};
  const MtResult res = mt_texture_create(renderer, img, &next_tex);
  if (res != MT_SUCCESS)
    return res;

  if (font->renderer != renderer) {
    font_detach_renderer(font);
    font->renderer = renderer;
    font->cleanup_hook = (MtRendererCleanup){
        .fn = font_detach_renderer_cb,
        .ctx = font,
    };
    mt_renderer_hook_attach(renderer, &font->cleanup_hook);
  } else if (font->atlas_tex.id != 0u) {
    (void)mt_texture_release(renderer, font->atlas_tex);
  }
  font->atlas_tex = next_tex;
  font->atlas_dirty = false;
  return MT_SUCCESS;
}

MtResult mt_font_load_memory(const void *data, size_t bytes,
                             MtFontConfig config, MtFont **out) {
  const float pixel_height = config.pixel_height;
  if (!data || !out || bytes == 0u || bytes > (size_t)MT_FONT_MAX_BYTES ||
      !valid_pixel_height(pixel_height))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_memory",
                   "Invalid font buffer, size, pixel height or output");
  if (!mt_ttf_validate(data, bytes))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_memory",
                   "Invalid or corrupt TrueType font data");

  MtFont *font = calloc(1u, sizeof(*font));
  if (!font)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "font_load_memory",
                   "Cannot allocate font object");
  font->ttf_bytes = malloc(bytes);
  if (!font->ttf_bytes) {
    free(font);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "font_load_memory",
                   "Cannot copy TrueType font bytes");
  }
  copy_u8(font->ttf_bytes, (const uint8_t *)data, bytes);
  font->ttf_size = bytes;

  if (!stbtt_InitFont(&font->info, font->ttf_bytes, 0)) {
    free(font->ttf_bytes);
    free(font);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_memory",
                   "Failed to initialize TrueType font");
  }
  // Only validated kern tables are queried; disable unvalidated GPOS path.
  font->info.gpos = 0;

  font->ttf_scale = stbtt_ScaleForPixelHeight(&font->info, pixel_height);
  if (!isfinite(font->ttf_scale) || font->ttf_scale <= 0.0f) {
    free(font->ttf_bytes);
    free(font);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_memory",
                   "Invalid font scale computed from TrueType metrics");
  }

  int raw_ascent = 0;
  int raw_descent = 0;
  int raw_gap = 0;
  stbtt_GetFontVMetrics(&font->info, &raw_ascent, &raw_descent, &raw_gap);
  const float asc = (float)raw_ascent * font->ttf_scale;
  const float desc = (float)raw_descent * font->ttf_scale;
  const float gap = (float)raw_gap * font->ttf_scale;
  const float line_h = asc - desc + gap;
  if (!isfinite(asc) || !isfinite(desc) || !isfinite(gap) ||
      !isfinite(line_h) || line_h <= 0.0f) {
    free(font->ttf_bytes);
    free(font);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_memory",
                   "Invalid TrueType vertical metrics");
  }
  font->metrics = (MtFontMetrics){
      .pixel_height = pixel_height,
      .ascent = asc,
      .descent = desc,
      .line_gap = gap,
      .line_height = line_h,
  };
  *out = font;
  return MT_SUCCESS;
}

MtResult mt_font_load_file(const char *path, MtFontConfig config,
                           MtFont **out) {
  if (!path || !*path || !out || !valid_pixel_height(config.pixel_height))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_file",
                   "Invalid font path, pixel height or output");

  FILE *fp = fopen(path, "rb");
  if (!fp)
    return MT_FAIL(NULL, MT_ERROR_IO, "ui", "font_load_file",
                   "Cannot open font file");

  uint8_t *buf = NULL;
  size_t len = 0u;
  size_t cap = 0u;
  uint8_t chunk[FONT_FILE_CHUNK];
  for (;;) {
    const size_t got = fread(chunk, 1u, sizeof(chunk), fp);
    if (got > 0u) {
      if (got > (size_t)MT_FONT_MAX_BYTES - len) {
        free(buf);
        fclose(fp);
        return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_file",
                       "Font file exceeds maximum allowed size");
      }
      if (len + got > cap) {
        size_t next = cap ? cap * 2u : (size_t)FONT_FILE_CHUNK;
        while (next < len + got)
          next = next > (size_t)MT_FONT_MAX_BYTES / 2u
                     ? (size_t)MT_FONT_MAX_BYTES
                     : next * 2u;
        uint8_t *grown = realloc(buf, next);
        if (!grown) {
          free(buf);
          fclose(fp);
          return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "font_load_file",
                         "Cannot allocate font file buffer");
        }
        buf = grown;
        cap = next;
      }
      copy_u8(buf + len, chunk, got);
      len += got;
    }
    if (got < sizeof(chunk)) {
      if (ferror(fp)) {
        free(buf);
        fclose(fp);
        return MT_FAIL(NULL, MT_ERROR_IO, "ui", "font_load_file",
                       "Failed while reading font file");
      }
      break;
    }
  }
  fclose(fp);

  if (len == 0u) {
    free(buf);
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_load_file",
                   "Font file is empty");
  }
  const MtResult res = mt_font_load_memory(buf, len, config, out);
  free(buf);
  return res;
}

void mt_font_destroy(MtFont *font) {
  if (!font)
    return;
  font_detach_renderer(font);
  free(font->atlas_rgba);
  free(font->glyphs);
  free(font->ttf_bytes);
  free(font);
}

MtResult mt_font_metrics(const MtFont *font, MtFontMetrics *out) {
  if (!out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_metrics",
                   "Missing output pointer");
  *out = font ? font->metrics : embedded_metrics();
  return MT_SUCCESS;
}

bool mt_font_has_glyph(const MtFont *font, uint32_t codepoint) {
  if (!font)
    return mt_ui_embedded_has_glyph(codepoint);
  if (codepoint > 0x10FFFFu)
    return false;
  return stbtt_FindGlyphIndex(&font->info, (int)codepoint) != 0;
}

typedef struct {
  int prev;
  int cur;
} GlyphPair;

static float pair_kerning(const MtFont *font, GlyphPair pair) {
  if (pair.prev <= 0 || pair.cur <= 0)
    return 0.0f;
  const int kern = stbtt_GetGlyphKernAdvance(&font->info, pair.prev, pair.cur);
  return (float)kern * font->ttf_scale;
}

MtResult mt_font_measure(const MtFont *font, float scale, const char *utf8,
                         MtVec2 *out) {
  if (!utf8 || !out || !isfinite(scale) || scale <= 0.0f)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_measure",
                   "Invalid font measure arguments");
  if (!font)
    return mt_ui_text_measure(utf8, scale, out);
  if (!*utf8) {
    *out = (MtVec2){0.0f, 0.0f};
    return MT_SUCCESS;
  }

  float cur_w = 0.0f;
  float max_w = 0.0f;
  size_t lines = 1u;
  int prev_gid = -1;
  const char *cursor = utf8;
  while (*cursor) {
    uint32_t cp = 0u;
    if (!mt_ui_decode_utf8(&cursor, &cp))
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_measure",
                     "Invalid UTF-8 byte sequence");
    if (cp == '\r')
      continue;
    if (cp == '\n') {
      if (cur_w > max_w)
        max_w = cur_w;
      cur_w = 0.0f;
      prev_gid = -1;
      ++lines;
      continue;
    }
    int cur_gid = -1;
    const float adv = glyph_advance_only(font, cp, &cur_gid);
    cur_w += pair_kerning(font, (GlyphPair){prev_gid, cur_gid}) + adv;
    prev_gid = cur_gid;
  }
  if (cur_w > max_w)
    max_w = cur_w;

  const float line_span = fmaxf(font->metrics.ascent - font->metrics.descent,
                                font->metrics.pixel_height);
  const float w = max_w * scale;
  const float h =
      ((float)(lines - 1u) * font->metrics.line_height + line_span) * scale;
  if (!isfinite(w) || !isfinite(h))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "font_measure",
                   "Measured text size overflow");
  *out = (MtVec2){w, h};
  return MT_SUCCESS;
}

MtResult mt_ui_draw_text(MtRenderer *renderer, MtFont *font, MtVec2 position,
                         float scale, const char *utf8, MtColor color) {
  if (!renderer || !utf8 || !isfinite(position.x) || !isfinite(position.y) ||
      !isfinite(scale) || scale <= 0.0f || !valid_color(color))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "draw_text",
                   "Invalid renderer, position, scale, color or text");
  if (!font)
    return mt_ui_text(renderer, position, scale, utf8, color);

  // Pass 1: validate entire UTF-8 string before mutating font cache or queue.
  const char *check = utf8;
  while (*check) {
    uint32_t cp = 0u;
    if (!mt_ui_decode_utf8(&check, &cp))
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "draw_text",
                     "Invalid UTF-8 byte sequence");
  }
  if (!*utf8)
    return MT_SUCCESS;

  // Pass 2: ensure all glyphs are cached and count visible quads.
  size_t quad_count = 0u;
  const char *cursor = utf8;
  while (*cursor) {
    uint32_t cp = 0u;
    mt_ui_decode_utf8(&cursor, &cp);
    if (cp == '\n' || cp == '\r')
      continue;
    FontGlyph *g = font_cache_glyph(font, cp);
    if (!g)
      return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "draw_text",
                     "Glyph atlas capacity or memory exhausted");
    if (g->has_bitmap)
      ++quad_count;
  }
  if (quad_count == 0u)
    return MT_SUCCESS;

  const MtResult sync_res = font_sync_atlas_texture(renderer, font);
  if (sync_res != MT_SUCCESS)
    return sync_res;

  MtSpriteRegion *quads = calloc(quad_count, sizeof(*quads));
  if (!quads)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "draw_text",
                   "Cannot allocate glyph quad array");

  const float inv_w = 1.0f / (float)font->atlas_w;
  const float inv_h = 1.0f / (float)font->atlas_h;
  float pen_x = position.x;
  float baseline_y = position.y + font->metrics.ascent * scale;
  int prev_gid = -1;
  size_t written = 0u;
  cursor = utf8;
  while (*cursor) {
    uint32_t cp = 0u;
    mt_ui_decode_utf8(&cursor, &cp);
    if (cp == '\r')
      continue;
    if (cp == '\n') {
      pen_x = position.x;
      baseline_y += font->metrics.line_height * scale;
      prev_gid = -1;
      continue;
    }
    const FontGlyph *g = glyph_table_find(font->glyphs, font->glyph_cap, cp);
    if (!g)
      continue;
    pen_x += pair_kerning(font, (GlyphPair){prev_gid, g->glyph_index}) * scale;
    if (g->has_bitmap) {
      const float gw = (float)g->w * scale;
      const float gh = (float)g->h * scale;
      const float gx = pen_x + (float)g->xoff * scale;
      const float gy = baseline_y + (float)g->yoff * scale;
      quads[written++] = (MtSpriteRegion){
          .texture = font->atlas_tex,
          .center = {gx + gw * 0.5f, gy + gh * 0.5f},
          .size = {gw, gh},
          .uv_min = {(float)g->atlas_x * inv_w, (float)g->atlas_y * inv_h},
          .uv_max = {(float)(g->atlas_x + g->w) * inv_w,
                     (float)(g->atlas_y + g->h) * inv_h},
          .tint = color,
          .radians = 0.0f,
          .screen_space = true,
          .filter = MT_FILTER_LINEAR,
          .blend = MT_BLEND_ALPHA,
      };
    }
    pen_x += g->advance_x * scale;
    prev_gid = g->glyph_index;
  }

  const MtResult draw_res = mt_renderer_sprite_regions(
      renderer, (MtCamera2){.zoom = 1.0f}, quads, written);
  free(quads);
  return draw_res;
}

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} FontWrapBuf;

static bool font_wrap_append(FontWrapBuf *b, const char *src, size_t n) {
  if (n == 0u)
    return true;
  if (n > SIZE_MAX - b->len - 1u)
    return false;
  const size_t need = b->len + n + 1u;
  if (need > b->cap) {
    size_t next = b->cap ? b->cap : 128u;
    while (next < need)
      next = next > SIZE_MAX / 2u ? need : next * 2u;
    char *grown = realloc(b->data, next);
    if (!grown)
      return false;
    b->data = grown;
    b->cap = next;
  }
  copy_chars(b->data + b->len, src, n);
  b->len += n;
  b->data[b->len] = '\0';
  return true;
}

typedef struct {
  const char *start;
  const char *end;
} StrSpan;

typedef struct {
  size_t line_start;
  float max_w;
  float scale;
} EllipsisCtx;

static float measure_span_width(const MtFont *font, float scale, StrSpan span) {
  float w = 0.0f;
  int prev_gid = -1;
  const char *p = span.start;
  while (p < span.end) {
    uint32_t cp = 0u;
    mt_ui_decode_utf8(&p, &cp);
    int cur_gid = -1;
    const float adv = glyph_advance_only(font, cp, &cur_gid);
    w += (pair_kerning(font, (GlyphPair){prev_gid, cur_gid}) + adv) * scale;
    prev_gid = cur_gid;
  }
  return w;
}

static bool append_ellipsis_line(FontWrapBuf *b, const MtFont *font,
                                 EllipsisCtx ctx) {
  const char *ell = "...";
  size_t ell_len = 3u;
  float ell_w =
      measure_span_width(font, ctx.scale, (StrSpan){ell, ell + ell_len});
  if (ell_w > ctx.max_w) {
    ell = ".";
    ell_len = 1u;
    ell_w = measure_span_width(font, ctx.scale, (StrSpan){ell, ell + ell_len});
  }
  const float keep_budget = ctx.max_w - ell_w;
  const char *p = b->data + ctx.line_start;
  const char *end = b->data + b->len;
  const char *keep_end = p;
  float acc = 0.0f;
  int prev_gid = -1;
  while (p < end) {
    const char *next = p;
    uint32_t cp = 0u;
    mt_ui_decode_utf8(&next, &cp);
    int cur_gid = -1;
    const float adv = glyph_advance_only(font, cp, &cur_gid);
    const float step =
        (pair_kerning(font, (GlyphPair){prev_gid, cur_gid}) + adv) * ctx.scale;
    if (acc + step > keep_budget)
      break;
    acc += step;
    prev_gid = cur_gid;
    keep_end = next;
    p = next;
  }
  b->len = ctx.line_start + (size_t)(keep_end - (b->data + ctx.line_start));
  if (b->data)
    b->data[b->len] = '\0';
  return font_wrap_append(b, ell, ell_len);
}

MtResult mt_ui_draw_text_wrapped(MtRenderer *renderer, MtFont *font,
                                 MtRect bounds, float scale, const char *utf8,
                                 MtColor color) {
  if (!renderer || !utf8 || !isfinite(bounds.x) || !isfinite(bounds.y) ||
      !isfinite(bounds.width) || !isfinite(bounds.height) ||
      bounds.width <= 0.0f || bounds.height <= 0.0f || !isfinite(scale) ||
      scale <= 0.0f || !valid_color(color))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "draw_text_wrapped",
                   "Invalid renderer, bounds, scale, color or text");
  if (!font)
    return mt_ui_text_wrapped(renderer, bounds, scale, utf8, color);

  const char *check = utf8;
  while (*check) {
    uint32_t cp = 0u;
    if (!mt_ui_decode_utf8(&check, &cp))
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "draw_text_wrapped",
                     "Invalid UTF-8 byte sequence");
  }
  const float line_span = fmaxf(font->metrics.ascent - font->metrics.descent,
                                font->metrics.pixel_height) *
                          scale;
  const float line_step = font->metrics.line_height * scale;
  if (!isfinite(line_span) || !isfinite(line_step) || bounds.height < line_span)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "draw_text_wrapped",
                   "Bounds height too small for a single text line");
  if (!*utf8)
    return MT_SUCCESS;

  const double extra_d =
      floor(((double)bounds.height - (double)line_span) / (double)line_step);
  const size_t max_lines = 1u + (extra_d > 0.0 ? (size_t)extra_d : 0u);
  const float space_w = glyph_advance_only(font, ' ', NULL) * scale;

  FontWrapBuf buf = {0};
  size_t line_count = 1u;
  size_t line_start = 0u;
  float cur_w = 0.0f;
  bool pending_space = false;
  bool truncated = false;
  bool ok = font_wrap_append(&buf, "", 0u);
  if (ok && !buf.data) {
    buf.data = calloc(1u, 1u);
    ok = (buf.data != NULL);
    buf.cap = ok ? 1u : 0u;
  }

  const char *p = utf8;
  while (ok && *p) {
    if (*p == '\r') {
      ++p;
      continue;
    }
    if (*p == '\n') {
      ++p;
      pending_space = false;
      const char *rest = p;
      while (*rest == '\r')
        ++rest;
      if (line_count >= max_lines) {
        if (*rest != '\0') {
          ok = append_ellipsis_line(
              &buf, font, (EllipsisCtx){line_start, bounds.width, scale});
          truncated = true;
        }
        break;
      }
      ok = font_wrap_append(&buf, "\n", 1u);
      ++line_count;
      line_start = buf.len;
      cur_w = 0.0f;
      continue;
    }
    if (*p == ' ' || *p == '\t') {
      while (*p == ' ' || *p == '\t')
        ++p;
      if (cur_w > 0.0f)
        pending_space = true;
      continue;
    }

    const char *wstart = p;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
      uint32_t cp = 0u;
      mt_ui_decode_utf8(&p, &cp);
    }
    const size_t wbytes = (size_t)(p - wstart);
    const float ww = measure_span_width(font, scale, (StrSpan){wstart, p});

    if (ww <= bounds.width) {
      if (cur_w == 0.0f) {
        ok = font_wrap_append(&buf, wstart, wbytes);
        cur_w = ww;
      } else if (pending_space && cur_w + space_w + ww <= bounds.width) {
        ok = font_wrap_append(&buf, " ", 1u) &&
             font_wrap_append(&buf, wstart, wbytes);
        cur_w += space_w + ww;
      } else if (!pending_space && cur_w + ww <= bounds.width) {
        ok = font_wrap_append(&buf, wstart, wbytes);
        cur_w += ww;
      } else {
        if (line_count >= max_lines) {
          ok = append_ellipsis_line(
              &buf, font, (EllipsisCtx){line_start, bounds.width, scale});
          truncated = true;
          break;
        }
        ok = font_wrap_append(&buf, "\n", 1u) &&
             font_wrap_append(&buf, wstart, wbytes);
        ++line_count;
        line_start = buf.len - wbytes;
        cur_w = ww;
      }
      pending_space = false;
      continue;
    }

    if (cur_w > 0.0f) {
      if (line_count >= max_lines) {
        ok = append_ellipsis_line(
            &buf, font, (EllipsisCtx){line_start, bounds.width, scale});
        truncated = true;
        break;
      }
      ok = font_wrap_append(&buf, "\n", 1u);
      ++line_count;
      line_start = buf.len;
      cur_w = 0.0f;
    }
    pending_space = false;

    const char *wp = wstart;
    while (ok && wp < p) {
      const char *cp_start = wp;
      uint32_t cp = 0u;
      mt_ui_decode_utf8(&wp, &cp);
      const float cw = glyph_advance_only(font, cp, NULL) * scale;
      if (cur_w > 0.0f && cur_w + cw > bounds.width) {
        if (line_count >= max_lines) {
          ok = append_ellipsis_line(
              &buf, font, (EllipsisCtx){line_start, bounds.width, scale});
          truncated = true;
          break;
        }
        ok = font_wrap_append(&buf, "\n", 1u);
        ++line_count;
        line_start = buf.len;
        cur_w = 0.0f;
      }
      if (!ok)
        break;
      ok = font_wrap_append(&buf, cp_start, (size_t)(wp - cp_start));
      cur_w += cw;
    }
    if (truncated)
      break;
  }

  if (!ok) {
    free(buf.data);
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "ui", "draw_text_wrapped",
                   "Cannot allocate wrapped text buffer");
  }
  const MtResult res = mt_ui_draw_text(
      renderer, font, (MtVec2){bounds.x, bounds.y}, scale, buf.data, color);
  free(buf.data);
  return res;
}
#endif
