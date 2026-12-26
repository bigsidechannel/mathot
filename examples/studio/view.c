#include "studio.h"
#include <math.h>

static MtRect area(float x, float y, float w, float h) {
  return (MtRect){x, y, w, h};
}

static MtRect inset_rect(MtRect r, float d) {
  return (MtRect){r.x + d, r.y + d, fmaxf(0.0f, r.width - 2.0f * d),
                  fmaxf(0.0f, r.height - 2.0f * d)};
}

bool studio_inside(MtRect r, MtVec2 p) {
  return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y &&
         p.y < r.y + r.height;
}

static void box_alpha(Studio *s, MtRect r, uint32_t rgb, float alpha) {
  if (r.width <= 0.0f || r.height <= 0.0f)
    return;
  if (mt_ui_rect(s->renderer, r, studio_theme_color(rgb, alpha)) != MT_SUCCESS)
    s->ok = false;
}

static void box(Studio *s, MtRect r, uint32_t rgb) {
  box_alpha(s, r, rgb, 1.0f);
}

static void border(Studio *s, MtRect r, uint32_t rgb) {
  const float bw = studio_theme_current()->border_width;
  box(s, area(r.x, r.y, r.width, bw), rgb);
  box(s, area(r.x, r.y + r.height - bw, r.width, bw), rgb);
  box(s, area(r.x, r.y, bw, r.height), rgb);
  box(s, area(r.x + r.width - bw, r.y, bw, r.height), rgb);
}

static void rounded_box_alpha(Studio *s, MtRect r, float radius, uint32_t rgb,
                              float alpha) {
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
    box_alpha(s, area(x, y, w, h), rgb, alpha);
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
    box_alpha(s, area(x, y, w, h), rgb, alpha);
    return;
  }
  for (int i = 0; i < rows; ++i) {
    const float ins = insets[i];
    const float sw = w - 2.0f * ins;
    if (sw > 0.0f) {
      box_alpha(s, area(x + ins, y + (float)i, sw, 1.0f), rgb, alpha);
      box_alpha(s, area(x + ins, y + h - 1.0f - (float)i, sw, 1.0f), rgb,
                alpha);
    }
  }
  box_alpha(s, area(x, y + (float)rows, w, h - (float)(rows * 2)), rgb, alpha);
}

static void rounded_framed_alpha(Studio *s, MtRect r, float radius, uint32_t bg,
                                 uint32_t edge, float bg_alpha) {
  if (r.width <= 2.0f || r.height <= 2.0f) {
    box_alpha(s, r, bg, bg_alpha);
    return;
  }
  rounded_box_alpha(s, r, radius, edge, bg_alpha);
  rounded_box_alpha(s, inset_rect(r, 1.0f), fmaxf(0.0f, radius - 1.0f), bg,
                    bg_alpha);
}

static void rounded_framed(Studio *s, MtRect r, float radius, uint32_t bg,
                           uint32_t edge) {
  rounded_framed_alpha(s, r, radius, bg, edge, 1.0f);
}

static void focus_framed(Studio *s, MtRect r, float radius, uint32_t bg) {
  const StudioTheme *th = studio_theme_current();
  const MtRect outer =
      area(r.x - 1.0f, r.y - 1.0f, r.width + 2.0f, r.height + 2.0f);
  rounded_box_alpha(s, outer, radius + 1.0f, th->focus, 1.0f);
  rounded_framed(s, r, radius, bg, th->focus);
}

static void left_accent_bar(Studio *s, MtRect r, uint32_t rgb) {
  const StudioTheme *th = studio_theme_current();
  const float pad = r.height >= 16.0f ? 2.0f : 1.0f;
  box(s, area(r.x + 1.0f, r.y + pad, th->accent_bar_width, r.height - 2 * pad),
      rgb);
}

static void image(Studio *s, MtTexture tex, MtRect r, uint32_t tint) {
  if (mt_ui_panel(s->renderer, tex, r, studio_theme_color(tint, 1.0f)) !=
      MT_SUCCESS)
    s->ok = false;
}

static void icon_sized(Studio *s, int i, float x, float y, float size,
                       uint32_t tint) {
  image(s, s->icons[i], area(roundf(x), roundf(y), size, size), tint);
}

static void icon_md(Studio *s, int i, float x, float y, uint32_t tint) {
  const float sz = studio_theme_current()->icon_md;
  icon_sized(s, i, x, y, sz, tint);
}

static void icon_sm(Studio *s, int i, float x, float y, uint32_t tint) {
  const float sz = studio_theme_current()->icon_sm;
  icon_sized(s, i, x, y, sz, tint);
}

/** 14 px tutarlı çizgi kilit ikonu çizer. */
static void lock_icon(Studio *s, float x, float y, bool locked, uint32_t tint) {
  const float px = roundf(x);
  const float py = roundf(y);
  /* Üst kilit halkası */
  box(s, area(px + 4.0f, py + 1.0f, 6.0f, 1.0f), tint);
  box(s, area(px + 3.0f, py + 2.0f, 1.0f, 4.0f), tint);
  box(s, area(px + 10.0f, py + 2.0f, 1.0f, locked ? 4.0f : 2.0f), tint);
  /* Alt kilit gövdesi */
  border(s, area(px + 2.0f, py + 6.0f, 10.0f, 7.0f), tint);
  if (locked)
    box(s, area(px + 6.0f, py + 8.0f, 2.0f, 3.0f), tint);
}

static float text_width(const Studio *s, int font, const char *text) {
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    w += (float)s->advances[font][g];
  }
  return w;
}

static float digit_cell_width(const Studio *s, int font) {
  int max_adv = 7;
  for (int c = '0'; c <= '9'; ++c) {
    const int adv = s->advances[font][c - 32];
    if (adv > max_adv)
      max_adv = adv;
  }
  return (float)max_adv;
}

static float numeric_width(const Studio *s, int font, const char *text) {
  const float dw = digit_cell_width(s, font);
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const Uint32 ch = SDL_StepUTF8(&p, NULL);
    if (ch >= '0' && ch <= '9')
      w += dw;
    else
      w += (float)s->advances[font][studio_glyph(ch)];
  }
  return w;
}

static void label_draw(Studio *s, float x, float y, int font, uint32_t tint,
                       const char *text, float limit, bool ellipsize,
                       bool strict_ui) {
  if (!text || !text[0] || limit <= 0.0f)
    return;
  const float full_w = text_width(s, font, text);
  if (strict_ui && full_w > limit + 1.0f)
    s->ui_clipped_count++;
  const int ell_g = studio_glyph(0x2026U);
  const float ell_w = (float)s->advances[font][ell_g];
  const bool need_ell = ellipsize && full_w > limit && limit >= ell_w + 4.0f;
  const float end = roundf(x) + (need_ell ? (limit - ell_w) : limit);
  x = roundf(x);
  y = roundf(y);
  const char *p = text;
  while (*p) {
    const int i = studio_glyph(SDL_StepUTF8(&p, NULL));
    const int advance = s->advances[font][i];
    if (x + (float)advance > end) {
      if (need_ell && s->glyph[font][ell_g].id)
        image(s, s->glyph[font][ell_g], area(x - 1.0f, y - 13.0f, 24.0f, 26.0f),
              tint);
      break;
    }
    if (s->glyph[font][i].id)
      image(s, s->glyph[font][i], area(x - 1.0f, y - 13.0f, 24.0f, 26.0f),
            tint);
    x += (float)advance;
  }
}

static void label(Studio *s, float x, float y, int font, uint32_t tint,
                  const char *text, float limit) {
  label_draw(s, x, y, font, tint, text, limit, true, false);
}

static void label_ui(Studio *s, float x, float y, int font, uint32_t tint,
                     const char *text, float limit) {
  label_draw(s, x, y, font, tint, text, limit, false, true);
}

static void label_right(Studio *s, float right_x, float y, int font,
                        uint32_t tint, const char *text, float limit) {
  const float w = fminf(text_width(s, font, text), limit);
  label_draw(s, right_x - w, y, font, tint, text, limit, true, false);
}

/** Sayısal alanlar için sabit rakam genişlikli, sağa hizalı metin çizer. */
static void label_numeric(Studio *s, float right_x, float y, int font,
                          uint32_t tint, const char *text, float limit) {
  if (!text || !text[0] || limit <= 0.0f)
    return;
  const float dw = digit_cell_width(s, font);
  const float full_w = numeric_width(s, font, text);
  float x = roundf(full_w <= limit ? (right_x - full_w) : (right_x - limit));
  const float end = roundf(right_x) + 1.0f;
  y = roundf(y);
  const char *p = text;
  while (*p) {
    const Uint32 ch = SDL_StepUTF8(&p, NULL);
    const int g = studio_glyph(ch);
    const float adv = (float)s->advances[font][g];
    const float step = (ch >= '0' && ch <= '9') ? dw : adv;
    if (x + step > end)
      break;
    const float gx = x + (step - adv) * 0.5f;
    if (s->glyph[font][g].id)
      image(s, s->glyph[font][g], area(gx - 1.0f, y - 13.0f, 24.0f, 26.0f),
            tint);
    x += step;
  }
}

static void stroke(Studio *s, MtVec2 from, MtVec2 to, float thickness,
                   uint32_t rgb) {
  const MtLine2 l = {.start = from,
                     .end = to,
                     .color = studio_theme_color(rgb, 1.0f),
                     .thickness = thickness,
                     .screen_space = true};
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1}, &l, 1) !=
      MT_SUCCESS)
    s->ok = false;
}

static bool hot(Studio *s, MtRect r, Action a, int i) {
  if (s->hit_count < HIT_MAX)
    s->hits[s->hit_count++] = (Hit){r, a, i};
  return studio_inside(r, s->mouse);
}

typedef enum {
  BTN_DEFAULT = 0,
  BTN_PRIMARY,
  BTN_PLAY,
  BTN_PAUSE,
  BTN_STOP,
  BTN_TAB
} ButtonVariant;

static void ui_button(Studio *s, MtRect r, Action a, int i, int glyph,
                      const char *name, bool active, bool disabled,
                      ButtonVariant variant) {
  const StudioTheme *th = studio_theme_current();
  const float isz = r.height >= 26.0f ? th->icon_md : th->icon_sm;
  const float mid = r.y + r.height * 0.5f;
  uint32_t bg = th->surface;
  uint32_t edge = th->border;
  uint32_t fg = th->text_primary;
  bool accent_bar = false;

  if (disabled) {
    bg = th->disabled;
    edge = th->border_disabled;
    fg = th->text_muted;
  } else {
    const bool hover = hot(s, r, a, i);
    const bool pressed = hover && s->mouse_down;
    switch (variant) {
    case BTN_PLAY:
      if (active) {
        bg = hover ? th->play_hover : th->play_tint;
        edge = th->play;
        fg = hover ? th->text_on_accent : th->play;
      } else {
        bg = pressed ? th->play : hover ? th->play_hover : th->play;
        edge = bg;
        fg = th->text_on_accent;
      }
      break;
    case BTN_PAUSE:
      if (active) {
        bg = pressed ? th->pause : hover ? th->pause_hover : th->pause;
        edge = bg;
        fg = th->text_on_accent;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->surface;
        edge = hover ? th->pause : th->border;
        fg = th->pause;
      }
      break;
    case BTN_STOP:
      bg = pressed ? th->stop : hover ? th->stop_hover : th->stop;
      edge = bg;
      fg = th->text_on_accent;
      break;
    case BTN_PRIMARY:
      bg = pressed ? th->focus_active : hover ? th->focus : th->focus;
      edge = bg;
      fg = th->text_on_accent;
      break;
    case BTN_TAB:
      if (active) {
        bg = hover ? th->focus_hover : th->focus_tint;
        edge = th->focus;
        fg = th->text_primary;
        accent_bar = true;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->panel;
        edge = hover ? th->border : th->separator;
        fg = hover ? th->text_primary : th->text_secondary;
      }
      break;
    case BTN_DEFAULT:
    default:
      if (active) {
        bg = pressed ? th->focus_active
             : hover ? th->focus_hover
                     : th->focus_tint;
        edge = th->focus;
        fg = th->text_primary;
        accent_bar = true;
      } else {
        bg = pressed ? th->active : hover ? th->hover : th->surface;
        edge = pressed ? th->focus : th->border;
        fg = th->text_primary;
      }
      break;
    }
  }

  rounded_framed(s, r, th->radius_control, bg, edge);
  if (accent_bar && !disabled)
    left_accent_bar(s, r, th->focus);

  if (glyph >= 0 && name && name[0]) {
    const float tw = text_width(s, 1, name);
    const float gap = 6.0f;
    const float content_w = isz + gap + tw;
    const float left =
        fmaxf(r.x + 6.0f, floorf(r.x + (r.width - content_w) * 0.5f));
    icon_sized(s, glyph, left, mid - isz * 0.5f, isz, fg);
    label_ui(s, left + isz + gap, mid, 1, fg, name,
             fmaxf(0.0f, r.x + r.width - (left + isz + gap) - 4.0f));
  } else if (glyph >= 0) {
    icon_sized(s, glyph, r.x + (r.width - isz) * 0.5f, mid - isz * 0.5f, isz,
               fg);
  } else if (name && name[0]) {
    const float tw = text_width(s, 1, name);
    const float pad = accent_bar ? 6.0f : 4.0f;
    const float left = fmaxf(r.x + pad, floorf(r.x + (r.width - tw) * 0.5f));
    label_ui(s, left, mid, 1, fg, name,
             fmaxf(0.0f, r.x + r.width - left - 3.0f));
  }
}

