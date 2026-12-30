#include <ctype.h>
#include <math.h>
#include <mathot/soft2d.h>
#include <stdlib.h>

struct MtSoft2D {
  uint32_t width;
  uint32_t height;
  uint32_t draw_calls;
  uint8_t *pixels;
};

static inline uint8_t clamp_u8(int v) {
  if (v < 0)
    return 0;
  if (v > 255)
    return 255;
  return (uint8_t)v;
}

static inline bool valid_blend(MtSoft2DBlend mode) {
  return mode == MT_SOFT2D_BLEND_ALPHA || mode == MT_SOFT2D_BLEND_ADDITIVE ||
         mode == MT_SOFT2D_BLEND_MULTIPLY;
}

static inline int clamp_coord_lo(const uint32_t *limit_ptr, float v) {
  const uint32_t limit = *limit_ptr;
  if (v <= 0.0f)
    return 0;
  const float max_f = (float)limit;
  if (v >= max_f)
    return (int)limit;
  return (int)floorf(v);
}

static inline int clamp_coord_hi(const uint32_t *limit_ptr, float v) {
  const uint32_t limit = *limit_ptr;
  if (v <= 0.0f)
    return 0;
  const float max_f = (float)limit;
  if (v >= max_f)
    return (int)limit;
  return (int)ceilf(v);
}

static bool clip_line_to_fb(const MtSoft2D *fb, MtVec2 *a, MtVec2 *b) {
  const float min_x = -0.5f;
  const float min_y = -0.5f;
  const float max_x = (float)fb->width - 0.5f;
  const float max_y = (float)fb->height - 0.5f;
  const float dx = b->x - a->x;
  const float dy = b->y - a->y;
  const float p[4] = {-dx, dx, -dy, dy};
  const float q[4] = {a->x - min_x, max_x - a->x, a->y - min_y, max_y - a->y};
  float t0 = 0.0f;
  float t1 = 1.0f;
  for (int i = 0; i < 4; ++i) {
    if (p[i] == 0.0f) {
      if (q[i] < 0.0f)
        return false;
    } else {
      const float r = q[i] / p[i];
      if (p[i] < 0.0f) {
        if (r > t1)
          return false;
        if (r > t0)
          t0 = r;
      } else {
        if (r < t0)
          return false;
        if (r < t1)
          t1 = r;
      }
    }
  }
  const MtVec2 na = {a->x + t0 * dx, a->y + t0 * dy};
  const MtVec2 nb = {a->x + t1 * dx, a->y + t1 * dy};
  *a = na;
  *b = nb;
  return true;
}

static inline void blend_pixel(uint8_t *dst, MtSoft2DColor src,
                               MtSoft2DBlend mode) {
  if (src.a == 0)
    return;
  if (mode == MT_SOFT2D_BLEND_ADDITIVE) {
    const int a = src.a;
    dst[0] = clamp_u8(dst[0] + (src.r * a) / 255);
    dst[1] = clamp_u8(dst[1] + (src.g * a) / 255);
    dst[2] = clamp_u8(dst[2] + (src.b * a) / 255);
    dst[3] = 255;
    return;
  }
  if (mode == MT_SOFT2D_BLEND_MULTIPLY) {
    dst[0] = (uint8_t)((dst[0] * src.r) / 255);
    dst[1] = (uint8_t)((dst[1] * src.g) / 255);
    dst[2] = (uint8_t)((dst[2] * src.b) / 255);
    return;
  }
  if (src.a == 255) {
    dst[0] = src.r;
    dst[1] = src.g;
    dst[2] = src.b;
    dst[3] = 255;
    return;
  }
  const int a = src.a;
  const int inv = 255 - a;
  dst[0] = (uint8_t)((src.r * a + dst[0] * inv) / 255);
  dst[1] = (uint8_t)((src.g * a + dst[1] * inv) / 255);
  dst[2] = (uint8_t)((src.b * a + dst[2] * inv) / 255);
  dst[3] = 255;
}

