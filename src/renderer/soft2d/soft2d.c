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
  if (!fb || !isfinite(pos.x) || !isfinite(pos.y) || !isfinite(size.x) ||
      !isfinite(size.y) || size.x < 0.0f || size.y < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  int x0 = (int)floorf(pos.x);
  int y0 = (int)floorf(pos.y);
  int x1 = (int)ceilf(pos.x + size.x);
  int y1 = (int)ceilf(pos.y + size.y);
  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;
  if (x1 > (int)fb->width)
    x1 = (int)fb->width;
  if (y1 > (int)fb->height)
    y1 = (int)fb->height;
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
  if (!fb || size.x < 0.0f || size.y < 0.0f)
    return MT_ERROR_INVALID_ARGUMENT;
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
  if (!fb || !isfinite(center.x) || !isfinite(center.y) || !isfinite(radius) ||
      radius < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float r2 = radius * radius;
  int x0 = (int)floorf(center.x - radius);
  int y0 = (int)floorf(center.y - radius);
  int x1 = (int)ceilf(center.x + radius);
  int y1 = (int)ceilf(center.y + radius);
  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;
  if (x1 > (int)fb->width)
    x1 = (int)fb->width;
  if (y1 > (int)fb->height)
    y1 = (int)fb->height;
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
  int x0 = (int)lroundf(start.x);
  int y0 = (int)lroundf(start.y);
  const int x1 = (int)lroundf(end.x);
  const int y1 = (int)lroundf(end.y);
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
  if (!fb || !blit.src_rgba || blit.src_w == 0 || blit.src_h == 0 ||
      blit.dst_size.x <= 0.0f || blit.dst_size.y <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  int x0 = (int)floorf(blit.dst_pos.x);
  int y0 = (int)floorf(blit.dst_pos.y);
  int x1 = (int)ceilf(blit.dst_pos.x + blit.dst_size.x);
  int y1 = (int)ceilf(blit.dst_pos.y + blit.dst_size.y);
  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;
  if (x1 > (int)fb->width)
    x1 = (int)fb->width;
  if (y1 > (int)fb->height)
    y1 = (int)fb->height;
  for (int py = y0; py < y1; ++py) {
    const float v = ((float)py - blit.dst_pos.y) / blit.dst_size.y;
    uint32_t sy = (uint32_t)(v * (float)blit.src_h);
    if (sy >= blit.src_h)
      sy = blit.src_h - 1;
    for (int px = x0; px < x1; ++px) {
      const float u = ((float)px - blit.dst_pos.x) / blit.dst_size.x;
      uint32_t sx = (uint32_t)(u * (float)blit.src_w);
      if (sx >= blit.src_w)
        sx = blit.src_w - 1;
      const uint8_t *sp =
          blit.src_rgba + ((size_t)sy * blit.src_w + sx) * 4U;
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
  if (!fb || !text || scale <= 0)
    return MT_ERROR_INVALID_ARGUMENT;
  float cx = pos.x;
  for (const char *p = text; *p; ++p) {
    const uint8_t *rows = glyph_rows(*p);
    for (int ry = 0; ry < 7; ++ry) {
      for (int rx = 0; rx < 5; ++rx) {
        if ((rows[ry] >> (4 - rx)) & 1U) {
          for (int sy = 0; sy < scale; ++sy) {
            for (int sx = 0; sx < scale; ++sx) {
              put_pixel(fb, (int)cx + rx * scale + sx,
                        (int)pos.y + ry * scale + sy, color,
                        MT_SOFT2D_BLEND_ALPHA);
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