static void button(Studio *s, MtRect r, Action a, int i, int glyph,
                   const char *name, bool active) {
  const bool is_play = a == COMMAND && i == MT_ECMD_TOGGLE_PLAY;
  const ButtonVariant v =
      is_play ? (s->app.playing ? BTN_STOP : BTN_PLAY) : BTN_DEFAULT;
  ui_button(s, r, a, i, glyph, name, active, false, v);
}

static void thumbnail_tex(Studio *s, MtTexture tex, float aspect, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  if (!tex.id || aspect <= 0.0f) {
    icon_md(s, 13, r.x + (r.width - th->icon_md) * 0.5f,
            r.y + (r.height - th->icon_md) * 0.5f, th->stop);
    return;
  }
  const float w = fminf(r.width, r.height * aspect), h = w / aspect;
  image(s, tex, area(r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h),
        0xFFFFFFU);
}

static void thumbnail(Studio *s, Media *m, MtRect r) {
  const StudioTheme *th = studio_theme_current();
  if (!m || m->broken || m->audio) {
    const bool is_audio = m && !m->broken && m->audio;
    icon_md(s, is_audio ? 14 : 13, r.x + (r.width - th->icon_md) * 0.5f,
            r.y + (r.height - th->icon_md) * 0.5f,
            is_audio ? th->focus : th->stop);
    return;
  }
  thumbnail_tex(s, m->texture, m->aspect, r);
}

/** Oyun önizleme HUD kutusunu oyun sahnesi renkleriyle çizer (korunur). */
static void game_hud(Studio *s, MtRect r, const char *text) {
  enum { GAME_HUD_BG = 0x11151B, GAME_HUD_TEXT = 0xFFC56F };
  rounded_box_alpha(s, r, 6.0f, GAME_HUD_BG, 1.0f);
  label(s, r.x + 12, r.y + 14, 1, GAME_HUD_TEXT, text, 96);
}

static void viewport_scene(Studio *s, MtEditorScene *scene, MtRect v,
                           bool draw_grid_and_sel) {
  /* Oyun sahnesi çizim renkleri editör temasından ayrı tutulur. */
  enum {
    SCENE_TILE_ACCENT = 0x62E8CC,
    SCENE_TILE_RED = 0xFF8484,
    SCENE_MISS_BG = 0x973B65,
    SCENE_MISS_LIGHT = 0xEAF0FC
  };
  const StudioTheme *th = studio_theme_current();
  MtEditorApp *a = &s->app;
  if (draw_grid_and_sel && !a->playing && !s->sky)
    box(s, v, th->background);
  float cx = v.x + v.width / 2, cy = v.y + v.height / 2, z = a->camera.zoom;
  if (s->sky) {
    float w = fmaxf(v.width, v.height * 4 / 3);
    image(s, s->valley, area(cx - w / 2, cy - w * .375f, w, w * .75f),
          0xFFFFFFU);
  }
  const float ox = cx - a->camera.position.x * z,
              oy = cy + a->camera.position.y * z;
  if (draw_grid_and_sel && s->grid && !a->playing) {
    const MtColor faint = studio_theme_color(th->text_primary, th->grid_alpha);
    float d = z * a->grid_size;
    while (d < 24)
      d *= 2;
    for (float x = v.x + fmodf(ox - v.x, d); x < v.x + v.width; x += d)
      mt_ui_rect(s->renderer, area(floorf(x), v.y, 1, v.height), faint);
    for (float y = v.y + fmodf(oy - v.y, d); y < v.y + v.height; y += d)
      mt_ui_rect(s->renderer, area(v.x, floorf(y), v.width, 1), faint);
  }
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (!a->tiles[i])
      continue;
    const float x =
        ox + (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2) * z;
    const float y =
        oy - (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
    MtColor c = studio_theme_color(
        a->tiles[i] == 2 ? SCENE_TILE_RED : SCENE_TILE_ACCENT, 0.47f);
    mt_ui_rect(s->renderer, area(x, y, z, z), c);
  }
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const MtTransform2 t = n->transform;
    const MtVec2 center = {ox + t.translation.x * z, oy - t.translation.y * z};
    const MtVec2 size = {fabsf(t.scale.x) * z, fabsf(t.scale.y) * z};
    if (size.x <= 0 || size.y <= 0)
      continue;
    StudioAnimResolved resolved = {0};
    if (studio_anim_resolve_node(s, n, &resolved) && resolved.valid &&
        resolved.texture.id) {
      MtSprite sprite = {.texture = resolved.texture,
                         .center = center,
                         .size = size,
                         .radians = t.radians,
                         .screen_space = true,
                         .tint = {1, 1, 1, 1}};
      if (mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1}, &sprite,
                              1) != MT_SUCCESS)
        s->ok = false;
    } else {
      const MtRect miss =
          area(center.x - size.x / 2, center.y - size.y / 2, size.x, size.y);
      box(s, miss, SCENE_MISS_BG);
      box(s, area(miss.x, miss.y, miss.width, 2), SCENE_MISS_LIGHT);
      box(s, area(miss.x, miss.y + miss.height - 2, miss.width, 2),
          SCENE_MISS_LIGHT);
      label(s, center.x - 28, center.y, 1, SCENE_MISS_LIGHT, "! Missing", 64);
      s->non_color_error_drawn = true;
    }
  }
  if (a->playing) {
    char hud[64];
    SDL_snprintf(hud, sizeof(hud), "Score %lld", (long long)a->preview_score);
    MtRect hr = area(v.x + 12, v.y + 12, 112, 28);
    (void)mt_ui_anchor_rect(v, (MtVec2){112, 28}, s->fx.hud_h, s->fx.hud_v,
                            (MtVec2){12, 12}, &hr);
    s->last_hud_rect = hr;
    game_hud(s, hr, hud);
  }
  if (draw_grid_and_sel && !a->playing && s->box_selecting) {
    const float x0 = fminf(s->box_start.x, s->mouse.x);
    const float y0 = fminf(s->box_start.y, s->mouse.y);
    const float x1 = fmaxf(s->box_start.x, s->mouse.x);
    const float y1 = fmaxf(s->box_start.y, s->mouse.y);
    const MtVec2 bp[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    for (int i = 0; i < 4; ++i)
      stroke(s, bp[i], bp[(i + 1) % 4], 2.0f, th->focus);
  }
  if (draw_grid_and_sel && !a->playing && !s->hide_gizmo) {
    for (size_t k = 0; k < scene->count; ++k) {
      if (k == a->selected || !scene->nodes[k].visible ||
          !studio_is_selected(s, scene->nodes[k].id))
        continue;
      MtTransform2 t = scene->nodes[k].transform;
      MtVec2 p[4];
      for (int i = 0; i < 4; ++i) {
        MtVec2 q = mt_transform2_point(
            t, (MtVec2){i == 0 || i == 3 ? -.5f : .5f, i < 2 ? .5f : -.5f});
        p[i] = (MtVec2){ox + q.x * z, oy - q.y * z};
      }
      for (int i = 0; i < 4; ++i)
        stroke(s, p[i], p[(i + 1) % 4], 2.0f, th->pause);
    }
  }
  if (draw_grid_and_sel && !a->playing && !s->hide_gizmo &&
      a->selected < scene->count && scene->nodes[a->selected].visible) {
    MtTransform2 t = scene->nodes[a->selected].transform;
    MtVec2 p[4];
    for (int i = 0; i < 4; ++i) {
      MtVec2 q = mt_transform2_point(
          t, (MtVec2){i == 0 || i == 3 ? -.5f : .5f, i < 2 ? .5f : -.5f});
      p[i] = (MtVec2){ox + q.x * z, oy - q.y * z};
    }
    for (int i = 0; i < 4; ++i)
      stroke(s, p[i], p[(i + 1) % 4], 2.0f, th->focus);
    for (int i = 0; i < 4; ++i) {
      box(s, area(roundf(p[i].x) - 4, roundf(p[i].y) - 4, 8, 8),
          th->background);
      box(s, area(roundf(p[i].x) - 3, roundf(p[i].y) - 3, 6, 6), th->focus);
    }
  }
  if (draw_grid_and_sel && s->show_perf_hud && v.width >= 260.0f &&
      v.height >= 104.0f) {
    const float ms = fmaxf(0.1f, s->perf_frame_ms);
    const float fps = fminf(999.0f, 1000.0f / ms);
    char line1[64], line2[64];
    SDL_snprintf(line1, sizeof(line1), "%.1f ms · %.0f FPS", (double)ms,
                 (double)fps);
    SDL_snprintf(line2, sizeof(line2), "Objects: %zu  Assets: %d  Rules: %d",
                 scene->count, s->count, s->studio_rule_count);
    const MtRect pr = area(v.x + v.width - 252.0f, v.y + 44.0f, 240.0f, 44.0f);
    rounded_framed_alpha(s, pr, th->radius_card, th->panel, th->border,
                         th->overlay_alpha);
    left_accent_bar(s, pr, th->focus);
    label_numeric(s, pr.x + pr.width - 10.0f, pr.y + 14.0f, 1, th->text_primary,
                  line1, 216.0f);
    label(s, pr.x + 12.0f, pr.y + 32.0f, 0, th->text_secondary, line2, 218.0f);
    s->perf_hud_drawn = true;
  }
  if (draw_grid_and_sel && s->rule_trace_enabled && v.width >= 260.0f &&
      v.height >= 90.0f) {
    const int show = s->rule_trace_count > 4 ? 4 : s->rule_trace_count;
    const int lines = show > 0 ? show : 1;
    const float top_y =
        (s->perf_hud_drawn && v.width < 540.0f) ? v.y + 94.0f : v.y + 12.0f;
    const MtRect tr =
        area(v.x + 12.0f, top_y, 268.0f, 28.0f + (float)lines * 16.0f);
    rounded_framed_alpha(s, tr, th->radius_card, th->panel, th->border,
                         th->overlay_alpha);
    left_accent_bar(s, tr, th->focus);
    char hdr[48];
    SDL_snprintf(hdr, sizeof(hdr), "Rule Trace · %d", s->rule_trace_total);
    label(s, tr.x + 12.0f, tr.y + 14.0f, 1, th->text_primary, hdr, 244.0f);
    if (show == 0) {
      label(s, tr.x + 12.0f, tr.y + 32.0f, 0, th->text_secondary,
            "Press Play or Step to trace rules", 244.0f);
    } else {
      const int start = s->rule_trace_count - show;
      for (int k = 0; k < show; ++k) {
        char row[80];
        SDL_snprintf(row, sizeof(row), "s%llu %s",
                     (unsigned long long)s->rule_trace[start + k].step,
                     s->rule_trace[start + k].text);
        label(s, tr.x + 12.0f, tr.y + 32.0f + (float)k * 16.0f, 0,
              th->text_primary, row, 244.0f);
      }
    }
    s->rule_trace_drawn = true;
  }
  if (draw_grid_and_sel && !a->playing && v.width >= 232.0f &&
      v.height >= 40.0f) {
    const MtRect ov = area(v.x + v.width - 222.0f, v.y + 8.0f, 214.0f, 28.0f);
    rounded_framed_alpha(s, ov, th->radius_card, th->panel, th->border,
                         th->overlay_alpha);
    const char *spd = s->pan_speed == 1   ? "Speed 2x"
                      : s->pan_speed == 2 ? "Speed 0.5x"
                                          : "Speed 1x";
    button(s, area(ov.x + 4.0f, ov.y + 3.0f, 90.0f, 22.0f), SHELL_SPEED, 0, -1,
           spd, s->pan_speed != 0);
    button(s, area(ov.x + 98.0f, ov.y + 3.0f, 78.0f, 22.0f), SHELL_GIZMO, 0, 12,
           "Gizmo", !s->hide_gizmo);
    button(s, area(ov.x + 180.0f, ov.y + 3.0f, 30.0f, 22.0f), GRID, 0, 3, NULL,
           s->grid);
  }
}

bool studio_draw_scene_only(Studio *s, MtEditorScene *scene, MtRect v) {
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
  s->ui_clipped_count = 0;
  s->ok = true;
  viewport_scene(s, scene, v, false);
  return s->ok;
}

static void viewport(Studio *s, MtEditorScene *scene) {
  viewport_scene(s, scene, s->layout.viewport, true);
}

