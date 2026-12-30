#include <ctype.h>
#include <math.h>
#include <mathot/soft2d.h>
#include <stdlib.h>
#include <string.h>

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

MtResult mt_soft2d_fill_rect(MtSoft2D *fb, float x, float y, float w, float h,
                             MtSoft2DColor color, MtSoft2DBlend blend) {
  if (!fb || !isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) ||
      w < 0.0f || h < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  int x0 = (int)floorf(x);
  int y0 = (int)floorf(y);
  int x1 = (int)ceilf(x + w);
  int y1 = (int)ceilf(y + h);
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

MtResult mt_soft2d_stroke_rect(MtSoft2D *fb, float x, float y, float w, float h,
                               MtSoft2DColor color) {
  if (!fb || w < 0.0f || h < 0.0f)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult r1 =
      mt_soft2d_fill_rect(fb, x, y, w, 1.0f, color, MT_SOFT2D_BLEND_ALPHA);
  const MtResult r2 = mt_soft2d_fill_rect(fb, x, y + h - 1.0f, w, 1.0f, color,
                                          MT_SOFT2D_BLEND_ALPHA);
  const MtResult r3 =
      mt_soft2d_fill_rect(fb, x, y, 1.0f, h, color, MT_SOFT2D_BLEND_ALPHA);
  const MtResult r4 = mt_soft2d_fill_rect(fb, x + w - 1.0f, y, 1.0f, h, color,
                                          MT_SOFT2D_BLEND_ALPHA);
  return (r1 == MT_SUCCESS && r2 == MT_SUCCESS && r3 == MT_SUCCESS &&
          r4 == MT_SUCCESS)
             ? MT_SUCCESS
             : MT_ERROR_INVALID_ARGUMENT;
}

MtResult mt_soft2d_fill_circle(MtSoft2D *fb, float cx, float cy, float radius,
                               MtSoft2DColor color, MtSoft2DBlend blend) {
  if (!fb || !isfinite(cx) || !isfinite(cy) || !isfinite(radius) ||
      radius < 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float r2 = radius * radius;
  int x0 = (int)floorf(cx - radius);
  int y0 = (int)floorf(cy - radius);
  int x1 = (int)ceilf(cx + radius);
  int y1 = (int)ceilf(cy + radius);
  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;
  if (x1 > (int)fb->width)
    x1 = (int)fb->width;
  if (y1 > (int)fb->height)
    y1 = (int)fb->height;
  for (int py = y0; py < y1; ++py) {
    const float dy = ((float)py + 0.5f) - cy;
    for (int px = x0; px < x1; ++px) {
      const float dx = ((float)px + 0.5f) - cx;
      if (dx * dx + dy * dy <= r2) {
        put_pixel(fb, px, py, color, blend);
      }
    }
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

MtResult mt_soft2d_draw_line(MtSoft2D *fb, float x0f, float y0f, float x1f,
                             float y1f, MtSoft2DColor color) {
  if (!fb || !isfinite(x0f) || !isfinite(y0f) || !isfinite(x1f) ||
      !isfinite(y1f)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  int x0 = (int)lroundf(x0f);
  int y0 = (int)lroundf(y0f);
  const int x1 = (int)lroundf(x1f);
  const int y1 = (int)lroundf(y1f);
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

MtResult mt_soft2d_blit_rgba(MtSoft2D *fb, const uint8_t *src_rgba,
                             uint32_t src_w, uint32_t src_h, float dst_x,
                             float dst_y, float dst_w, float dst_h,
                             MtSoft2DColor tint, MtSoft2DBlend blend) {
  if (!fb || !src_rgba || src_w == 0 || src_h == 0 || dst_w <= 0.0f ||
      dst_h <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  int x0 = (int)floorf(dst_x);
  int y0 = (int)floorf(dst_y);
  int x1 = (int)ceilf(dst_x + dst_w);
  int y1 = (int)ceilf(dst_y + dst_h);
  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;
  if (x1 > (int)fb->width)
    x1 = (int)fb->width;
  if (y1 > (int)fb->height)
    y1 = (int)fb->height;
  for (int py = y0; py < y1; ++py) {
    const float v = ((float)py - dst_y) / dst_h;
    uint32_t sy = (uint32_t)(v * (float)src_h);
    if (sy >= src_h)
      sy = src_h - 1;
    for (int px = x0; px < x1; ++px) {
      const float u = ((float)px - dst_x) / dst_w;
      uint32_t sx = (uint32_t)(u * (float)src_w);
      if (sx >= src_w)
        sx = src_w - 1;
      const uint8_t *sp = src_rgba + ((size_t)sy * src_w + sx) * 4U;
      const MtSoft2DColor c = {
          .r = (uint8_t)((sp[0] * tint.r) / 255),
          .g = (uint8_t)((sp[1] * tint.g) / 255),
          .b = (uint8_t)((sp[2] * tint.b) / 255),
          .a = (uint8_t)((sp[3] * tint.a) / 255),
      };
      put_pixel(fb, px, py, c, blend);
    }
  }
  ++fb->draw_calls;
  return MT_SUCCESS;
}

/* Compact 5x7 uppercase/digit/symbol bitmap font (5 bits per row). */
static void glyph_rows(char ch, uint8_t rows[7]) {
  static const uint8_t kBlank[7] = {0, 0, 0, 0, 0, 0, 0};
  memcpy(rows, kBlank, 7);
  const char u = (char)toupper((unsigned char)ch);
  switch (u) {
  case '0': { const uint8_t g[7]={14,17,19,21,25,17,14}; memcpy(rows,g,7); break; }
  case '1': { const uint8_t g[7]={4,12,4,4,4,4,14}; memcpy(rows,g,7); break; }
  case '2': { const uint8_t g[7]={14,17,1,6,8,16,31}; memcpy(rows,g,7); break; }
  case '3': { const uint8_t g[7]={30,1,1,14,1,1,30}; memcpy(rows,g,7); break; }
  case '4': { const uint8_t g[7]={2,6,10,18,31,2,2}; memcpy(rows,g,7); break; }
  case '5': { const uint8_t g[7]={31,16,30,1,1,17,14}; memcpy(rows,g,7); break; }
  case '6': { const uint8_t g[7]={14,16,30,17,17,17,14}; memcpy(rows,g,7); break; }
  case '7': { const uint8_t g[7]={31,1,2,4,8,8,8}; memcpy(rows,g,7); break; }
  case '8': { const uint8_t g[7]={14,17,17,14,17,17,14}; memcpy(rows,g,7); break; }
  case '9': { const uint8_t g[7]={14,17,17,15,1,2,12}; memcpy(rows,g,7); break; }
  case 'A': { const uint8_t g[7]={14,17,17,31,17,17,17}; memcpy(rows,g,7); break; }
  case 'B': { const uint8_t g[7]={30,17,17,30,17,17,30}; memcpy(rows,g,7); break; }
  case 'C': { const uint8_t g[7]={14,17,16,16,16,17,14}; memcpy(rows,g,7); break; }
  case 'D': { const uint8_t g[7]={30,17,17,17,17,17,30}; memcpy(rows,g,7); break; }
  case 'E': { const uint8_t g[7]={31,16,16,30,16,16,31}; memcpy(rows,g,7); break; }
  case 'F': { const uint8_t g[7]={31,16,16,30,16,16,16}; memcpy(rows,g,7); break; }
  case 'G': { const uint8_t g[7]={14,17,16,23,17,17,14}; memcpy(rows,g,7); break; }
  case 'H': { const uint8_t g[7]={17,17,17,31,17,17,17}; memcpy(rows,g,7); break; }
  case 'I': { const uint8_t g[7]={14,4,4,4,4,4,14}; memcpy(rows,g,7); break; }
  case 'J': { const uint8_t g[7]={7,2,2,2,18,18,12}; memcpy(rows,g,7); break; }
  case 'K': { const uint8_t g[7]={17,18,20,24,20,18,17}; memcpy(rows,g,7); break; }
  case 'L': { const uint8_t g[7]={16,16,16,16,16,16,31}; memcpy(rows,g,7); break; }
  case 'M': { const uint8_t g[7]={17,27,21,21,17,17,17}; memcpy(rows,g,7); break; }
  case 'N': { const uint8_t g[7]={17,25,21,19,17,17,17}; memcpy(rows,g,7); break; }
  case 'O': { const uint8_t g[7]={14,17,17,17,17,17,14}; memcpy(rows,g,7); break; }
  case 'P': { const uint8_t g[7]={30,17,17,30,16,16,16}; memcpy(rows,g,7); break; }
  case 'Q': { const uint8_t g[7]={14,17,17,17,21,18,13}; memcpy(rows,g,7); break; }
  case 'R': { const uint8_t g[7]={30,17,17,30,20,18,17}; memcpy(rows,g,7); break; }
  case 'S': { const uint8_t g[7]={15,16,16,14,1,1,30}; memcpy(rows,g,7); break; }
  case 'T': { const uint8_t g[7]={31,4,4,4,4,4,4}; memcpy(rows,g,7); break; }
  case 'U': { const uint8_t g[7]={17,17,17,17,17,17,14}; memcpy(rows,g,7); break; }
  case 'V': { const uint8_t g[7]={17,17,17,17,17,10,4}; memcpy(rows,g,7); break; }
  case 'W': { const uint8_t g[7]={17,17,17,21,21,27,17}; memcpy(rows,g,7); break; }
  case 'X': { const uint8_t g[7]={17,17,10,4,10,17,17}; memcpy(rows,g,7); break; }
  case 'Y': { const uint8_t g[7]={17,17,10,4,4,4,4}; memcpy(rows,g,7); break; }
  case 'Z': { const uint8_t g[7]={31,1,2,4,8,16,31}; memcpy(rows,g,7); break; }
  case ':': { const uint8_t g[7]={0,4,4,0,4,4,0}; memcpy(rows,g,7); break; }
  case '/': { const uint8_t g[7]={1,2,2,4,8,8,16}; memcpy(rows,g,7); break; }
  case '-': { const uint8_t g[7]={0,0,0,31,0,0,0}; memcpy(rows,g,7); break; }
  case '!': { const uint8_t g[7]={4,4,4,4,4,0,4}; memcpy(rows,g,7); break; }
  case '.': { const uint8_t g[7]={0,0,0,0,0,0,4}; memcpy(rows,g,7); break; }
  default: break;
  }
}

MtResult mt_soft2d_draw_text(MtSoft2D *fb, float x, float y, int scale,
                             MtSoft2DColor color, const char *text) {
  if (!fb || !text || scale <= 0)
    return MT_ERROR_INVALID_ARGUMENT;
  float cx = x;
  for (const char *p = text; *p; ++p) {
    uint8_t rows[7];
    glyph_rows(*p, rows);
    for (int ry = 0; ry < 7; ++ry) {
      for (int rx = 0; rx < 5; ++rx) {
        if ((rows[ry] >> (4 - rx)) & 1U) {
          for (int sy = 0; sy < scale; ++sy) {
            for (int sx = 0; sx < scale; ++sx) {
              put_pixel(fb, (int)cx + rx * scale + sx,
                        (int)y + ry * scale + sy, color, MT_SOFT2D_BLEND_ALPHA);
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
