#include "draw.h"
#include <math.h>

MtRect studio_ui_area(float x, float y, float w, float h) {
  return (MtRect){x, y, w, h};
}

void studio_ui_box_alpha(Studio *s, MtRect r, uint32_t rgb, float alpha) {
  if (r.width <= 0.0f || r.height <= 0.0f)
    return;
  if (mt_ui_rect(s->renderer, r, studio_theme_color(rgb, alpha)) != MT_SUCCESS)
    s->ok = false;
}

void studio_ui_box(Studio *s, MtRect r, uint32_t rgb) {
  studio_ui_box_alpha(s, r, rgb, 1.0f);
}

MtLine2 studio_ui_rect_line(MtRect r, MtColor color) {
  return (MtLine2){.start = {r.x, r.y + r.height * 0.5f},
                   .end = {r.x + r.width, r.y + r.height * 0.5f},
                   .color = color,
                   .thickness = r.height,
                   .screen_space = true};
}

void studio_ui_submit_lines(Studio *s, const MtLine2 *lines, size_t count) {
  if (count == 0)
    return;
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1}, lines, count) !=
      MT_SUCCESS)
    s->ok = false;
}

void studio_ui_submit_sprites(Studio *s, const MtSprite *sprites,
                              size_t count) {
  if (count == 0)
    return;
  if (mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1}, sprites,
                          count) != MT_SUCCESS)
    s->ok = false;
}

void studio_ui_rounded_box_alpha(Studio *s, MtRect r, float radius,
                                 uint32_t rgb, float alpha) {
  if (r.width <= 0.0f || r.height <= 0.0f)
    return;
  const float x = floorf(r.x);
  const float y = floorf(r.y);
  const float w = floorf(r.width);
  const float h = floorf(r.height);
  if (w <= 0.0f || h <= 0.0f)
    return;
  const int rad = (int)roundf(fminf(radius, fminf(w, h) * 0.5f));
  if (rad <= 1 || w < 6.0f || h < 6.0f) {
    studio_ui_box_alpha(s, studio_ui_area(x, y, w, h), rgb, alpha);
    return;
  }
  static const float kR2[1] = {1.0f};
  static const float kR3[1] = {1.0f};
  static const float kR4[2] = {2.0f, 1.0f};
  static const float kR5[3] = {3.0f, 1.0f, 1.0f};
  static const float kR6[4] = {4.0f, 2.0f, 1.0f, 1.0f};
  static const float kR7[4] = {4.0f, 2.0f, 1.0f, 1.0f};
  const float *insets = kR4;
  int rows = 2;
  if (rad <= 2) {
    insets = kR2;
    rows = 1;
  } else if (rad == 3) {
    insets = kR3;
    rows = 1;
  } else if (rad == 4) {
    insets = kR4;
    rows = 2;
  } else if (rad == 5) {
    insets = kR5;
    rows = 3;
  } else if (rad == 6) {
    insets = kR6;
    rows = 4;
  } else {
    insets = kR7;
    rows = 4;
  }
  if ((float)(rows * 2) >= h) {
    studio_ui_box_alpha(s, studio_ui_area(x, y, w, h), rgb, alpha);
    return;
  }
  const MtColor c = studio_theme_color(rgb, alpha);
  MtLine2 strips[16];
  size_t count = 0;
  for (int i = 0; i < rows; ++i) {
    const float ins = insets[i];
    const float sw = w - 2.0f * ins;
    if (sw > 0.0f) {
      strips[count++] = studio_ui_rect_line(
          studio_ui_area(x + ins, y + (float)i, sw, 1.0f), c);
      strips[count++] = studio_ui_rect_line(
          studio_ui_area(x + ins, y + h - 1.0f - (float)i, sw, 1.0f), c);
    }
  }
  strips[count++] = studio_ui_rect_line(
      studio_ui_area(x, y + (float)rows, w, h - (float)(rows * 2)), c);
  studio_ui_submit_lines(s, strips, count);
}

void studio_ui_image(Studio *s, MtTexture tex, MtRect r, uint32_t tint) {
  if (mt_ui_panel(s->renderer, tex, r, studio_theme_color(tint, 1.0f)) !=
      MT_SUCCESS)
    s->ok = false;
}

float studio_ui_text_width(const Studio *s, int font, const char *text) {
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    w += (float)s->advances[font][g];
  }
  return w;
}

void studio_ui_label_draw(Studio *s, float x, float y, int font, uint32_t tint,
                          const char *text, float limit, bool ellipsize,
                          bool strict_ui) {
  if (!text || !text[0] || limit <= 0.0f)
    return;
  const float full_w = studio_ui_text_width(s, font, text);
  if (strict_ui && full_w > limit)
    s->ui_clipped_count++;
  const int ell_g = studio_glyph(0x2026U);
  const float ell_w = (float)s->advances[font][ell_g];
  const bool need_ell = ellipsize && full_w > limit && limit >= ell_w + 4.0f;
  const float end = roundf(x) + (need_ell ? (limit - ell_w) : limit);
  const MtColor color = studio_theme_color(tint, 1.0f);
  MtSprite batch[64];
  size_t count = 0;
  x = roundf(x);
  y = roundf(y);
  const char *p = text;
  while (*p) {
    const int i = studio_glyph(SDL_StepUTF8(&p, NULL));
    const int advance = s->advances[font][i];
    if (x + (float)advance > end) {
      if (need_ell && s->glyph[font][ell_g].id) {
        if (count == 64) {
          studio_ui_submit_sprites(s, batch, count);
          count = 0;
        }
        batch[count++] = (MtSprite){.texture = s->glyph[font][ell_g],
                                    .center = {x - 1.0f + 12.0f, y},
                                    .size = {24.0f, 26.0f},
                                    .tint = color,
                                    .screen_space = true};
      }
      break;
    }
    if (s->glyph[font][i].id) {
      if (count == 64) {
        studio_ui_submit_sprites(s, batch, count);
        count = 0;
      }
      batch[count++] = (MtSprite){.texture = s->glyph[font][i],
                                  .center = {x - 1.0f + 12.0f, y},
                                  .size = {24.0f, 26.0f},
                                  .tint = color,
                                  .screen_space = true};
    }
    x += (float)advance;
  }
  studio_ui_submit_sprites(s, batch, count);
}

void studio_ui_label(Studio *s, float x, float y, int font, uint32_t tint,
                     const char *text, float limit) {
  studio_ui_label_draw(s, x, y, font, tint, text, limit, true, false);
}