/** Üst menü (File/Edit/View/Tools/Help) ve 33px araç şeridini çizer. */
static void top(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  const MtEditorLayout l = s->layout;
  const float tw = l.toolbar.width;
  box(s, area(0, 0, tw, 23), th->background);
  box(s, area(0, 22, tw, 1), th->separator);
  box(s, area(0, 23, tw, 33), th->surface);
  box(s, area(0, 55, tw, 1), th->separator);

  const MtVec2 mark[] = {{12, 18}, {16, 5}, {21, 14}, {26, 5}, {30, 18}};
  for (int i = 0; i < 4; ++i)
    stroke(s, mark[i], mark[i + 1], 2.5f, th->focus);
  label_ui(s, 36, 11, 1, th->text_primary, "mathot", 58);
  box(s, area(98, 4, 1, 15), th->separator);

  static const char *const kMenus[5] = {"File", "Edit", "View", "Tools",
                                        "Help"};
  static const float kMenuX[5] = {104.0f, 154.0f, 206.0f, 262.0f, 324.0f};
  static const float kMenuW[5] = {46.0f, 48.0f, 52.0f, 58.0f, 52.0f};
  for (int i = 0; i < 5; ++i) {
    const MtRect mr = area(kMenuX[i], 2.0f, kMenuW[i], 19.0f);
    const bool open = s->shell_menu == i + 1;
    const bool hov = hot(s, mr, SHELL_MENU, i + 1);
    if (open)
      rounded_framed(s, mr, th->radius_control, th->focus_tint, th->focus);
    else if (hov)
      rounded_box_alpha(s, mr, th->radius_control, th->hover, 1.0f);
    const float mw = text_width(s, open ? 1 : 0, kMenus[i]);
    label_ui(s, floorf(mr.x + (mr.width - mw) * 0.5f), 11.0f, open ? 1 : 0,
             open || hov ? th->text_primary : th->text_secondary, kMenus[i],
             mr.width - 8.0f);
  }

  const float ty = 26.0f, th_h = 26.0f;
  button(s, area(10, ty, 76, th_h), COMMAND, MT_ECMD_SAVE_SCENE, 5, "Save",
         false);
  box(s, area(92, 28, 1, 22), th->separator);
  for (int i = 0; i < 3; ++i)
    button(s, area(98 + (float)i * 34.0f, ty, 30, th_h), TOOL, i, i + 9, NULL,
           s->app.tool == (MtEditorTool)i);
  box(s, area(202, 28, 1, 22), th->separator);
  button(s, area(208, ty, 88, th_h), COMMAND, MT_ECMD_ADD_NODE, 0, "Object",
         false);
  box(s, area(302, 28, 1, 22), th->separator);
  button(s, area(308, ty, 30, th_h), COMMAND, MT_ECMD_UNDO, 1, NULL, false);
  button(s, area(342, ty, 30, th_h), COMMAND, MT_ECMD_REDO, 2, NULL, false);

  const bool playing = s->app.playing;
  const bool paused = playing && s->app.preview.mode == MT_PREVIEW_PAUSED;
  const float core_w = 108.0f;
  const float transport_w = playing ? 168.0f : core_w;
  const float tx = floorf((tw - core_w) * 0.5f);
  box(s, area(tx - 7, 28, 1, 22), th->separator);
  if (!playing) {
    ui_button(s, area(tx, ty, 34, th_h), COMMAND, MT_ECMD_TOGGLE_PLAY, 4, NULL,
              false, false, BTN_PLAY);
    ui_button(s, area(tx + 38, ty, 32, th_h), PREVIEW_PAUSE, 0, 20, NULL, false,
              true, BTN_PAUSE);
    ui_button(s, area(tx + 74, ty, 34, th_h), COMMAND, MT_ECMD_TOGGLE_PLAY, 18,
              NULL, false, true, BTN_STOP);
  } else {
    if (paused) {
      ui_button(s, area(tx, ty, 34, th_h), PREVIEW_PAUSE, 0, 4, NULL, false,
                false, BTN_PLAY);
    } else {
      rounded_framed(s, area(tx, ty, 34, th_h), th->radius_control,
                     th->play_tint, th->play);
      icon_md(s, 4, tx + (34.0f - th->icon_md) * 0.5f,
              ty + (th_h - th->icon_md) * 0.5f, th->play);
    }
    ui_button(s, area(tx + 38, ty, 32, th_h), PREVIEW_PAUSE, 0, 20, NULL,
              paused, false, BTN_PAUSE);
    ui_button(s, area(tx + 74, ty, 34, th_h), COMMAND, MT_ECMD_TOGGLE_PLAY, 18,
              NULL, true, false, BTN_STOP);
    ui_button(s, area(tx + 112, ty, 56, th_h), PREVIEW_STEP, 0, -1, "Step",
              false, false, BTN_DEFAULT);
  }
  box(s, area(tx + transport_w + 6, 28, 1, 22), th->separator);

  button(s, area(tw - 130, ty, 32, th_h), COMMAND, MT_ECMD_LOAD_SCENE, 6, NULL,
         false);
  box(s, area(tw - 92, 28, 1, 22), th->separator);
  button(s, area(tw - 86, ty, 76, th_h), COMMAND, MT_ECMD_TOGGLE_SNAP, 3,
         "Snap", s->app.grid_snap);

  const MtRect v = l.viewport;
  box(s, area(v.x, v.y - 40, v.width, 40), th->panel);
  box(s, area(v.x, v.y - 40, v.width, 1), th->separator);
  box(s, area(v.x, v.y - 1, v.width, 1), th->separator);
  icon_md(s, 7, v.x + 12, v.y - 28, th->focus);

  char title_buf[160];
  const char *scene_base = SDL_strrchr(s->scene_path, '/');
  scene_base = scene_base ? scene_base + 1 : s->scene_path;
  char scene_short[64] = "";
  if (s->has_project && scene_base[0]) {
    SDL_strlcpy(scene_short, scene_base, sizeof(scene_short));
    char *dot = SDL_strstr(scene_short, ".mtscene");
    if (dot)
      *dot = '\0';
  }
  const char *base_title = s->app.playing   ? "Preview"
                           : s->has_project ? s->project.name
                                            : "Sample Scene";
  if (s->has_project && !s->app.playing && scene_short[0]) {
    SDL_snprintf(title_buf, sizeof(title_buf),
                 studio_dirty(s) ? "%s / %s *" : "%s / %s", base_title,
                 scene_short);
  } else if (studio_dirty(s) && !s->app.playing) {
    SDL_snprintf(title_buf, sizeof(title_buf), "%s *", base_title);
  } else {
    SDL_strlcpy(title_buf, base_title, sizeof(title_buf));
  }
  const float end = v.x + v.width;
  const bool show_scene_btns =
      s->has_project && !s->app.playing && v.width >= 400.0f;
  const bool show_next_btn =
      show_scene_btns && s->project_scene_count > 1 && v.width >= 500.0f;
  const bool show_zoom_lbl = v.width >= 310.0f;
  const bool show_cam_btns = v.width >= 260.0f;
  float rx = end - 8.0f;
  char zoom[32];
  SDL_snprintf(zoom, sizeof(zoom), "%d%%",
               (int)roundf(s->app.camera.zoom / s->home_zoom * 100.0f));
  if (show_zoom_lbl) {
    label_numeric(s, rx, v.y - 20, 1, th->text_secondary, zoom, 48.0f);
    rx -= 52.0f;
  }
  if (show_cam_btns) {
    rx -= 30.0f;
    button(s, area(rx, v.y - 33, 30, 26), CENTER, 0, 17, NULL, false);
    rx -= 34.0f;
    button(s, area(rx, v.y - 33, 30, 26), BACKDROP, 0, 13, NULL, s->sky);
    rx -= 8.0f;
  }
  if (v.width >= 180.0f) {
    rx -= 54.0f;
    button(s, area(rx, v.y - 33, 54, 26), PROJECT_OPEN, 0, -1, "Open",
           s->has_project);
    rx -= 52.0f;
    button(s, area(rx, v.y - 33, 48, 26), PROJECT_NEW, 0, -1, "New", false);
    rx -= 4.0f;
  }
  if (show_scene_btns) {
    rx -= 70.0f;
    button(s, area(rx, v.y - 33, 70, 26), SCENE_NEW, 0, -1, "+ Scene", false);
    rx -= 4.0f;
  }
  if (show_next_btn) {
    rx -= 92.0f;
    button(s, area(rx, v.y - 33, 92, 26), SCENE_NEXT, 0, -1, "Next Scene",
           false);
    rx -= 4.0f;
  }
  const float title_limit = fmaxf(0.0f, rx - (v.x + 36.0f) - 6.0f);
  if (title_limit >= 24.0f)
    label(s, v.x + 36, v.y - 20, 1,
          studio_dirty(s) && !s->app.playing ? th->pause : th->text_primary,
          title_buf, title_limit);
}

static int find_node_index(const MtEditorScene *scene, uint64_t id) {
  if (!id)
    return -1;
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return (int)i;
  return -1;
}

typedef struct {
  int index;
  int depth;
} TreeRow;

static void tree_collect(const MtEditorScene *scene, uint64_t parent_id,
                         int depth, bool *visited, TreeRow *rows, int *count,
                         int cap) {
  if (depth > 8)
    return;
  for (size_t i = 0; i < scene->count && *count < cap; ++i) {
    if (visited[i])
      continue;
    const uint64_t pid = scene->nodes[i].parent_id;
    const bool match = parent_id == 0
                           ? (pid == 0 || find_node_index(scene, pid) < 0)
                           : (pid == parent_id);
    if (!match)
      continue;
    visited[i] = true;
    rows[(*count)++] = (TreeRow){(int)i, depth};
    tree_collect(scene, scene->nodes[i].id, depth + 1, visited, rows, count,
                 cap);
  }
}

static bool tree_name_matches(const char *name, const char *query) {
  if (!query || !query[0])
    return true;
  if (!name || !name[0])
    return false;
  const size_t qlen = SDL_strlen(query);
  for (const char *p = name; *p; ++p) {
    size_t k = 0;
    while (k < qlen && p[k]) {
      unsigned char a = (unsigned char)p[k];
      unsigned char b = (unsigned char)query[k];
      if (a >= 'A' && a <= 'Z')
        a = (unsigned char)(a + 32);
      if (b >= 'A' && b <= 'Z')
        b = (unsigned char)(b + 32);
      if (a != b)
        break;
      ++k;
    }
    if (k == qlen)
      return true;
  }
  return false;
}