static inline void put_pixel(MtSoft2D *fb, int x, int y, MtSoft2DColor c,
                             MtSoft2DBlend mode) {
  if (x < 0 || y < 0 || (uint32_t)x >= fb->width || (uint32_t)y >= fb->height)
    return;
  const size_t idx = ((size_t)(uint32_t)y * fb->width + (uint32_t)x) * 4U;
  blend_pixel(fb->pixels + idx, c, mode);
}

MtResult mt_soft2d_create(uint32_t width, uint32_t height, MtSoft2D **out) {
  if (!out || width == 0 || height == 0 || width > 4096 || height > 4096)
    return MT_ERROR_INVALID_ARGUMENT;
  MtSoft2D *fb = calloc(1, sizeof(*fb));
  if (!fb)
    return MT_ERROR_OUT_OF_MEMORY;
  const size_t bytes = (size_t)width * (size_t)height * 4U;
  fb->pixels = calloc(1, bytes);
  if (!fb->pixels) {
    free(fb);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  fb->width = width;
  fb->height = height;
  *out = fb;
  return MT_SUCCESS;
}

void mt_soft2d_destroy(MtSoft2D *fb) {
  if (!fb)
    return;
  free(fb->pixels);
  free(fb);
}

MtResult mt_soft2d_clear(MtSoft2D *fb, MtSoft2DColor color) {
  if (!fb)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t count = (size_t)fb->width * (size_t)fb->height;
  uint8_t *p = fb->pixels;
  for (size_t i = 0; i < count; ++i) {
    p[0] = color.r;
    p[1] = color.g;
    p[2] = color.b;
    p[3] = color.a;
    p += 4;
  }
  fb->draw_calls = 0;
  return MT_SUCCESS;
}

MtResult mt_soft2d_fill_rect(MtSoft2D *fb, MtVec2 pos, MtVec2 size,
                             MtSoft2DColor color, MtSoft2DBlend blend) {
  if (!fb || !valid_blend(blend) || !isfinite(pos.x) || !isfinite(pos.y) ||
      !isfinite(size.x) || !isfinite(size.y) || size.x < 0.0f ||
      size.y < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const int x0 = clamp_coord_lo(&fb->width, pos.x);
  const int y0 = clamp_coord_lo(&fb->height, pos.y);
  const int x1 = clamp_coord_hi(&fb->width, pos.x + size.x);
  const int y1 = clamp_coord_hi(&fb->height, pos.y + size.y);
  for (int py = y0; py < y1; ++py) {
    uint8_t *row =
        fb->pixels + ((size_t)(uint32_t)py * fb->width + (uint32_t)x0) * 4U;
    for (int px = x0; px < x1; ++px) {
      blend_pixel(row, color, blend);
      row += 4;
    }
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

MtResult mt_soft2d_stroke_rect(MtSoft2D *fb, MtVec2 pos, MtVec2 size,
                               MtSoft2DColor color) {
  if (!fb || !isfinite(pos.x) || !isfinite(pos.y) || !isfinite(size.x) ||
      !isfinite(size.y) || size.x < 0.0f || size.y < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (size.x == 0.0f || size.y == 0.0f) {
    ++fb->draw_calls;
    return MT_SUCCESS;
  }
  const MtResult r1 = mt_soft2d_fill_rect(fb, pos, (MtVec2){size.x, 1.0f},
                                          color, MT_SOFT2D_BLEND_ALPHA);
  const MtResult r2 =
      mt_soft2d_fill_rect(fb, (MtVec2){pos.x, pos.y + size.y - 1.0f},
                          (MtVec2){size.x, 1.0f}, color, MT_SOFT2D_BLEND_ALPHA);
  const MtResult r3 = mt_soft2d_fill_rect(fb, pos, (MtVec2){1.0f, size.y},
                                          color, MT_SOFT2D_BLEND_ALPHA);
  const MtResult r4 =
      mt_soft2d_fill_rect(fb, (MtVec2){pos.x + size.x - 1.0f, pos.y},
                          (MtVec2){1.0f, size.y}, color, MT_SOFT2D_BLEND_ALPHA);
  return (r1 == MT_SUCCESS && r2 == MT_SUCCESS && r3 == MT_SUCCESS &&
          r4 == MT_SUCCESS)
             ? MT_SUCCESS
             : MT_ERROR_INVALID_ARGUMENT;
}

MtResult mt_soft2d_fill_circle(MtSoft2D *fb, MtVec2 center, float radius,
                               MtSoft2DColor color, MtSoft2DBlend blend) {
  if (!fb || !valid_blend(blend) || !isfinite(center.x) ||
      !isfinite(center.y) || !isfinite(radius) || radius < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float r2 = radius * radius;
  const int x0 = clamp_coord_lo(&fb->width, center.x - radius);
  const int y0 = clamp_coord_lo(&fb->height, center.y - radius);
  const int x1 = clamp_coord_hi(&fb->width, center.x + radius);
  const int y1 = clamp_coord_hi(&fb->height, center.y + radius);
  for (int py = y0; py < y1; ++py) {
    const float dy = ((float)py + 0.5f) - center.y;
    for (int px = x0; px < x1; ++px) {
      const float dx = ((float)px + 0.5f) - center.x;
      if (dx * dx + dy * dy <= r2) {
        put_pixel(fb, px, py, color, blend);
      }
    }
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

MtResult mt_soft2d_draw_line(MtSoft2D *fb, MtVec2 start, MtVec2 end,
                             MtSoft2DColor color) {
  if (!fb || !isfinite(start.x) || !isfinite(start.y) || !isfinite(end.x) ||
      !isfinite(end.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 a = start;
  MtVec2 b = end;
  if (!clip_line_to_fb(fb, &a, &b)) {
    ++fb->draw_calls;
    return MT_SUCCESS;
  }
  int x0 = (int)lroundf(a.x);
  int y0 = (int)lroundf(a.y);
  const int x1 = (int)lroundf(b.x);
  const int y1 = (int)lroundf(b.y);
  const int dx = abs(x1 - x0);
  const int sx = x0 < x1 ? 1 : -1;
  const int dy = -abs(y1 - y0);
  const int sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    put_pixel(fb, x0, y0, color, MT_SOFT2D_BLEND_ALPHA);
    if (x0 == x1 && y0 == y1)
      break;
    const int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

MtResult mt_soft2d_blit_rgba(MtSoft2D *fb, MtSoft2DBlit blit) {
  if (!fb || !blit.src_rgba || !valid_blend(blit.blend) || blit.src_w == 0 ||
      blit.src_h == 0 || !isfinite(blit.dst_pos.x) ||
      !isfinite(blit.dst_pos.y) || !isfinite(blit.dst_size.x) ||
      !isfinite(blit.dst_size.y) || blit.dst_size.x <= 0.0f ||
      blit.dst_size.y <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const int x0 = clamp_coord_lo(&fb->width, blit.dst_pos.x);
  const int y0 = clamp_coord_lo(&fb->height, blit.dst_pos.y);
  const int x1 = clamp_coord_hi(&fb->width, blit.dst_pos.x + blit.dst_size.x);
  const int y1 = clamp_coord_hi(&fb->height, blit.dst_pos.y + blit.dst_size.y);
  for (int py = y0; py < y1; ++py) {
    float v = (((float)py + 0.5f) - blit.dst_pos.y) / blit.dst_size.y;
    if (v < 0.0f)
      v = 0.0f;
    else if (v > 1.0f)
      v = 1.0f;
    uint32_t sy = (uint32_t)(v * (float)blit.src_h);
    if (sy >= blit.src_h)
      sy = blit.src_h - 1U;
    for (int px = x0; px < x1; ++px) {
      float u = (((float)px + 0.5f) - blit.dst_pos.x) / blit.dst_size.x;
      if (u < 0.0f)
        u = 0.0f;
      else if (u > 1.0f)
        u = 1.0f;
      uint32_t sx = (uint32_t)(u * (float)blit.src_w);
      if (sx >= blit.src_w)
        sx = blit.src_w - 1U;
      const uint8_t *sp = blit.src_rgba + ((size_t)sy * blit.src_w + sx) * 4U;
      const MtSoft2DColor c = {
          .r = (uint8_t)((sp[0] * blit.tint.r) / 255),
          .g = (uint8_t)((sp[1] * blit.tint.g) / 255),
          .b = (uint8_t)((sp[2] * blit.tint.b) / 255),
          .a = (uint8_t)((sp[3] * blit.tint.a) / 255),
      };
      put_pixel(fb, px, py, c, blit.blend);
    }
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

static const uint8_t *glyph_rows(char ch) {
  static const uint8_t kBlank[7] = {0, 0, 0, 0, 0, 0, 0};
  static const uint8_t kDigits[10][7] = {
      {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14},
      {14, 17, 1, 6, 8, 16, 31},    {30, 1, 1, 14, 1, 1, 30},
      {2, 6, 10, 18, 31, 2, 2},     {31, 16, 30, 1, 1, 17, 14},
      {14, 16, 30, 17, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
      {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12},
  };
  static const uint8_t kLetters[26][7] = {
      {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30},
      {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
      {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
      {14, 17, 16, 23, 17, 17, 14}, {17, 17, 17, 31, 17, 17, 17},
      {14, 4, 4, 4, 4, 4, 14},      {7, 2, 2, 2, 18, 18, 12},
      {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
      {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17},
      {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
      {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
      {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},
      {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},
      {17, 17, 17, 21, 21, 27, 17}, {17, 17, 10, 4, 10, 17, 17},
      {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},
  };
  static const uint8_t kColon[7] = {0, 4, 4, 0, 4, 4, 0};
  static const uint8_t kSlash[7] = {1, 2, 2, 4, 8, 8, 16};
  static const uint8_t kDash[7] = {0, 0, 0, 31, 0, 0, 0};
  static const uint8_t kBang[7] = {4, 4, 4, 4, 4, 0, 4};
  static const uint8_t kDot[7] = {0, 0, 0, 0, 0, 0, 4};

  const int u = toupper((unsigned char)ch);
  if (u >= '0' && u <= '9')
    return kDigits[u - '0'];
  if (u >= 'A' && u <= 'Z')
    return kLetters[u - 'A'];
  if (u == ':')
    return kColon;
  if (u == '/')
    return kSlash;
  if (u == '-')
    return kDash;
  if (u == '!')
    return kBang;
  if (u == '.')
    return kDot;
  return kBlank;
}

MtResult mt_soft2d_draw_text(MtSoft2D *fb, MtVec2 pos, int scale,
                             MtSoft2DColor color, const char *text) {
  if (!fb || !text || scale <= 0 || scale > 64 || !isfinite(pos.x) ||
      !isfinite(pos.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float fb_w = (float)fb->width;
  const float fb_h = (float)fb->height;
  const float glyph_w = (float)(5 * scale);
  const float glyph_h = (float)(7 * scale);
  if (pos.y >= fb_h || pos.y + glyph_h <= 0.0f) {
    ++fb->draw_calls;
    return MT_SUCCESS;
  }
  const int base_y = (int)floorf(pos.y);
  float cx = pos.x;
  for (const char *p = text; *p; ++p) {
    if (cx >= fb_w)
      break;
    if (cx + glyph_w > 0.0f) {
      const int base_x = (int)floorf(cx);
      const uint8_t *rows = glyph_rows(*p);
      for (int ry = 0; ry < 7; ++ry) {
        for (int rx = 0; rx < 5; ++rx) {
          if ((rows[ry] >> (4 - rx)) & 1U) {
            for (int sy = 0; sy < scale; ++sy) {
              for (int sx = 0; sx < scale; ++sx) {
                put_pixel(fb, base_x + rx * scale + sx,
                          base_y + ry * scale + sy, color,
                          MT_SOFT2D_BLEND_ALPHA);
              }
            }
          }
        }
      }
    }
    cx += (float)(6 * scale);
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

const uint8_t *mt_soft2d_pixels(const MtSoft2D *fb) {
  return fb ? fb->pixels : NULL;
}

uint32_t mt_soft2d_width(const MtSoft2D *fb) { return fb ? fb->width : 0; }
uint32_t mt_soft2d_height(const MtSoft2D *fb) { return fb ? fb->height : 0; }
uint32_t mt_soft2d_draw_calls(const MtSoft2D *fb) {
  return fb ? fb->draw_calls : 0;
}