static void tree(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  const MtRect r = s->layout.hierarchy;
  const float x = r.x;
  box(s, r, th->panel);
  box(s, area(x, r.y, r.width, 34), th->surface);
  box(s, area(x, r.y, r.width, 1),
      s->picking_parent ? th->focus : th->separator);
  box(s, area(x, r.y + 34, r.width, 1), th->separator);
  icon_md(s, 7, x + 12, r.y + 9,
          s->picking_parent ? th->focus : th->text_secondary);
  label_ui(s, x + 34, r.y + 17, 1,
           s->picking_parent ? th->text_primary : th->text_primary,
           s->picking_parent ? "Pick Parent" : "Outliner", r.width - 84.0f);

  const bool has_filter = s->tree_filter[0] != '\0';
  const float search_w = has_filter ? r.width - 42.0f : r.width - 16.0f;
  const MtRect search_box = area(x + 8, r.y + 40, search_w, 24);
  const bool search_hover = hot(s, search_box, TREE_SEARCH, 0);
  if (s->searching_tree)
    focus_framed(s, search_box, th->radius_control, th->background);
  else
    rounded_framed(s, search_box, th->radius_control,
                   search_hover ? th->hover : th->background, th->border);
  label(s, search_box.x + 8, search_box.y + 12, 0,
        has_filter ? th->text_primary : th->text_muted,
        has_filter ? s->tree_filter : "Search...", search_box.width - 14);
  if (has_filter)
    button(s, area(x + r.width - 30, r.y + 40, 22, 24), TREE_SEARCH_CLEAR, 0,
           -1, "×", false);

  enum { TREE_CAP = 256 };
  TreeRow order[TREE_CAP];
  bool visited[TREE_CAP] = {0};
  int raw_total = 0;
  const int cap = (int)SDL_min(scene->count, (size_t)TREE_CAP);
  tree_collect(scene, 0, 0, visited, order, &raw_total, cap);
  for (int i = 0; i < cap && raw_total < cap; ++i)
    if (!visited[i])
      order[raw_total++] = (TreeRow){i, 0};
  int total = 0;
  for (int i = 0; i < raw_total; ++i) {
    if (tree_name_matches(scene->nodes[order[i].index].name, s->tree_filter))
      order[total++] = order[i];
  }
  char number[32];
  if (s->multi_sel_count > 1)
    SDL_snprintf(number, sizeof(number), "%d/%zu", s->multi_sel_count,
                 scene->count);
  else if (has_filter)
    SDL_snprintf(number, sizeof(number), "%d/%zu", total, scene->count);
  else
    SDL_snprintf(number, sizeof(number), "%zu", scene->count);
  label_numeric(s, x + r.width - 12.0f, r.y + 17, 1,
                (has_filter || s->multi_sel_count > 1) ? th->text_primary
                                                       : th->text_secondary,
                number, 48.0f);

  const int rows = SDL_max(1, (int)((r.height - 132) / 32));
  s->row = SDL_clamp(s->row, 0, SDL_max(0, total - rows));
  for (int j = 0; j < rows && s->row + j < total; ++j) {
    const int i = order[s->row + j].index;
    const int depth = has_filter ? 0 : SDL_min(order[s->row + j].depth, 4);
    const float indent = (float)depth * 12.0f;
    const MtEditorNode *n = &scene->nodes[i];
    const float y = r.y + 72 + (float)j * 32;
    const MtRect item = area(x + 8, y, r.width - 16, 30);
    bool hover = hot(s, item, SELECT, i);
    const bool primary = (size_t)i == s->app.selected;
    const bool multi = studio_is_selected(s, n->id);
    const bool selected = primary || multi;
    if (selected) {
      rounded_framed(s, item, th->radius_control,
                     hover ? th->focus_hover : th->focus_tint,
                     primary ? th->focus : th->pause);
      left_accent_bar(s, item, primary ? th->focus : th->pause);
    } else if (hover) {
      rounded_framed(s, item, th->radius_control, th->hover, th->border);
    } else if (j % 2 == 1) {
      rounded_box_alpha(s, item, th->radius_control, th->surface, 0.55f);
    }
    if (primary) {
      s->focus_rect = item;
      s->focus_visible = true;
    }
    if (depth > 0) {
      box(s, area(x + 13 + indent - 8, y + 4, 1, 14),
          selected ? th->focus : th->separator);
      box(s, area(x + 13 + indent - 8, y + 17, 7, 1),
          selected ? th->focus : th->separator);
    }
    Media *m = studio_find(s, n->asset);
    rounded_framed(s, area(x + 16 + indent, y + 3, 24, 24), th->radius_control,
                   th->background, selected ? th->focus : th->border);
    thumbnail(s, m, area(x + 18 + indent, y + 5, 20, 20));
    label(s, x + 46 + indent, y + 15, selected ? 1 : 0,
          selected     ? th->text_primary
          : n->visible ? th->text_primary
                       : th->text_muted,
          n->name, fmaxf(20.0f, r.width - 108.0f - indent));
    const bool locked = studio_is_locked(s, n->id);
    const MtRect lock_r = area(x + r.width - 58, y + 1, 22, 28);
    const bool lhover = hot(s, lock_r, LOCK_NODE, i);
    lock_icon(s, lock_r.x + 4.0f, lock_r.y + 7.0f, locked,
              locked     ? th->pause
              : lhover   ? th->text_primary
              : selected ? th->text_secondary
                         : th->text_muted);
    const MtRect vis_r = area(x + r.width - 34, y + 1, 24, 28);
    hover = hot(s, vis_r, VISIBLE, i);
    icon_sm(s, n->visible ? 8 : 23, vis_r.x + 5.0f, vis_r.y + 7.0f,
            hover        ? th->text_primary
            : n->visible ? th->text_secondary
                         : th->text_muted);
  }

  const float base = r.y + r.height - 44;
  box(s, area(x, base - 8, r.width, r.y + r.height - (base - 8)), th->surface);
  box(s, area(x, base - 8, r.width, 1), th->separator);
  box(s, area(s->swap_sides ? x : x + r.width - 1, r.y, 1, r.height),
      th->separator);
  const float half = floorf((r.width - 20.0f) * 0.5f);
  ui_button(s, area(x + 8.0f, base, half, 32.0f), SHELL_PANEL, 9, -1,
            "Outliner", !s->hide_left, false, BTN_TAB);
  ui_button(s, area(x + 12.0f + half, base, r.width - 20.0f - half, 32.0f),
            SHELL_PANEL, 10, -1, "Inspector", !s->hide_right, false, BTN_TAB);

  if (s->app.tool != MT_ETOOL_SELECT) {
    const float sub_y = base - 38.0f;
    const float lw = floorf((r.width - 20.0f) * 0.60f);
    const float rw = (r.width - 20.0f) - lw - 4.0f;
    button(s, area(x + 8.0f, sub_y, lw, 26.0f), TILE_LAYER, 0, -1,
           s->tile_layer ? "Layer: Front" : "Layer: Back", s->tile_layer != 0);
    button(s, area(x + 12.0f + lw, sub_y, rw, 26.0f), TILE_ERASE, 0, -1,
           s->tile_erase ? "Eraser" : "Brush", s->tile_erase);
  }
}

static void inspector(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  const MtRect r = s->layout.inspector;
  const float x = r.x + 12.0f, w = r.width - 24.0f, y = r.y;
  const float bx = s->swap_sides ? r.x : r.x + 1.0f;
  const float bw_bar = r.width - 1.0f;
  box(s, r, th->panel);
  box(s, area(bx, r.y, bw_bar, 40), th->surface);
  box(s, area(r.x, r.y, r.width, 1), th->separator);
  icon_md(s, 15, x, y + 12, th->text_secondary);
  label_ui(s, x + 24, y + 20, 1, th->text_primary, "Inspector", w - 24);
  box(s, area(r.x, y + 40, r.width, 1), th->separator);
  box(s, area(s->swap_sides ? r.x + r.width - 1 : r.x, r.y, 1, r.height),
      th->separator);

  if (s->app.selected >= scene->count) {
    label(s, x, y + 72, 0, th->text_muted, "Select an object", w);
    if (!s->app.playing && s->has_project) {
      float py = y + 104;
      if (s->last_prefab_path[0]) {
        button(s, area(x, py, w, 28), PREFAB_PLACE, 0, -1, "+ Prefab", false);
        py += 36;
      }
      if (s->prefab_ref_count > 0)
        button(s, area(x, py, w, 28), PREFAB_SYNC, 0, -1, "Sync", false);
    }
    return;
  }

  const MtEditorNode *n = &scene->nodes[s->app.selected];
  const MtTransform2 t = n->transform;
  Media *m = studio_find(s, n->asset);
  const MtRect field = area(x, y + 52, w - 84.0f, 32);
  bool hover = hot(s, field, RENAME, 0);
  const bool renaming = s->editing && s->edit_field < 0;
  if (renaming)
    focus_framed(s, field, th->radius_control, th->background);
  else
    rounded_framed(s, field, th->radius_control,
                   hover ? th->hover : th->background, th->border);
  icon_sm(s, 22, x + 8, y + 61, th->focus);
  label(s, x + 28, y + 68, 1, th->text_primary, renaming ? s->input : n->name,
        field.width - 34.0f);
  button(s, area(x + w - 80.0f, y + 52, 46, 32), DUPLICATE_NODE, 0, -1, "Copy",
         false);
  button(s, area(x + w - 30.0f, y + 52, 30, 32), COMMAND, MT_ECMD_DELETE_NODE,
         16, NULL, false);

  const int pindex = find_node_index(scene, n->parent_id);
  const char *pname = s->picking_parent ? "Pick in Outliner..."
                      : pindex >= 0     ? scene->nodes[pindex].name
                                        : "Root";
  label_ui(s, x, y + 105, 0, th->text_secondary, "Parent", 60);
  const bool has_parent = n->parent_id != 0;
  const float pw = has_parent ? w - 94.0f : w - 64.0f;
  const MtRect pbox = area(x + 64, y + 91, pw, 28);
  hover = hot(s, pbox, PARENT_PICK, 0);
  if (s->picking_parent)
    focus_framed(s, pbox, th->radius_control, th->focus_tint);
  else
    rounded_framed(s, pbox, th->radius_control,
                   hover ? th->hover : th->background, th->border);
  label(s, x + 72, y + 105, s->picking_parent ? 1 : 0,
        s->picking_parent ? th->text_primary
        : has_parent      ? th->text_primary
                          : th->text_muted,
        pname, pw - 14.0f);
  if (has_parent)
    button(s, area(x + w - 26, y + 91, 26, 28), PARENT_CLEAR, 0, -1, "×",
           false);

  box(s, area(bx, y + 128, bw_bar, 28), th->surface);
  box(s, area(r.x, y + 128, r.width, 1), th->separator);
  box(s, area(r.x, y + 156, r.width, 1), th->separator);
  icon_sm(s, 12, x, y + 135, th->focus);
  label_ui(s, x + 22, y + 142, 1, th->text_primary, "Transform", w - 22);

  static const char *const kNames[3] = {"Position", "Scale", "Rotation"};
  const float vals[5] = {t.translation.x, t.translation.y, t.scale.x, t.scale.y,
                         t.radians * 57.29578f};
  const float bw = floorf((w - 70.0f) * 0.5f);
  for (int i = 0; i < 5; ++i) {
    const float fy = y + 164.0f + 36.0f * (float)(i / 2);
    const float fx = x + 64.0f + (float)(i % 2) * (bw + 6.0f);
    if (i % 2 == 0)
      label_ui(s, x, fy + 14.0f, 0, th->text_secondary, kNames[i / 2], 60.0f);
    const MtRect b = area(fx, fy, i == 4 ? w - 64.0f : bw, 28.0f);
    hover = hot(s, b, PROPERTY, i);
    const bool active_edit = s->editing && s->edit_field == i;
    const bool focused = active_edit || s->field == i;
    const uint32_t axis = i == 4  ? th->axis_rotation
                          : i % 2 ? th->axis_y
                                  : th->axis_x;
    if (focused)
      focus_framed(s, b, th->radius_control, th->background);
    else
      rounded_framed(s, b, th->radius_control,
                     hover ? th->hover : th->background, th->border);
    left_accent_bar(s, b, axis);
    label_ui(s, fx + 8.0f, fy + 14.0f, 1, axis,
             i == 4 ? "°" : (i % 2 ? "Y" : "X"), 16.0f);
    char value[40];
    if (active_edit)
      SDL_strlcpy(value, s->input, sizeof(value));
    else
      SDL_snprintf(value, sizeof(value), "%.2f", (double)vals[i]);
    label_numeric(s, b.x + b.width - 8.0f, fy + 14.0f, 0, th->text_primary,
                  value, b.width - 28.0f);
  }

  box(s, area(bx, y + 278, bw_bar, 32), th->surface);
  box(s, area(r.x, y + 278, r.width, 1), th->separator);
  box(s, area(r.x, y + 310, r.width, 1), th->separator);
  icon_sm(s, 13, x, y + 287, th->focus);
  const bool missing_asset = !m || m->broken;
  label_ui(s, x + 22, y + 294, 1, th->text_primary, "Sprite",
           missing_asset && !s->app.playing ? w - 92.0f : w - 22.0f);
  if (missing_asset) {
    s->non_color_error_drawn = true;
    if (!s->app.playing)
      button(s, area(x + w - 66.0f, y + 282, 66.0f, 24.0f), REBIND_ASSET, 0, -1,
             "Rebind", false);
  }
  rounded_framed(s, area(x, y + 318, w, 76), th->radius_card, th->background,
                 missing_asset ? th->stop : th->border);
  thumbnail(s, m, area(x + 10, y + 326, w - 20, 60));
  char asset_lbl[MT_SCENE_ASSET_PATH_MAX + 8];
  SDL_snprintf(asset_lbl, sizeof(asset_lbl), "%s%s",
               missing_asset ? "[!] " : "", n->asset);
  label(s, x, y + 408, 0, missing_asset ? th->stop : th->text_secondary,
        asset_lbl, w);

  box(s, area(bx, y + 428, bw_bar, 32), th->surface);
  box(s, area(r.x, y + 428, r.width, 1), th->separator);
  box(s, area(r.x, y + 460, r.width, 1), th->separator);
  icon_sm(s, 19, x, y + 437, th->focus);
  char rules[80];
  const size_t total = (size_t)s->studio_rule_count + s->app.rule_count;
  SDL_snprintf(rules, sizeof(rules), "Rules · %zu", total);
  label(s, x + 22, y + 444, 1, th->text_primary, rules, w - 22);
  SDL_snprintf(rules, sizeof(rules), "Project %d  ·  Built-in %zu",
               s->studio_rule_count, s->app.rule_count);
  label(s, x, y + 476, 0, th->text_secondary, rules, w);
  if (s->app.playing) {
    SDL_snprintf(rules, sizeof(rules), "Score  %lld",
                 (long long)s->app.preview_score);
    label(s, x, y + 506, 1, th->pause, rules, w);
  } else {
    button(s, area(x, y + 492, w, 32), COMMAND, MT_ECMD_ADD_RULE, 0,
           "Add Score Rule", false);
  }

  if (r.height >= 620) {
    if (!s->app.playing && s->has_project) {
      const float pbw = floorf((w - 8.0f) / 3.0f);
      button(s, area(x, y + 534, pbw, 28), PREFAB_SAVE, 0, -1, "Prefab", false);
      button(s, area(x + pbw + 4.0f, y + 534, pbw, 28), PREFAB_PLACE, 0, -1,
             "+ Prefab", false);
      button(
          s,
          area(x + (pbw + 4.0f) * 2.0f, y + 534, w - (pbw + 4.0f) * 2.0f, 28),
          PREFAB_SYNC, 0, -1, "Sync", false);
      bool is_prefab_inst = false;
      for (int k = 0; k < s->prefab_ref_count; ++k) {
        if (s->prefab_refs[k].node_id == n->id) {
          is_prefab_inst = true;
          break;
        }
      }
      if (is_prefab_inst && r.height >= 690) {
        const float lw = floorf((w - 6.0f) * 0.58f);
        button(s, area(x, y + 568, lw, 28), PREFAB_RESET, 0, -1, "Reset Prefab",
               false);
        button(s, area(x + lw + 6.0f, y + 568, w - lw - 6.0f, 28),
               PREFAB_DETACH, 0, -1, "Detach", false);
      }
    }
    if (s->has_project)
      button(s, area(x, y + r.height - 84, w, 32), EXPORT_GAME, 0, -1,
             "Package Game", false);
    button(s, area(x, y + r.height - 44, w, 32), COMMAND,
           MT_ECMD_EXPORT_MANIFEST, 21, "Export Manifest", false);
  } else if (r.height >= 568) {
    if (s->has_project) {
      const float hw = floorf((w - 6.0f) * 0.5f);
      button(s, area(x, y + r.height - 40, hw, 32), COMMAND,
             MT_ECMD_EXPORT_MANIFEST, 21, "Manifest", false);
      button(s, area(x + hw + 6.0f, y + r.height - 40, w - hw - 6.0f, 32),
             EXPORT_GAME, 0, -1, "Package", false);
    } else {
      button(s, area(x, y + r.height - 40, w, 32), COMMAND,
             MT_ECMD_EXPORT_MANIFEST, 21, "Export Manifest", false);
    }
  }
}

static const char *rule_node_name(const Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (s->app.scene.nodes[i].id == id)
      return s->app.scene.nodes[i].name;
  return id ? "Missing object" : "Scene";
}

static void rule_browser(Studio *s, float w, float y, float height) {
  const StudioTheme *th = studio_theme_current();
  button(s, area(12, y + 44, 68, 24), RULE_ADD_MOVE, 0, -1, "+ Move", false);
  button(s, area(84, y + 44, 94, 24), RULE_ADD_COLLIDE_AUDIO, 0, -1,
         "+ Hit Audio", false);
  button(s, area(182, y + 44, 92, 24), RULE_ADD_COLLIDE_SCORE, 0, -1,
         "+ Hit Score", false);
  button(s, area(278, y + 44, 80, 24), RULE_ADD_TIMER_SCENE, 0, -1, "+ Restart",
         false);
  button(s, area(362, y + 44, 54, 24), RULE_CLEAR, 0, -1, "Clear", false);
  if (!s->app.playing)
    button(s, area(420, y + 44, 56, 24), RULE_UNDO, 0, -1, "Undo", false);
  button(s, area(480, y + 44, 58, 24), RULE_TRACE_TOGGLE, 0, -1, "Trace",
         s->rule_trace_enabled);

  const int visible = SDL_max(1, (int)((height - 80) / 22));
  const int count = s->studio_rule_count;
  s->offset = SDL_clamp(s->offset, 0, SDL_max(count - visible, 0));
  if (!count) {
    label(s, 16, y + 96, 0, th->text_muted, "Select an object and add a rule.",
          w - 32);
    return;
  }
  if (count > visible) {
    button(s, area(w - 70, y + 9, 28, 24), BROWSER_PREV, 0, -1, "<", false);
    button(s, area(w - 38, y + 9, 28, 24), BROWSER_NEXT, 0, -1, ">", false);
  }
  static const char *const kTrigs[3] = {"Input", "Collide", "Timer"};
  static const char *const kActs[4] = {"Move", "Audio", "Scene", "+10 Score"};
  for (int j = 0; j < visible && j + s->offset < count; ++j) {
    const int i = j + s->offset;
    const StudioRule *r = &s->studio_rules[i];
    const char *trigger = r->trigger >= 0 && r->trigger <= SR_TRIG_TIMER
                              ? kTrigs[r->trigger]
                              : "Invalid";
    const char *action = r->effect >= 0 && r->effect <= SR_ACT_ADD_SCORE
                             ? kActs[r->effect]
                             : "Invalid";
    char num[12], detail[320], value[40] = "";
    SDL_snprintf(num, sizeof(num), "%d", i + 1);
    const MtEditorScene *sc =
        s->app.playing ? &s->app.preview.runtime : &s->app.scene;
    const bool bad_src =
        (r->trigger == SR_TRIG_INPUT || r->trigger == SR_TRIG_COLLIDE) &&
        find_node_index(sc, r->source_id) < 0;
    const bool bad_dst =
        r->trigger == SR_TRIG_COLLIDE && find_node_index(sc, r->target_id) < 0;
    Media *wav =
        r->effect == SR_ACT_PLAY_AUDIO ? studio_find(s, r->payload) : NULL;
    const bool bad_wav =
        r->effect == SR_ACT_PLAY_AUDIO && (!wav || !wav->audio || wav->broken);
    const bool row_err = bad_src || bad_dst || bad_wav || r->trigger < 0 ||
                         r->trigger > SR_TRIG_TIMER || r->effect < 0 ||
                         r->effect > SR_ACT_ADD_SCORE;
    if (row_err)
      s->non_color_error_drawn = true;
    const char *name = rule_node_name(s, r->source_id);
    const char *prefix = bad_dst   ? "[!] Missing target: "
                         : bad_src ? "[!] Missing source: "
                         : bad_wav ? "[!] Missing audio: "
                         : row_err ? "[!] "
                                   : "";
    if (r->trigger == SR_TRIG_COLLIDE)
      SDL_snprintf(detail, sizeof(detail), "%s%s + %s   %s", prefix, name,
                   rule_node_name(s, r->target_id), r->payload);
    else if (r->trigger == SR_TRIG_TIMER) {
      SDL_snprintf(detail, sizeof(detail), "%s%s", prefix,
                   SDL_strcmp(r->payload, "restart") == 0 ? "Restart"
                                                          : r->payload);
      SDL_snprintf(value, sizeof(value), "%u ms", r->interval_ms);
    } else {
      SDL_snprintf(detail, sizeof(detail), "%s%s", prefix, name);
      if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE)
        SDL_snprintf(value, sizeof(value), "%.1f u/s", (double)r->speed);
    }
    const float mid = y + 86 + (float)j * 22;
    const bool editable = !s->app.playing;
    const bool has_step =
        (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE) ||
        (r->trigger == SR_TRIG_TIMER && r->effect == SR_ACT_SWITCH_SCENE);
    const bool has_scene =
        r->trigger == SR_TRIG_TIMER && r->effect == SR_ACT_SWITCH_SCENE;
    const bool has_source =
        r->trigger == SR_TRIG_INPUT || r->trigger == SR_TRIG_COLLIDE;
    const bool has_target = r->trigger == SR_TRIG_COLLIDE;
    const bool has_audio =
        r->trigger == SR_TRIG_COLLIDE && r->effect == SR_ACT_PLAY_AUDIO;
    const float detail_w = (has_scene || (value[0] && has_source)) ? w - 586.0f
                           : value[0]                              ? w - 520.0f
                           : has_audio                             ? w - 532.0f
                           : has_target                            ? w - 466.0f
                                                                   : w - 340.0f;
    const MtRect row_r = area(12, mid - 10, w - 24, 20);
    rounded_framed(s, row_r, th->radius_control,
                   row_err ? th->stop_tint : th->surface,
                   row_err ? th->stop : th->border);
    left_accent_bar(s, row_r, row_err ? th->stop : th->focus);
    label_numeric(s, 36, mid, 0, th->text_secondary, num, 20);
    label_ui(s, 46, mid, 1, th->text_primary, trigger, 64);
    label_ui(s, 114, mid, 0, th->text_secondary, action, 82);
    label(s, 200, mid, 0, row_err ? th->stop : th->text_primary, detail,
          SDL_max(60.0f, detail_w + 28.0f));
    if (value[0]) {
      label_numeric(s, w - 138, mid, 0, th->text_primary, value, 92);
      if (editable && has_scene)
        button(s, area(w - 340, mid - 10, 62, 20), RULE_NEXT_SCENE, i, -1,
               "Scene", false);
      else if (editable && has_source)
        button(s, area(w - 340, mid - 10, 62, 20), RULE_NEXT_SOURCE, i, -1,
               "Source", false);
      if (editable && has_step) {
        button(s, area(w - 274, mid - 10, 32, 20), RULE_DECREASE, i, -1, "-",
               false);
        button(s, area(w - 130, mid - 10, 32, 20), RULE_INCREASE, i, -1, "+",
               false);
      }
    } else if (editable && has_target) {
      if (has_audio) {
        button(s, area(w - 294, mid - 10, 62, 20), RULE_NEXT_SOURCE, i, -1,
               "Source", false);
        button(s, area(w - 228, mid - 10, 62, 20), RULE_NEXT_TARGET, i, -1,
               "Target", false);
        button(s, area(w - 162, mid - 10, 60, 20), RULE_NEXT_AUDIO, i, -1,
               "Audio", false);
      } else {
        button(s, area(w - 228, mid - 10, 62, 20), RULE_NEXT_SOURCE, i, -1,
               "Source", false);
        button(s, area(w - 162, mid - 10, 62, 20), RULE_NEXT_TARGET, i, -1,
               "Target", false);
      }
    }
    if (editable) {
      if (i > 0)
        button(s, area(w - 92, mid - 10, 22, 20), RULE_MOVE_UP, i, -1, "^",
               false);
      if (i + 1 < s->studio_rule_count)
        button(s, area(w - 66, mid - 10, 22, 20), RULE_MOVE_DOWN, i, -1, "v",
               false);
      button(s, area(w - 40, mid - 10, 22, 20), RULE_DELETE, i, -1, "×", false);
    }
  }
}

static void browser(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->browser_hint_visible = false;
  s->browser_hint_rect = area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < 120.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  box(s, area(0, y, w, sh), th->panel);
  box(s, area(0, y, w, 40), th->surface);
  box(s, area(0, y, w, 1), th->separator);
  if (s->filter >= 3)
    box(s, area(0, y + 40, w, 1), th->separator);
  icon_sm(s, 6, 12, y + 13, th->focus);
  label_ui(s, 32, y + 20, 1, th->text_primary, "Content Drawer", 110);

  char diag_label[32];
  SDL_snprintf(diag_label, sizeof(diag_label), "Diagnostics %d", s->diag_count);
  const char *tabs[7] = {"All",       "Sprites", "Audio", diag_label,
                         "Animation", "Effects", "Rules"};
  static const float kTabW[7] = {34.0f, 62.0f, 56.0f, 114.0f,
                                 84.0f, 62.0f, 54.0f};
  float tab_x = 146.0f;
  for (int i = 0; i < 7; ++i) {
    ui_button(s, area(tab_x, y + 8.0f, kTabW[i], 24.0f), FILTER, i, -1, tabs[i],
              s->filter == i, false, BTN_TAB);
    tab_x += kTabW[i] + 4.0f;
  }

  if (s->filter == 6) {
    rule_browser(s, w, y, sh);
    return;
  }
  if (s->filter == 5) {
    static const char *const kAlignH[3] = {"Left", "Center", "Right"};
    static const char *const kAlignV[3] = {"Top", "Middle", "Bottom"};
    char t1[48], t2[48], t3[48], t4[48];
    SDL_snprintf(t1, sizeof(t1), "Life: %u ms", s->fx.particle_life_ms);
    SDL_snprintf(t2, sizeof(t2), "Audio: %d%%",
                 (int)roundf(s->fx.audio_volume * 100.0f));
    SDL_snprintf(t3, sizeof(t3), "HUD H: %s", kAlignH[s->fx.hud_h]);
    SDL_snprintf(t4, sizeof(t4), "HUD V: %s", kAlignV[s->fx.hud_v]);
    label(s, 16, y + 58, 0, th->text_primary, t1, 130);
    button(s, area(152, y + 46, 34, 24), FX_LIFE_DEC, 0, -1, "-", false);
    button(s, area(190, y + 46, 34, 24), FX_LIFE_INC, 0, -1, "+", false);
    button(s, area(232, y + 46, 68, 24), FX_BURST, 0, -1, "Burst", false);
    label(s, 16, y + 92, 0, th->text_primary, t2, 130);
    button(s, area(152, y + 80, 34, 24), FX_VOL_DEC, 0, -1, "-", false);
    button(s, area(190, y + 80, 34, 24), FX_VOL_INC, 0, -1, "+", false);
    button(s, area(16, y + 116, 136, 26), FX_HUD_H, 0, -1, t3, false);
    button(s, area(160, y + 116, 136, 26), FX_HUD_V, 0, -1, t4, false);
    if (!s->app.playing)
      button(s, area(304, y + 116, 72, 26), FX_RESET, 0, -1, "Reset", false);
    return;
  }
  if (s->filter == 4) {
    const MtEditorScene *sc =
        s->app.playing ? &s->app.preview.runtime : &s->app.scene;
    const MtEditorNode *sel_node =
        s->app.selected < sc->count ? &sc->nodes[s->app.selected] : NULL;
    const StudioAnimClip *clip =
        sel_node ? studio_anim_bank_find_const(&s->anim_bank, sel_node->id)
                 : NULL;
    const size_t frame_count = clip ? clip->count : s->timeline.count;
    const MtAnimMode mode = clip ? clip->mode : s->timeline.mode;
    if (frame_count == 0)
      s->anim_selected = 0;
    else if (s->anim_selected < 0)
      s->anim_selected = 0;
    else if ((size_t)s->anim_selected >= frame_count)
      s->anim_selected = (int)frame_count - 1;
    button(s, area(12, y + 44, 68, 22), ANIM_ADD, 0, -1, "+ Frame", false);
    button(s, area(84, y + 44, 26, 22), ANIM_MOVE_LEFT, 0, -1, "<", false);
    button(s, area(114, y + 44, 26, 22), ANIM_MOVE_RIGHT, 0, -1, ">", false);
    button(s, area(144, y + 44, 44, 22), ANIM_DEC_MS, 0, -1, "- ms", false);
    button(s, area(192, y + 44, 46, 22), ANIM_INC_MS, 0, -1, "+ ms", false);
    button(s, area(242, y + 44, 52, 22), ANIM_MODE, 0, -1,
           mode == MT_ANIM_LOOP ? "Loop" : "Once", mode == MT_ANIM_LOOP);
    ui_button(s, area(298, y + 44, 50, 22), ANIM_PLAY, 0, -1,
              s->anim_playing ? "Stop" : "Play", s->anim_playing, false,
              s->anim_playing ? BTN_STOP : BTN_PLAY);
    if (!s->app.playing && frame_count > 0)
      button(s, area(352, y + 44, 58, 22), ANIM_DELETE, 0, -1, "Delete", false);
    if (!s->app.playing) {
      if (w >= 480.0f)
        button(s, area(414, y + 44, 58, 22), ANIM_ADD_PNG, 0, -1, "+ PNG",
               false);
      if (w >= 564.0f)
        button(s, area(476, y + 44, 80, 22), ANIM_BIND_PNG, 0, -1, "Bind PNG",
               false);
      if (w >= 648.0f)
        button(s, area(560, y + 44, 80, 22), ANIM_NEXT_PNG, 0, -1, "Next PNG",
               false);
      button(s, area(12, y + 70, 64, 22), ANIM_ADD_ATLAS, 0, -1, "+ Atlas",
             false);
      button(s, area(80, y + 70, 86, 22), ANIM_BIND_ATLAS, 0, -1, "Bind Atlas",
             false);
      button(s, area(170, y + 70, 86, 22), ANIM_NEXT_ATLAS, 0, -1, "Next Atlas",
             false);
      button(s, area(260, y + 70, 92, 22), ANIM_NEXT_ATLAS_FRAME, 0, -1,
             "Next Frame", false);
      button(s, area(356, y + 70, 64, 22), ANIM_RELOAD_ATLAS, 0, -1, "Reload",
             false);
    }
    const int ai = studio_active_atlas_index(s);
    const int afi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    int broken_atlas = -1;
    for (int k = 0; k < s->atlas_count; ++k) {
      if (s->atlases[k].broken) {
        broken_atlas = k;
        break;
      }
    }
    const float info_x = s->app.playing ? 12.0f : 428.0f;
    const float info_w = fmaxf(80.0f, w - info_x - 12.0f);
    if (!s->app.playing && ai >= 0 && afi >= 0) {
      const StudioAtlas *at = &s->atlases[ai];
      const StudioAtlasFrame *af = &at->frames[afi];
      rounded_framed(s, area(info_x, y + 73, 18, 16), 3.0f, th->background,
                     th->border);
      thumbnail_tex(s, af->texture, af->aspect,
                    area(info_x + 1, y + 74, 16, 14));
      char atlas_info[192];
      SDL_snprintf(atlas_info, sizeof(atlas_info),
                   "Atlas: %s#%s (%dx%d · %d,%d)", at->name, af->id, af->w,
                   af->h, af->x, af->y);
      label(s, info_x + 22.0f, y + 81, 0, th->text_primary, atlas_info,
            fmaxf(40.0f, info_w - 24.0f));
    } else if (!s->app.playing && broken_atlas >= 0) {
      s->non_color_error_drawn = true;
      char err_info[192];
      SDL_snprintf(err_info, sizeof(err_info), "[!] Broken atlas: %s",
                   s->atlases[broken_atlas].name);
      label(s, info_x, y + 81, 0, th->stop, err_info, info_w);
    } else {
      char obj_info[192];
      const int pi = studio_active_png_index(s);
      if (sel_node && clip) {
        SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · %zu frames (%s)",
                     sel_node->name, clip->count,
                     clip->mode == MT_ANIM_LOOP ? "Loop" : "Once");
      } else if (sel_node && pi >= 0) {
        SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · PNG: %s",
                     sel_node->name, s->media[pi].name);
      } else if (sel_node) {
        SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · No clip",
                     sel_node->name);
      } else {
        SDL_strlcpy(obj_info, "No object selected (scene timeline)",
                    sizeof(obj_info));
      }
      label(s, info_x, y + 81, 0,
            sel_node ? th->text_primary : th->text_secondary, obj_info, info_w);
    }
    if (!frame_count) {
      const char *empty_msg =
          clip       ? "Clip is empty. Click + PNG or + Atlas to add frames."
          : sel_node ? "Click + PNG, + Atlas, or + Frame to add frames."
                     : "Click + Frame to add a timeline frame.";
      label(s, 16, y + 128, 0, th->text_muted, empty_msg,
            fmaxf(120.0f, w - 32.0f));
      return;
    }
    bool rt_active = false;
    size_t rt_current = 0;
    if (s->app.playing && clip) {
      for (int k = 0; k < s->anim_runtime_count; ++k) {
        if (s->anim_runtime[k].node_id == clip->node_id &&
            s->anim_runtime[k].active) {
          rt_active = true;
          rt_current = s->anim_runtime[k].state.current;
          break;
        }
      }
    }
    const int cols = SDL_max(1, (int)((w - 24) / 86));
    for (size_t j = 0; j < frame_count && (int)j < cols; ++j) {
      const MtAnimFrame f = clip ? clip->frames[j] : s->timeline.frames[j];
      const MtRect card = area(12 + (float)j * 86, y + 96, 80, 70);
      const bool hover = hot(s, card, ANIM_SELECT, (int)j);
      const bool active =
          s->app.playing
              ? (rt_active && rt_current == j)
              : (s->anim_playing &&
                 ((clip && s->anim_preview_node_id == clip->node_id) ||
                  (!clip && s->anim_preview_node_id == 0)) &&
                 s->anim_state.current == j);
      const bool sel = (int)j == s->anim_selected;
      char t2[24];
      SDL_snprintf(t2, sizeof(t2), "%llu ms",
                   (unsigned long long)(f.duration_ns / UINT64_C(1000000)));
      if (clip) {
        const StudioAnimFrameSource *src = &clip->sources[j];
        if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
          const StudioAtlasFrame *af = studio_atlas_find_frame(
              s, src->data.atlas.atlas_path, src->data.atlas.frame_id);
          const bool miss = !af || !af->texture.id;
          if (miss)
            s->non_color_error_drawn = true;
          rounded_framed(s, card, th->radius_card,
                         active  ? th->play_tint
                         : sel   ? th->focus_tint
                         : hover ? th->hover
                                 : th->surface,
                         miss     ? th->stop
                         : active ? th->play
                         : sel    ? th->focus
                                  : th->border);
          if (sel || active)
            left_accent_bar(s, card, active ? th->play : th->focus);
          rounded_framed(s, area(card.x + 6, card.y + 4, 68, 32),
                         th->radius_control, th->background,
                         miss ? th->stop : th->border);
          if (af)
            thumbnail_tex(s, af->texture, af->aspect,
                          area(card.x + 8, card.y + 6, 64, 28));
          else
            icon_sm(s, 13, card.x + 33, card.y + 13, th->stop);
          label(s, card.x + 6, card.y + 45, 1,
                miss ? th->stop : th->text_primary,
                miss ? "[!] Missing" : af->id, 68);
          label_numeric(s, card.x + card.width - 6, card.y + 59, 0,
                        active ? th->text_primary : th->text_secondary, t2, 68);
        } else {
          Media *fm = src->kind == STUDIO_ANIM_SRC_PNG_PATH
                          ? studio_find(s, src->data.png.path)
                          : NULL;
          const bool miss = src->kind == STUDIO_ANIM_SRC_PNG_PATH &&
                            (!fm || fm->broken || fm->audio || !fm->texture.id);
          if (miss)
            s->non_color_error_drawn = true;
          rounded_framed(s, card, th->radius_card,
                         active  ? th->play_tint
                         : sel   ? th->focus_tint
                         : hover ? th->hover
                                 : th->surface,
                         miss     ? th->stop
                         : active ? th->play
                         : sel    ? th->focus
                                  : th->border);
          if (sel || active)
            left_accent_bar(s, card, active ? th->play : th->focus);
          rounded_framed(s, area(card.x + 6, card.y + 4, 68, 32),
                         th->radius_control, th->background,
                         miss ? th->stop : th->border);
          thumbnail(s, fm, area(card.x + 8, card.y + 6, 64, 28));
          label(s, card.x + 6, card.y + 45, 1,
                miss ? th->stop : th->text_primary,
                miss ? "[!] Missing" : (fm ? fm->name : "Frame"), 68);
          label_numeric(s, card.x + card.width - 6, card.y + 59, 0,
                        active ? th->text_primary : th->text_secondary, t2, 68);
        }
      } else {
        rounded_framed(s, card, th->radius_card,
                       active  ? th->play_tint
                       : sel   ? th->focus_tint
                       : hover ? th->hover
                               : th->surface,
                       active ? th->play
                       : sel  ? th->focus
                              : th->border);
        if (sel || active)
          left_accent_bar(s, card, active ? th->play : th->focus);
        char t1[24];
        SDL_snprintf(t1, sizeof(t1), "Frame %u", f.frame_index);
        label(s, card.x + 8, card.y + 24, 1, th->text_primary, t1, 64);
        label_numeric(s, card.x + card.width - 8, card.y + 48, 0,
                      active ? th->text_primary : th->text_secondary, t2, 64);
      }
    }
    return;
  }
  if (s->filter == 3) {
    if (!s->diag_count) {
      label(s, 18, y + 84, 0, th->text_muted, "No preview diagnostics.", 340);
      return;
    }
    const int visible = 4;
    s->offset = SDL_clamp(s->offset, 0, SDL_max(s->diag_count - visible, 0));
    if (s->diag_count > visible) {
      button(s, area(w - 70, y + 8, 28, 24), BROWSER_PREV, 0, -1, "<", false);
      button(s, area(w - 38, y + 8, 28, 24), BROWSER_NEXT, 0, -1, ">", false);
    }
    for (int j = 0; j < visible && j + s->offset < s->diag_count; ++j) {
      const int idx = j + s->offset;
      const MtRect row_r = area(12, y + 46 + (float)j * 29, w - 24, 26);
      const bool hover = hot(s, row_r, DIAG_JUMP, idx);
      rounded_framed(s, row_r, th->radius_control,
                     hover ? th->hover : th->stop_tint, th->stop);
      left_accent_bar(s, row_r, th->stop);
      label(s, row_r.x + 12, row_r.y + 13, 0, th->text_primary,
            s->diags[idx].message, row_r.width - 20);
    }
    return;
  }

  const int columns = (int)((w - 20) / 118);
  const bool has_af = s->asset_filter[0] != '\0';
  int indices[LIB_MAX], count = 0;
  for (int i = 0; i < s->count; ++i) {
    if (s->filter && s->filter != (s->media[i].audio ? 2 : 1))
      continue;
    if (has_af && !SDL_strcasestr(s->media[i].name, s->asset_filter) &&
        !SDL_strcasestr(s->media[i].path, s->asset_filter))
      continue;
    indices[count++] = i;
  }
  s->offset = SDL_clamp(s->offset, 0, SDL_max(count - columns, 0));
  const bool has_arrows = count > columns;
  if (has_arrows) {
    button(s, area(w - 70, y + 8, 28, 24), BROWSER_PREV, 0, -1, "<", false);
    button(s, area(w - 38, y + 8, 28, 24), BROWSER_NEXT, 0, -1, ">", false);
  }
  const float right_edge = has_arrows ? w - 78.0f : w - 12.0f;
  const float search_x = 644.0f;
  const float search_w = 148.0f;
  const float hint_inline_x = search_x + search_w + 8.0f;
  const bool inline_hint = (right_edge - hint_inline_x) >= 120.0f;
  if (inline_hint) {
    box(s, area(0, y + 40, w, 1), th->separator);
    const float sw = has_af ? search_w - 24.0f : search_w;
    const MtRect sb = area(search_x, y + 8, sw, 24);
    const bool shover = hot(s, sb, ASSET_SEARCH, 0);
    if (s->searching_assets)
      focus_framed(s, sb, th->radius_control, th->background);
    else
      rounded_framed(s, sb, th->radius_control,
                     shover ? th->hover : th->background, th->border);
    label(s, sb.x + 8, sb.y + 12, 0, has_af ? th->text_primary : th->text_muted,
          has_af ? s->asset_filter : "Search assets...", sb.width - 12);
    if (has_af)
      button(s, area(search_x + sw + 2, y + 8, 22, 24), ASSET_SEARCH_CLEAR, 0,
             -1, "×", false);
    const float avail = right_edge - hint_inline_x;
    const char *hint =
        avail >= 200.0f ? "Drop PNG or WAV files here" : "Drop PNG / WAV";
    label(s, hint_inline_x, y + 20, 0, th->text_muted, hint, avail);
    s->browser_hint_rect = area(hint_inline_x, y + 12, avail, 18);
    s->browser_hint_visible = true;
  } else {
    box(s, area(0, y + 36, w, 22), th->panel);
    box(s, area(0, y + 58, w, 1), th->separator);
    const float sw = has_af ? 124.0f : 148.0f;
    const MtRect sb = area(12, y + 38, sw, 18);
    const bool shover = hot(s, sb, ASSET_SEARCH, 0);
    if (s->searching_assets)
      focus_framed(s, sb, th->radius_control, th->background);
    else
      rounded_framed(s, sb, th->radius_control,
                     shover ? th->hover : th->background, th->border);
    label(s, sb.x + 6, sb.y + 9, 0, has_af ? th->text_primary : th->text_muted,
          has_af ? s->asset_filter : "Search assets...", sb.width - 10);
    if (has_af)
      button(s, area(12 + sw + 2, y + 38, 22, 18), ASSET_SEARCH_CLEAR, 0, -1,
             "×", false);
    const float hx = 168.0f;
    const float hint_w = SDL_max(120.0f, w - hx - 12.0f);
    label(s, hx, y + 47, 0, th->text_muted, "Drop PNG or WAV files here",
          hint_w);
    s->browser_hint_rect = area(hx, y + 40, hint_w, 14);
    s->browser_hint_visible = true;
  }
  const float card_y = inline_hint ? y + 48.0f : y + 62.0f;
  const float card_h = inline_hint ? 110.0f : 98.0f;
  const float thumb_bg_h = inline_hint ? 74.0f : 62.0f;
  const float thumb_h = inline_hint ? 64.0f : 54.0f;
  const float name_dy = inline_hint ? 94.0f : 83.0f;
  if (!count)
    label(s, 18, card_y + 44.0f, 0, th->text_muted, "No assets in this filter.",
          340);
  for (int j = 0; j < columns && j + s->offset < count; ++j) {
    const int i = indices[j + s->offset];
    Media *m = &s->media[i];
    bool dup_name = false;
    for (int k = 0; k < s->count; ++k) {
      if (k != i && SDL_strcmp(s->media[k].name, m->name) == 0) {
        dup_name = true;
        break;
      }
    }
    const char *caption = m->name;
    if (dup_name)
      caption = SDL_strncmp(m->path, "assets/", 7) == 0 ? m->path + 7 : m->path;
    const float x = 12 + (float)j * 118;
    const MtRect b = area(x, card_y, 108, card_h);
    const bool hover = hot(s, b, ASSET, i);
    const bool selected =
        s->app.selected < s->app.scene.count &&
        SDL_strcmp(s->app.scene.nodes[s->app.selected].asset, m->path) == 0;
    const bool png_picked = !m->audio && !m->broken && s->selected_asset == i;
    rounded_framed(s, b, th->radius_card,
                   selected ? (hover ? th->focus_hover : th->focus_tint)
                   : hover  ? th->hover
                            : th->surface,
                   selected     ? th->focus
                   : png_picked ? th->pause
                   : m->broken  ? th->stop
                                : th->border);
    if (selected || png_picked)
      left_accent_bar(s, b, selected ? th->focus : th->pause);
    rounded_framed(s, area(x + 5, card_y + 4, 98, thumb_bg_h),
                   th->radius_control, th->background,
                   selected     ? th->focus
                   : png_picked ? th->pause
                                : th->border);
    thumbnail(s, m, area(x + 9, card_y + 8, 90, thumb_h));
    label(s, x + 9, card_y + name_dy, selected ? 1 : 0,
          m->broken  ? th->stop
          : selected ? th->text_primary
                     : th->text_primary,
          caption, 90);
  }
}

/** Alt panelde son durum iletilerini en yeni ilk sırayla gösteren Console. */
static void output_log(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->browser_hint_visible = false;
  s->browser_hint_rect = area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < 120.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  box(s, area(0, y, w, sh), th->panel);
  box(s, area(0, y, w, 34), th->surface);
  box(s, area(0, y, w, 1), th->separator);
  box(s, area(0, y + 34, w, 1), th->separator);
  icon_sm(s, 15, 12, y + 10, th->focus);
  label_ui(s, 34, y + 17, 1, th->text_primary, "Console",
           fmaxf(40.0f, w - 180.0f));
  if (w >= 260.0f)
    button(s, area(w - 134.0f, y + 5.0f, 122.0f, 24.0f), SHELL_LOG, 0, -1,
           "Content Drawer", false);
  const int count = SDL_clamp(s->log_count, 0, 6);
  const int max_rows = SDL_clamp((int)((sh - 42.0f) / 20.0f), 1, 6);
  const int rows = SDL_min(count, max_rows);
  if (rows <= 0) {
    label(s, 16, y + 56, 0, th->text_muted, "No console entries yet.",
          fmaxf(40.0f, w - 32.0f));
    return;
  }
  for (int i = 0; i < rows; ++i) {
    const float ry = y + 40.0f + (float)i * 20.0f;
    const MtRect rr = area(12, ry, fmaxf(40.0f, w - 24.0f), 18);
    if (i == 0)
      rounded_box_alpha(s, rr, th->radius_control, th->focus_tint, 0.75f);
    else if (i % 2 == 0)
      rounded_box_alpha(s, rr, th->radius_control, th->surface, 0.55f);
    left_accent_bar(s, rr, i == 0 ? th->focus : th->separator);
    label(s, rr.x + 10, ry + 9, i == 0 ? 1 : 0,
          i == 0 ? th->text_primary : th->text_secondary, s->log_lines[i],
          fmaxf(24.0f, rr.width - 16.0f));
  }
}

/** Açık üst menüye (File/Edit/View/Tools/Help) ait komut listesini çizer. */
static void shell_dropdown(Studio *s) {
  if (s->shell_menu < 1 || s->shell_menu > 5)
    return;
  const StudioTheme *th = studio_theme_current();
  int kept = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    if (s->hits[i].action == SHELL_MENU)
      s->hits[kept++] = s->hits[i];
  }
  s->hit_count = kept;

  typedef struct {
    const char *text;
    const char *shortcut;
    Action action;
    int index;
    bool checked;
    bool separator;
  } MenuItem;
  MenuItem items[12];
  int count = 0;
  static const float kMenuX[5] = {104.0f, 154.0f, 206.0f, 262.0f, 324.0f};
  const float mx = kMenuX[s->shell_menu - 1];

  if (s->shell_menu == 1) {
    items[count++] =
        (MenuItem){"New Project...", "", PROJECT_NEW, 0, false, false};
    items[count++] =
        (MenuItem){"Open Project...", "", PROJECT_OPEN, 0, false, true};
    items[count++] = (MenuItem){"Save Scene",       "S",   COMMAND,
                                MT_ECMD_SAVE_SCENE, false, false};
    items[count++] =
        (MenuItem){"Load Scene", "L", COMMAND, MT_ECMD_LOAD_SCENE, false, true};
    if (s->has_project) {
      items[count++] = (MenuItem){"New Scene", "", SCENE_NEW, 0, false, false};
      if (s->project_scene_count > 1)
        items[count++] =
            (MenuItem){"Next Scene", "", SCENE_NEXT, 0, false, false};
      items[count++] =
          (MenuItem){"Package Game", "", EXPORT_GAME, 0, false, false};
    }
    items[count++] = (MenuItem){"Export Manifest",       "E",   COMMAND,
                                MT_ECMD_EXPORT_MANIFEST, false, false};
  } else if (s->shell_menu == 2) {
    items[count++] =
        (MenuItem){"Undo", "Z", COMMAND, MT_ECMD_UNDO, false, false};
    items[count++] =
        (MenuItem){"Redo", "Y", COMMAND, MT_ECMD_REDO, false, true};
    items[count++] =
        (MenuItem){"Add Object", "N", COMMAND, MT_ECMD_ADD_NODE, false, false};
    items[count++] =
        (MenuItem){"Duplicate", "Ctrl+D", DUPLICATE_NODE, 0, false, false};
    items[count++] = (MenuItem){"Delete Object",     "Del", COMMAND,
                                MT_ECMD_DELETE_NODE, false, true};
    items[count++] =
        (MenuItem){"Snap to Grid",   "G",  COMMAND, MT_ECMD_TOGGLE_SNAP,
                   s->app.grid_snap, false};
  } else if (s->shell_menu == 3) {
    items[count++] =
        (MenuItem){"Outliner", "F9", SHELL_PANEL, 9, !s->hide_left, false};
    items[count++] =
        (MenuItem){"Inspector", "F10", SHELL_PANEL, 10, !s->hide_right, false};
    items[count++] = (MenuItem){"Content Drawer",
                                "F11",
                                SHELL_PANEL,
                                11,
                                !s->hide_bottom && !s->show_log,
                                false};
    items[count++] =
        (MenuItem){"Console", "F7", SHELL_LOG, 0, s->show_log, true};
    items[count++] = (MenuItem){"Swap Side Panels", "F12", SHELL_PANEL, 12,
                                s->swap_sides,      false};
    items[count++] =
        (MenuItem){"Reset Layout", "F8", SHELL_PANEL, 8, false, true};
    items[count++] = (MenuItem){"Grid", "", GRID, 0, s->grid, false};
    items[count++] = (MenuItem){"Selection Gizmo", "",   SHELL_GIZMO, 0,
                                !s->hide_gizmo,    false};
    items[count++] = (MenuItem){"Backdrop", "", BACKDROP, 0, s->sky, false};
    items[count++] = (MenuItem){"Frame Scene", "F", CENTER, 0, false, false};
  } else if (s->shell_menu == 4) {
    items[count++] = (MenuItem){
        "Select Tool", "1", TOOL, 0, s->app.tool == MT_ETOOL_SELECT, false};
    items[count++] = (MenuItem){
        "Tile Brush", "2", TOOL, 1, s->app.tool == MT_ETOOL_TILE_PAINT, false};
    items[count++] = (MenuItem){"Collision Brush",
                                "3",
                                TOOL,
                                2,
                                s->app.tool == MT_ETOOL_COLLIDER_PAINT,
                                true};
    items[count++] = (MenuItem){"Performance HUD", "F1", SHELL_PANEL, 1,
                                s->show_perf_hud,  false};
    items[count++] = (MenuItem){
        "Rule Trace", "F4", RULE_TRACE_TOGGLE, 0, s->rule_trace_enabled, false};
    items[count++] =
        (MenuItem){"Diagnostics", "", FILTER, 3, s->filter == 3, false};
  } else {
    items[count++] =
        (MenuItem){"Console", "F7", SHELL_LOG, 0, s->show_log, false};
    items[count++] =
        (MenuItem){"Reset Layout", "F8", SHELL_PANEL, 8, false, true};
    items[count++] =
        (MenuItem){"Keyboard Shortcuts", "", SHELL_HELP, 1, false, false};
    items[count++] =
        (MenuItem){"About mathot", "", SHELL_HELP, 2, false, false};
  }

  const float mw = 252.0f;
  float mh = 8.0f;
  for (int i = 0; i < count; ++i)
    mh += 26.0f + (items[i].separator ? 5.0f : 0.0f);
  const MtRect card = area(mx, 23.0f, mw, mh);
  rounded_framed(s, card, th->radius_card, th->panel, th->border);

  float ry = card.y + 4.0f;
  for (int i = 0; i < count; ++i) {
    const MtRect rr = area(card.x + 4.0f, ry, mw - 8.0f, 24.0f);
    const bool hov = hot(s, rr, items[i].action, items[i].index);
    const bool has_sc = items[i].shortcut[0] != '\0';
    if (hov) {
      rounded_framed(s, rr, th->radius_control, th->focus_tint, th->focus);
      left_accent_bar(s, rr, th->focus);
    }
    if (items[i].checked)
      box(s, area(rr.x + 6.0f, rr.y + 8.0f, 6.0f, 8.0f),
          hov ? th->text_primary : th->focus);
    label_ui(s, rr.x + 18.0f, rr.y + 12.0f, hov ? 1 : 0, th->text_primary,
             items[i].text, has_sc ? mw - 92.0f : mw - 30.0f);
    if (has_sc)
      label_right(s, rr.x + rr.width - 10.0f, rr.y + 12.0f, 0,
                  hov ? th->text_secondary : th->text_muted, items[i].shortcut,
                  64.0f);
    ry += 26.0f;
    if (items[i].separator) {
      box(s, area(card.x + 8.0f, ry + 2.0f, mw - 16.0f, 1.0f), th->separator);
      ry += 5.0f;
    }
  }
}

static void recovery_banner(Studio *s) {
  if (!s->has_recovery || s->app.playing || s->pending != PENDING_NONE)
    return;
  const StudioTheme *th = studio_theme_current();
  const MtRect vp = s->layout.viewport;
  if (vp.width < 240.0f || vp.height < 80.0f)
    return;
  const float bw = fminf(vp.width - 16.0f, 444.0f);
  const float bh = 36.0f;
  const float bx = floorf(vp.x + (vp.width - bw) * 0.5f);
  const float by = floorf(vp.y + vp.height - bh - 10.0f);
  const MtRect card = area(bx, by, bw, bh);
  rounded_framed(s, card, th->radius_card, th->pause_tint, th->pause);
  left_accent_bar(s, card, th->pause);
  const float btn_w = 78.0f, btn_h = 26.0f, btn_y = by + 5.0f;
  const float discard_x = bx + bw - btn_w - 8.0f;
  const float apply_x = discard_x - btn_w - 6.0f;
  const char *msg =
      bw >= 340.0f ? "[!] Autosave recovery available" : "[!] Autosave found";
  label(s, bx + 12.0f, by + 18.0f, 0, th->text_primary, msg,
        apply_x - (bx + 16.0f));
  ui_button(s, area(apply_x, btn_y, btn_w, btn_h), RECOVERY_APPLY, 0, -1,
            "Recover", true, false, BTN_PRIMARY);
  button(s, area(discard_x, btn_y, btn_w, btn_h), RECOVERY_DISCARD, 0, -1,
         "Discard", false);
  s->recovery_banner_drawn = true;
  s->non_color_error_drawn = true;
}

static void prompt_dialog(Studio *s) {
  if (s->pending == PENDING_NONE)
    return;
  const StudioTheme *th = studio_theme_current();
  const float sw = (float)s->app.width, sh = (float)s->app.height;
  box_alpha(s, area(0, 0, sw, sh), th->background, th->scrim_alpha);
  const float cw = 436.0f, ch = 152.0f;
  const float cx = floorf((sw - cw) * 0.5f);
  const float cy = floorf((sh - ch) * 0.5f);
  const MtRect card = area(cx, cy, cw, ch);
  s->hit_count = 0;
  rounded_framed(s, card, th->radius_card, th->panel, th->pause);
  left_accent_bar(s, card, th->pause);
  label_ui(s, cx + 20, cy + 28, 1, th->text_primary, "Unsaved changes",
           cw - 40);
  const char *detail =
      s->pending == PENDING_QUIT   ? "Save changes before closing the editor?"
      : s->pending == PENDING_LOAD ? "Save changes before reloading the scene?"
                                   : "Save changes before switching projects?";
  label(s, cx + 20, cy + 60, 0, th->text_secondary, detail, cw - 40);
  ui_button(s, area(cx + 20, cy + 100, 124, 32), PROMPT_SAVE, 0, 5, "Save",
            true, false, BTN_PRIMARY);
  button(s, area(cx + 154, cy + 100, 126, 32), PROMPT_DISCARD, 0, -1, "Discard",
         false);
  button(s, area(cx + 290, cy + 100, 126, 32), PROMPT_CANCEL, 0, -1, "Cancel",
         false);
}

static const char *tooltip_for_hit(const Studio *s, Hit h) {
  switch (h.action) {
  case SHELL_MENU:
    return "Open or close menu";
  case SHELL_PANEL:
    if (h.index == 9)
      return "Toggle Outliner  ·  F9";
    if (h.index == 10)
      return "Toggle Inspector  ·  F10";
    if (h.index == 11)
      return "Toggle Content Drawer  ·  F11";
    if (h.index == 12)
      return "Swap side panels  ·  F12";
    if (h.index == 8)
      return "Reset layout  ·  F8";
    return "Toggle Performance HUD  ·  F1";
  case SHELL_LOG:
    return "Toggle Console  ·  F7";
  case SHELL_SPEED:
    return "Cycle camera pan speed (1x / 2x / 0.5x)";
  case SHELL_GIZMO:
    return "Show or hide selection gizmo";
  case SHELL_HELP:
    return "View editor help";
  case TREE_SEARCH:
    return "Search Outliner  ·  Ctrl+F";
  case TREE_SEARCH_CLEAR:
    return "Clear Outliner filter  ·  Esc";
  case ASSET_SEARCH:
    return "Search assets in Content Drawer";
  case ASSET_SEARCH_CLEAR:
    return "Clear asset filter  ·  Esc";
  case RENAME:
    return "Rename object  ·  F2";
  case DUPLICATE_NODE:
    return "Duplicate selected object  ·  Ctrl+D";
  case PARENT_PICK:
    return "Pick parent object in Outliner";
  case PARENT_CLEAR:
    return "Set parent to Root";
  case PROJECT_NEW:
    return "Create a new project in an empty folder";
  case PROJECT_OPEN:
    return "Open a project (.mtproj)";
  case SCENE_NEW:
    return "Create a new scene in this project";
  case SCENE_NEXT:
    return "Switch to next project scene";
  case RECOVERY_APPLY:
    return "Restore scene from autosave";
  case RECOVERY_DISCARD:
    return "Discard autosave and keep current scene";
  case PREFAB_SAVE:
    return "Save selected object as Prefab  ·  Ctrl+P";
  case PREFAB_PLACE:
    return "Place Prefab instance  ·  Ctrl+Shift+P";
  case PREFAB_SYNC:
    return "Sync Prefab changes to scene  ·  Ctrl+Shift+U";
  case PREFAB_RESET:
    return "Reset object to source Prefab  ·  Ctrl+Shift+R";
  case PREFAB_DETACH:
    return "Detach object from Prefab";
  case PREVIEW_PAUSE:
    return "Pause or resume preview  ·  P";
  case PREVIEW_STEP:
    return "Advance one fixed step  ·  .";
  case DIAG_JUMP:
    return "Jump to and select object";
  case ANIM_ADD_PNG:
    return "Add selected PNG to object clip";
  case ANIM_BIND_PNG:
    return "Bind selected PNG to current frame";
  case ANIM_NEXT_PNG:
    return "Select next valid PNG asset";
  case ANIM_ADD_ATLAS:
    return "Add selected atlas frame to object clip";
  case ANIM_BIND_ATLAS:
    return "Bind selected atlas frame to current frame";
  case ANIM_NEXT_ATLAS:
    return "Select next loaded atlas";
  case ANIM_NEXT_ATLAS_FRAME:
    return "Select next stable frame ID in atlas";
  case ANIM_RELOAD_ATLAS:
    return "Reload project atlas files";
  case RULE_TRACE_TOGGLE:
    return "Toggle live rule trace  ·  F4";
  case PROPERTY:
    return "Click to type  ·  Drag horizontally to scrub";
  case ASSET:
    return s->media[h.index].broken  ? "Broken asset file"
           : s->media[h.index].audio ? "Click to preview audio"
                                     : "Drag to viewport or Inspector";
  case TOOL:
    return h.index == 0   ? "Select and move  ·  1"
           : h.index == 1 ? "Paint tiles  ·  2"
                          : "Paint collision  ·  3";
  case LOCK_NODE:
    return "Lock or unlock object  ·  Ctrl+L";
  case VISIBLE:
    return "Show or hide object  ·  H";
  case GRID:
    return "Toggle Grid  ·  [ / ] step size";
  case CENTER:
    return "Frame scene  ·  F  ·  Shift+F selection";
  case BACKDROP:
    return "Show or hide backdrop";
  case EXPORT_GAME:
    return "Package standalone game";
  case REBIND_ASSET:
    return "Rebind missing sprite to valid asset";
  case COMMAND:
    if (h.index == MT_ECMD_SAVE_SCENE)
      return "Save scene  ·  S";
    if (h.index == MT_ECMD_LOAD_SCENE)
      return "Load scene  ·  L";
    if (h.index == MT_ECMD_ADD_NODE)
      return "Add object  ·  N";
    if (h.index == MT_ECMD_DELETE_NODE)
      return "Delete object  ·  Del";
    if (h.index == MT_ECMD_UNDO)
      return "Undo  ·  Z";
    if (h.index == MT_ECMD_REDO)
      return "Redo  ·  Y";
    if (h.index == MT_ECMD_TOGGLE_PLAY)
      return s->app.playing ? "Stop preview  ·  Space"
                            : "Play preview  ·  Space";
    if (h.index == MT_ECMD_TOGGLE_SNAP)
      return "Toggle Snap to Grid  ·  G";
    if (h.index == MT_ECMD_EXPORT_MANIFEST)
      return "Export asset manifest  ·  E";
    break;
  default:
    break;
  }
  return "Right-drag: Pan  ·  Wheel: Zoom";
}

bool studio_draw(Studio *s) {
  const StudioTheme *th = studio_theme_current();
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->recovery_banner_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
  s->ui_clipped_count = 0;
  s->ok = true;
  MtEditorScene *scene =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  viewport(s, scene);
  recovery_banner(s);
  if (!s->hide_left)
    tree(s, scene);
  if (!s->hide_right)
    inspector(s, scene);
  if (!s->hide_bottom) {
    if (s->show_log)
      output_log(s);
    else
      browser(s);
  }
  top(s);

  const MtRect bar = s->layout.statusbar;
  box(s, bar, th->background);
  box(s, area(bar.x, bar.y, bar.width, 1), th->separator);
  ui_button(s, area(bar.x + 8.0f, bar.y + 3.0f, 124.0f, 22.0f), SHELL_PANEL, 11,
            -1, "Content Drawer", !s->hide_bottom && !s->show_log, false,
            BTN_TAB);
  ui_button(s, area(bar.x + 136.0f, bar.y + 3.0f, 74.0f, 22.0f), SHELL_LOG, 0,
            -1, "Console", !s->hide_bottom && s->show_log, false, BTN_TAB);
  box(s, area(bar.x + 216.0f, bar.y + 5.0f, 1.0f, 18.0f), th->separator);

  const float status_x = bar.x + 224.0f;
  const float tooltip_w = 292.0f;
  const float status_limit =
      fmaxf(40.0f, bar.width - tooltip_w - 16.0f - status_x);
  label(s, status_x, bar.y + 14, 0, th->text_secondary, s->app.status,
        status_limit);

  const char *hint = "Right-drag: Pan  ·  Wheel: Zoom";
  for (int i = s->hit_count - 1; i >= 0; --i) {
    const Hit h = s->hits[i];
    if (studio_inside(h.area, s->mouse)) {
      hint = tooltip_for_hit(s, h);
      break;
    }
  }
  label_right(s, bar.x + bar.width - 10.0f, bar.y + 14, 0, th->text_muted, hint,
              tooltip_w);

  const int split =
      s->drag_split ? s->drag_split : studio_splitter_hit(s, s->mouse);
  if (split == 1)
    box(s,
        area((s->swap_sides ? s->layout.hierarchy.x : s->layout.viewport.x) - 1,
             s->layout.hierarchy.y, 3, s->layout.hierarchy.height),
        th->focus);
  else if (split == 2)
    box(s,
        area((s->swap_sides ? s->layout.viewport.x : s->layout.inspector.x) - 1,
             s->layout.inspector.y, 3, s->layout.inspector.height),
        th->focus);
  else if (split == 3)
    box(s,
        area(0, s->layout.viewport.y + s->layout.viewport.height - 1,
             s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x, 3),
        th->focus);
  if (s->drag_asset >= 0)
    thumbnail(s, &s->media[s->drag_asset],
              area(s->mouse.x - 30, s->mouse.y - 30, 60, 60));
  shell_dropdown(s);
  prompt_dialog(s);
  return s->ok;
}
