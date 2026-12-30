#include "gizmo_internal.h"

#define kPi kGizmoPi
#define kRadToDeg kGizmoRadToDeg
#define clampf gizmo_clampf

/* ==================== Viewport kırpmalı çizim yardımcıları ==================
 */

static unsigned clip_outcode(MtRect r, MtVec2 p) {
  unsigned c = 0U;
  if (p.x < r.x)
    c |= 1U;
  else if (p.x > r.x + r.width)
    c |= 2U;
  if (p.y < r.y)
    c |= 4U;
  else if (p.y > r.y + r.height)
    c |= 8U;
  return c;
}

static bool clip_line_to_rect(MtRect r, MtVec2 *a, MtVec2 *b) {
  MtVec2 p0 = *a;
  MtVec2 p1 = *b;
  unsigned c0 = clip_outcode(r, p0);
  unsigned c1 = clip_outcode(r, p1);
  for (int iter = 0; iter < 16; ++iter) {
    if ((c0 | c1) == 0U) {
      *a = p0;
      *b = p1;
      return true;
    }
    if ((c0 & c1) != 0U)
      return false;
    const unsigned out = c0 ? c0 : c1;
    MtVec2 q = {0};
    const float dx = p1.x - p0.x;
    const float dy = p1.y - p0.y;
    if (out & 8U) {
      q.y = r.y + r.height;
      q.x = fabsf(dy) > 1e-6f ? p0.x + dx * (q.y - p0.y) / dy : p0.x;
    } else if (out & 4U) {
      q.y = r.y;
      q.x = fabsf(dy) > 1e-6f ? p0.x + dx * (q.y - p0.y) / dy : p0.x;
    } else if (out & 2U) {
      q.x = r.x + r.width;
      q.y = fabsf(dx) > 1e-6f ? p0.y + dy * (q.x - p0.x) / dx : p0.y;
    } else {
      q.x = r.x;
      q.y = fabsf(dx) > 1e-6f ? p0.y + dy * (q.x - p0.x) / dx : p0.y;
    }
    if (out == c0) {
      p0 = q;
      c0 = clip_outcode(r, p0);
    } else {
      p1 = q;
      c1 = clip_outcode(r, p1);
    }
  }
  return false;
}

static bool clip_rect_to_rect(MtRect clip, MtRect r, MtRect *out) {
  const float x0 = fmaxf(clip.x, r.x);
  const float y0 = fmaxf(clip.y, r.y);
  const float x1 = fminf(clip.x + clip.width, r.x + r.width);
  const float y1 = fminf(clip.y + clip.height, r.y + r.height);
  if (x1 <= x0 || y1 <= y0)
    return false;
  *out = (MtRect){x0, y0, x1 - x0, y1 - y0};
  return true;
}

typedef struct {
  MtLine2 items[256];
  size_t count;
} LineBatch;

static void batch_flush(Studio *s, LineBatch *b) {
  if (b->count == 0)
    return;
  if (mt_renderer_lines(s->renderer, (MtCamera2){.zoom = 1.0f}, b->items,
                        b->count) != MT_SUCCESS)
    s->ok = false;
  b->count = 0;
}

static void batch_line(Studio *s, LineBatch *b, MtRect clip, MtVec2 a, MtVec2 c,
                       float thickness, MtColor color) {
  if (!clip_line_to_rect(clip, &a, &c))
    return;
  if (b->count == 256)
    batch_flush(s, b);
  b->items[b->count++] = (MtLine2){.start = a,
                                   .end = c,
                                   .color = color,
                                   .thickness = thickness,
                                   .screen_space = true};
}

static void batch_rect_fill(Studio *s, LineBatch *b, MtRect clip, MtRect r,
                            MtColor color) {
  MtRect cr = {0};
  if (!clip_rect_to_rect(clip, r, &cr))
    return;
  if (b->count == 256)
    batch_flush(s, b);
  b->items[b->count++] =
      (MtLine2){.start = {cr.x, cr.y + cr.height * 0.5f},
                .end = {cr.x + cr.width, cr.y + cr.height * 0.5f},
                .color = color,
                .thickness = cr.height,
                .screen_space = true};
}

static void batch_rect_border(Studio *s, LineBatch *b, MtRect clip, MtRect r,
                              float bw, MtColor color) {
  batch_rect_fill(s, b, clip, (MtRect){r.x, r.y, r.width, bw}, color);
  batch_rect_fill(s, b, clip, (MtRect){r.x, r.y + r.height - bw, r.width, bw},
                  color);
  batch_rect_fill(s, b, clip, (MtRect){r.x, r.y, bw, r.height}, color);
  batch_rect_fill(s, b, clip, (MtRect){r.x + r.width - bw, r.y, bw, r.height},
                  color);
}

static float gizmo_text_width(const Studio *s, int font, const char *text) {
  float w = 0.0f;
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    w += (float)s->advances[font][g];
  }
  return w;
}

static void draw_text_in_viewport(Studio *s, MtRect clip, float x, float y,
                                  int font, uint32_t rgb, const char *text) {
  if (!text || !text[0])
    return;
  const float tw = gizmo_text_width(s, font, text);
  if (x < clip.x + 2.0f || x + tw > clip.x + clip.width - 2.0f ||
      y - 8.0f < clip.y + 1.0f || y + 8.0f > clip.y + clip.height - 1.0f)
    return;
  const MtColor color = studio_theme_color(rgb, 1.0f);
  MtSprite batch[64];
  size_t count = 0;
  float cx = roundf(x);
  const float cy = roundf(y);
  const char *p = text;
  while (*p) {
    const int g = studio_glyph(SDL_StepUTF8(&p, NULL));
    const int adv = s->advances[font][g];
    if (s->glyph[font][g].id) {
      if (count == 64) {
        if (mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1.0f}, batch,
                                count) != MT_SUCCESS)
          s->ok = false;
        count = 0;
      }
      batch[count++] = (MtSprite){.texture = s->glyph[font][g],
                                  .center = {cx - 1.0f + 12.0f, cy},
                                  .size = {24.0f, 26.0f},
                                  .tint = color,
                                  .screen_space = true};
    }
    cx += (float)adv;
  }
  if (count > 0 && mt_renderer_sprites(s->renderer, (MtCamera2){.zoom = 1.0f},
                                       batch, count) != MT_SUCCESS)
    s->ok = false;
}

static void draw_badge_in_viewport(Studio *s, MtRect clip, float x, float y,
                                   int font, uint32_t border_rgb,
                                   uint32_t text_rgb, const char *text) {
  if (!text || !text[0])
    return;
  const StudioTheme *th = studio_theme_current();
  const float tw = gizmo_text_width(s, font, text);
  const float bw = tw + 12.0f;
  const float bh = 20.0f;
  if (clip.width < bw + 8.0f || clip.height < bh + 8.0f)
    return;
  const float bx =
      roundf(clampf(x, clip.x + 4.0f, clip.x + clip.width - bw - 4.0f));
  const float by =
      roundf(clampf(y, clip.y + 4.0f, clip.y + clip.height - bh - 4.0f));
  const MtRect r = {bx, by, bw, bh};
  LineBatch b = {0};
  batch_rect_fill(s, &b, clip, r,
                  studio_theme_color(th->panel, th->overlay_alpha));
  batch_rect_border(s, &b, clip, r, th->border_width,
                    studio_theme_color(border_rgb, 1.0f));
  batch_flush(s, &b);
  draw_text_in_viewport(s, clip, bx + 6.0f, by + bh * 0.5f, font, text_rgb,
                        text);
}

static void draw_arrow_head(Studio *s, LineBatch *b, MtRect clip, MtVec2 tip,
                            MtVec2 dir, float len, float half_w,
                            MtColor color) {
  const MtVec2 perp = {-dir.y, dir.x};
  const MtVec2 base = {tip.x - dir.x * len, tip.y - dir.y * len};
  const MtVec2 left = {base.x + perp.x * half_w, base.y + perp.y * half_w};
  const MtVec2 right = {base.x - perp.x * half_w, base.y - perp.y * half_w};
  /* Ok ucunu doldurmak için merkezden yanlara sık çizgiler. */
  for (int k = 0; k <= 4; ++k) {
    const float t = (float)k / 4.0f;
    const MtVec2 m = {left.x + (right.x - left.x) * t,
                      left.y + (right.y - left.y) * t};
    batch_line(s, b, clip, tip, m, 2.2f, color);
  }
  batch_line(s, b, clip, left, right, 2.0f, color);
}

static void draw_handle_square(Studio *s, LineBatch *b, MtRect clip,
                               MtVec2 center, float half, MtColor fill,
                               MtColor border_c, float bw) {
  const MtRect r = {roundf(center.x - half), roundf(center.y - half),
                    roundf(half * 2.0f), roundf(half * 2.0f)};
  batch_rect_fill(s, b, clip, r, fill);
  batch_rect_border(s, b, clip, r, bw, border_c);
}

void studio_gizmo_draw(Studio *s, const MtEditorScene *scene) {
  if (!s || !scene || s->app.playing || s->hide_gizmo)
    return;
  const StudioTheme *th = studio_theme_current();
  const MtRect v = s->layout.viewport;
  if (v.width < 16.0f || v.height < 16.0f)
    return;

  LineBatch batch = {0};

  /* Çoklu seçim ikincil çerçeveleri (viewport'a kırpılı). */
  for (size_t k = 0; k < scene->count; ++k) {
    if (k == s->app.selected || !scene->nodes[k].visible ||
        !studio_is_selected(s, scene->nodes[k].id))
      continue;
    MtVec2 p[4];
    bool ok = true;
    for (int i = 0; i < 4; ++i) {
      const MtVec2 q = mt_transform2_point(
          scene->nodes[k].transform,
          (MtVec2){(i == 0 || i == 3) ? -0.5f : 0.5f, i < 2 ? 0.5f : -0.5f});
      if (!studio_gizmo_world_to_screen(s, q, &p[i])) {
        ok = false;
        break;
      }
    }
    if (!ok)
      continue;
    const MtColor mc = studio_theme_color(th->pause, 1.0f);
    for (int i = 0; i < 4; ++i)
      batch_line(s, &batch, v, p[i], p[(i + 1) % 4], 2.0f, mc);
  }

  /* Birincil seçim çerçevesi. */
  const MtEditorNode *sel =
      (s->app.selected < scene->count && scene->nodes[s->app.selected].visible)
          ? &scene->nodes[s->app.selected]
          : NULL;
  const float d = studio_gizmo_window_density(s);
  if (sel) {
    const bool sel_locked = studio_gizmo_node_locked(s, sel->id);
    MtVec2 p[4];
    bool box_ok = true;
    for (int i = 0; i < 4; ++i) {
      const MtVec2 q = mt_transform2_point(
          sel->transform,
          (MtVec2){(i == 0 || i == 3) ? -0.5f : 0.5f, i < 2 ? 0.5f : -0.5f});
      if (!studio_gizmo_world_to_screen(s, q, &p[i])) {
        box_ok = false;
        break;
      }
    }
    if (box_ok) {
      const uint32_t box_rgb = sel_locked ? th->text_muted : th->focus;
      const MtColor box_c = studio_theme_color(box_rgb, 1.0f);
      for (int i = 0; i < 4; ++i)
        batch_line(s, &batch, v, p[i], p[(i + 1) % 4], 2.0f, box_c);
    }
  }

  /* Tile/Collider fırçası etkinken yalnızca seçim çerçevesi gösterilir. */
  StudioGizmoGeom g = {0};
  if (!studio_gizmo_compute(s, &g)) {
    batch_flush(s, &batch);
    return;
  }
  const bool locked = g.locked;
  if (!sel)
    sel = studio_gizmo_primary_for_drag(s);
  if (!sel) {
    batch_flush(s, &batch);
    return;
  }

  /* Çoklu seçim Move kipinde tüm seçili grubun dış zarfını ince göster. */
  if (g.is_group) {
    const float pad = 4.0f * d;
    const MtVec2 gc[4] = {
        {g.group_min_screen.x - pad, g.group_min_screen.y - pad},
        {g.group_max_screen.x + pad, g.group_min_screen.y - pad},
        {g.group_max_screen.x + pad, g.group_max_screen.y + pad},
        {g.group_min_screen.x - pad, g.group_max_screen.y + pad}};
    const MtColor env_c = studio_theme_color(th->focus, 0.55f);
    for (int i = 0; i < 4; ++i)
      batch_line(s, &batch, v, gc[i], gc[(i + 1) % 4], 1.5f * d, env_c);
  }

  const StudioGizmoHandle active_h =
      s->gizmo.active ? s->gizmo.handle : s->gizmo.hover;
  const MtColor bg_c = studio_theme_color(th->background, 1.0f);
  const MtColor hi_c = studio_theme_color(th->text_on_accent, 1.0f);

  if (g.mode == STUDIO_GIZMO_MOVE) {
    const bool hx = !locked && active_h == STUDIO_GIZMO_HANDLE_MOVE_X;
    const bool hy = !locked && active_h == STUDIO_GIZMO_HANDLE_MOVE_Y;
    const bool hf = !locked && active_h == STUDIO_GIZMO_HANDLE_MOVE_FREE;
    const uint32_t x_rgb = locked ? th->text_muted : th->axis_x;
    const uint32_t y_rgb = locked ? th->text_muted : th->axis_y;
    const MtColor xc = studio_theme_color(x_rgb, locked ? 0.65f : 1.0f);
    const MtColor yc = studio_theme_color(y_rgb, locked ? 0.65f : 1.0f);

    /* X ve Y ok gövdeleri (kontrast alt çizgi + ana renk). */
    const MtVec2 x_start = {
        g.origin_screen.x + g.move_x_dir_screen.x * (g.center_half + 1.0f),
        g.origin_screen.y + g.move_x_dir_screen.y * (g.center_half + 1.0f)};
    const MtVec2 y_start = {
        g.origin_screen.x + g.move_y_dir_screen.x * (g.center_half + 1.0f),
        g.origin_screen.y + g.move_y_dir_screen.y * (g.center_half + 1.0f)};
    batch_line(s, &batch, v, x_start, g.move_x_end, (hx ? 5.5f : 4.2f) * d,
               bg_c);
    batch_line(s, &batch, v, x_start, g.move_x_end, (hx ? 3.4f : 2.4f) * d,
               hx ? hi_c : xc);
    draw_arrow_head(s, &batch, v, g.move_x_end, g.move_x_dir_screen, 12.0f * d,
                    5.5f * d, hx ? hi_c : xc);

    batch_line(s, &batch, v, y_start, g.move_y_end, (hy ? 5.5f : 4.2f) * d,
               bg_c);
    batch_line(s, &batch, v, y_start, g.move_y_end, (hy ? 3.4f : 2.4f) * d,
               hy ? hi_c : yc);
    draw_arrow_head(s, &batch, v, g.move_y_end, g.move_y_dir_screen, 12.0f * d,
                    5.5f * d, hy ? hi_c : yc);

    /* Merkez free-drag karesi. */
    const MtColor cfill = locked ? studio_theme_color(th->disabled, 0.85f)
                          : hf   ? studio_theme_color(th->focus, 0.90f)
                                 : studio_theme_color(th->focus_tint, 0.88f);
    const MtColor cedge = locked ? studio_theme_color(th->text_muted, 1.0f)
                          : hf   ? hi_c
                                 : studio_theme_color(th->focus, 1.0f);
    draw_handle_square(s, &batch, v, g.origin_screen, g.center_half, cfill,
                       cedge, (hf ? 2.0f : 1.5f) * d);
    batch_flush(s, &batch);

    /* Okunabilir X ve Y etiketleri. */
    draw_text_in_viewport(s, v,
                          g.move_x_end.x + g.move_x_dir_screen.x * 7.0f * d,
                          g.move_x_end.y + g.move_x_dir_screen.y * 7.0f * d, 1,
                          hx ? th->text_on_accent : x_rgb, "X");
    draw_text_in_viewport(
        s, v, g.move_y_end.x + g.move_y_dir_screen.x * 10.0f * d - 4.0f,
        g.move_y_end.y + g.move_y_dir_screen.y * 10.0f * d, 1,
        hy ? th->text_on_accent : y_rgb, "Y");
  } else if (g.mode == STUDIO_GIZMO_ROTATE) {
    const bool hr = !locked && active_h == STUDIO_GIZMO_HANDLE_ROTATE_RING;
    const uint32_t r_rgb = locked ? th->text_muted : th->axis_rotation;
    const MtColor rc = studio_theme_color(r_rgb, locked ? 0.65f : 1.0f);
    const MtColor ring_c = hr ? hi_c : rc;
    enum { SEGMENTS = 48 };
    for (int i = 0; i < SEGMENTS; ++i) {
      const float a0 = (float)i * (2.0f * kPi / (float)SEGMENTS);
      const float a1 = (float)(i + 1) * (2.0f * kPi / (float)SEGMENTS);
      const MtVec2 s0 = {g.origin_screen.x + cosf(a0) * g.ring_radius,
                         g.origin_screen.y - sinf(a0) * g.ring_radius};
      const MtVec2 s1 = {g.origin_screen.x + cosf(a1) * g.ring_radius,
                         g.origin_screen.y - sinf(a1) * g.ring_radius};
      batch_line(s, &batch, v, s0, s1, (hr ? 5.0f : 3.8f) * d,
                 studio_theme_color(th->background, 0.75f));
      batch_line(s, &batch, v, s0, s1, (hr ? 3.0f : 2.2f) * d, ring_c);
    }

    /* Döndürme sırasında başlangıç açısı referansı ve yay. */
    if (s->gizmo.active && s->gizmo.handle == STUDIO_GIZMO_HANDLE_ROTATE_RING) {
      const float r0 = s->gizmo.start_primary.radians;
      const float dr = s->gizmo.current_delta_rad;
      MtVec2 dir0 = {cosf(r0), -sinf(r0)};
      (void)studio_gizmo_world_axis_screen_dir(s, g.origin_world, g.origin_screen,
                                  (MtVec2){cosf(r0), sinf(r0)}, dir0, &dir0);
      const MtVec2 p0 = {g.origin_screen.x + dir0.x * g.ring_radius,
                         g.origin_screen.y + dir0.y * g.ring_radius};
      batch_line(s, &batch, v, g.origin_screen, p0, 1.5f * d,
                 studio_theme_color(th->text_secondary, 0.75f));
      const int arc_steps = 24;
      const float arc_r = g.ring_radius * 0.65f;
      if (fabsf(dr) > 0.01f) {
        const MtColor arc_c = studio_theme_color(th->focus, 0.9f);
        for (int k = 0; k < arc_steps; ++k) {
          const float t0 = r0 + dr * ((float)k / (float)arc_steps);
          const float t1 = r0 + dr * ((float)(k + 1) / (float)arc_steps);
          MtVec2 u0 = {cosf(t0), -sinf(t0)};
          MtVec2 u1 = {cosf(t1), -sinf(t1)};
          (void)studio_gizmo_world_axis_screen_dir(s, g.origin_world, g.origin_screen,
                                      (MtVec2){cosf(t0), sinf(t0)}, u0, &u0);
          (void)studio_gizmo_world_axis_screen_dir(s, g.origin_world, g.origin_screen,
                                      (MtVec2){cosf(t1), sinf(t1)}, u1, &u1);
          batch_line(s, &batch, v,
                     (MtVec2){g.origin_screen.x + u0.x * arc_r,
                              g.origin_screen.y + u0.y * arc_r},
                     (MtVec2){g.origin_screen.x + u1.x * arc_r,
                              g.origin_screen.y + u1.y * arc_r},
                     2.0f * d, arc_c);
        }
      }
    }

    /* Güncel dönüş kolu ve halka tutamak noktası. */
    batch_line(s, &batch, v, g.origin_screen, g.rotate_knob, 2.0f * d, ring_c);
    draw_handle_square(s, &batch, v, g.rotate_knob, 5.0f * d, ring_c, bg_c,
                       1.5f * d);
    batch_flush(s, &batch);

    /* Canlı açı etiketi (sürükleme sırasında delta + toplam, aksi halde
     * toplam).
     */
    char ang_txt[48];
    const float cur_deg = sel->transform.radians * kRadToDeg;
    if (s->gizmo.active && s->gizmo.handle == STUDIO_GIZMO_HANDLE_ROTATE_RING) {
      const float ddeg = s->gizmo.current_delta_rad * kRadToDeg;
      SDL_snprintf(ang_txt, sizeof(ang_txt), "%+.1f° (%.1f°)", (double)ddeg,
                   (double)cur_deg);
      draw_badge_in_viewport(s, v, g.rotate_knob.x + 10.0f * d,
                             g.rotate_knob.y - 24.0f * d, 1, th->axis_rotation,
                             th->text_primary, ang_txt);
    } else {
      SDL_snprintf(ang_txt, sizeof(ang_txt), "%.1f°", (double)cur_deg);
      draw_badge_in_viewport(s, v, g.rotate_knob.x + 10.0f * d,
                             g.rotate_knob.y - 10.0f * d, 0, th->axis_rotation,
                             th->text_secondary, ang_txt);
    }
  } else {
    /* STUDIO_GIZMO_SCALE: yerel X/Y eksen + 4 orantılı köşe tutamacı. */
    const bool hx = !locked && active_h == STUDIO_GIZMO_HANDLE_SCALE_X;
    const bool hy = !locked && active_h == STUDIO_GIZMO_HANDLE_SCALE_Y;
    const uint32_t x_rgb = locked ? th->text_muted : th->axis_x;
    const uint32_t y_rgb = locked ? th->text_muted : th->axis_y;
    const MtColor xc = studio_theme_color(x_rgb, locked ? 0.65f : 1.0f);
    const MtColor yc = studio_theme_color(y_rgb, locked ? 0.65f : 1.0f);

    batch_line(s, &batch, v, g.origin_screen, g.scale_x_end,
               (hx ? 5.0f : 3.8f) * d, bg_c);
    batch_line(s, &batch, v, g.origin_screen, g.scale_x_end,
               (hx ? 3.2f : 2.2f) * d, hx ? hi_c : xc);
    draw_handle_square(s, &batch, v, g.scale_x_end,
                       g.handle_half + (hx ? 1.5f * d : 0.0f), hx ? hi_c : xc,
                       bg_c, 1.5f * d);

    batch_line(s, &batch, v, g.origin_screen, g.scale_y_end,
               (hy ? 5.0f : 3.8f) * d, bg_c);
    batch_line(s, &batch, v, g.origin_screen, g.scale_y_end,
               (hy ? 3.2f : 2.2f) * d, hy ? hi_c : yc);
    draw_handle_square(s, &batch, v, g.scale_y_end,
                       g.handle_half + (hy ? 1.5f * d : 0.0f), hy ? hi_c : yc,
                       bg_c, 1.5f * d);

    for (int i = 0; i < 4; ++i) {
      const StudioGizmoHandle ch =
          (StudioGizmoHandle)(STUDIO_GIZMO_HANDLE_SCALE_CORNER_0 + i);
      const bool hc = !locked && active_h == ch;
      const MtColor cfill = locked ? studio_theme_color(th->text_muted, 0.7f)
                            : hc   ? hi_c
                                   : studio_theme_color(th->focus, 1.0f);
      draw_handle_square(s, &batch, v, g.corners_screen[i],
                         (hc ? 5.5f : 4.2f) * d, cfill, bg_c, 1.5f * d);
    }
    batch_flush(s, &batch);

    draw_text_in_viewport(s, v,
                          g.scale_x_end.x + g.scale_x_dir_screen.x * 9.0f * d,
                          g.scale_x_end.y + g.scale_x_dir_screen.y * 9.0f * d,
                          1, hx ? th->text_on_accent : x_rgb, "X");
    draw_text_in_viewport(
        s, v, g.scale_y_end.x + g.scale_y_dir_screen.x * 10.0f * d - 4.0f,
        g.scale_y_end.y + g.scale_y_dir_screen.y * 10.0f * d, 1,
        hy ? th->text_on_accent : y_rgb, "Y");
    if (s->gizmo.active) {
      char sc_txt[48];
      SDL_snprintf(sc_txt, sizeof(sc_txt), "%.2f x %.2f",
                   (double)sel->transform.scale.x,
                   (double)sel->transform.scale.y);
      draw_badge_in_viewport(s, v, g.origin_screen.x + 12.0f * d,
                             g.origin_screen.y + 12.0f * d, 0, th->focus,
                             th->text_primary, sc_txt);
    }
  }
}

/* ==================== Camera Bounds (960x600 oyuncu kamerası) ===============
 */

bool studio_camera_bounds_compute(const Studio *s, MtVec2 out_corners_screen[4],
                                  MtRect *out_bounds_screen) {
  if (!s)
    return false;
  const float half_w = (STUDIO_GAME_CAM_W / STUDIO_GAME_CAM_ZOOM) * 0.5f;
  const float half_h = (STUDIO_GAME_CAM_H / STUDIO_GAME_CAM_ZOOM) * 0.5f;
  const MtVec2 world_c[4] = {{-half_w, half_h},
                             {half_w, half_h},
                             {half_w, -half_h},
                             {-half_w, -half_h}};
  MtVec2 scr[4];
  float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
  for (int i = 0; i < 4; ++i) {
    if (!studio_gizmo_world_to_screen(s, world_c[i], &scr[i]))
      return false;
    if (i == 0) {
      min_x = max_x = scr[i].x;
      min_y = max_y = scr[i].y;
    } else {
      if (scr[i].x < min_x)
        min_x = scr[i].x;
      if (scr[i].x > max_x)
        max_x = scr[i].x;
      if (scr[i].y < min_y)
        min_y = scr[i].y;
      if (scr[i].y > max_y)
        max_y = scr[i].y;
    }
  }
  if (out_corners_screen) {
    for (int i = 0; i < 4; ++i)
      out_corners_screen[i] = scr[i];
  }
  if (out_bounds_screen)
    *out_bounds_screen = (MtRect){min_x, min_y, max_x - min_x, max_y - min_y};
  return true;
}

static void draw_dashed_edge(Studio *s, LineBatch *b, MtRect clip, MtVec2 a,
                             MtVec2 c, float dash_len, float gap_len,
                             float thickness, MtColor color) {
  const float total = hypotf(c.x - a.x, c.y - a.y);
  if (total < 1.0f)
    return;
  const float step = fmaxf(4.0f, dash_len + gap_len);
  const float ux = (c.x - a.x) / total;
  const float uy = (c.y - a.y) / total;
  const int max_segs = 128;
  int drawn = 0;
  for (float t = 0.0f; t < total && drawn < max_segs; t += step, ++drawn) {
    const float t1 = fminf(t + dash_len, total);
    batch_line(s, b, clip, (MtVec2){a.x + ux * t, a.y + uy * t},
               (MtVec2){a.x + ux * t1, a.y + uy * t1}, thickness, color);
  }
}

void studio_camera_bounds_draw(Studio *s) {
  if (!s || s->app.playing || !s->show_camera_bounds)
    return;
  const MtRect v = s->layout.viewport;
  if (v.width < 32.0f || v.height < 32.0f)
    return;

  MtVec2 scr[4];
  MtRect bounds = {0};
  if (!studio_camera_bounds_compute(s, scr, &bounds))
    return;

  const StudioTheme *th = studio_theme_current();
  const float d = studio_gizmo_window_density(s);
  const MtColor dash_c = studio_theme_color(th->text_secondary, 0.70f);
  const MtColor corner_c = studio_theme_color(th->text_primary, 0.90f);
  const MtColor cross_c = studio_theme_color(th->text_secondary, 0.45f);
  LineBatch batch = {0};

  for (int i = 0; i < 4; ++i)
    draw_dashed_edge(s, &batch, v, scr[i], scr[(i + 1) % 4], 8.0f * d, 6.0f * d,
                     1.5f * d, dash_c);

  /* Dört köşede okunaklı L-kılavuzları. */
  const float tick =
      fminf(12.0f * d, fminf(bounds.width, bounds.height) * 0.25f);
  for (int i = 0; i < 4; ++i) {
    const MtVec2 prev = scr[(i + 3) % 4];
    const MtVec2 next = scr[(i + 1) % 4];
    const MtVec2 d1 = studio_gizmo_normalize_or(mt_vec2_sub(prev, scr[i]), (MtVec2){1, 0});
    const MtVec2 d2 = studio_gizmo_normalize_or(mt_vec2_sub(next, scr[i]), (MtVec2){0, 1});
    batch_line(s, &batch, v, scr[i],
               (MtVec2){scr[i].x + d1.x * tick, scr[i].y + d1.y * tick},
               2.0f * d, corner_c);
    batch_line(s, &batch, v, scr[i],
               (MtVec2){scr[i].x + d2.x * tick, scr[i].y + d2.y * tick},
               2.0f * d, corner_c);
  }

  /* Kamera merkezi (0, 0) ince artı işareti. */
  MtVec2 center = {0};
  if (studio_gizmo_world_to_screen(s, (MtVec2){0.0f, 0.0f}, &center)) {
    const float cr = 5.0f * d;
    batch_line(s, &batch, v, (MtVec2){center.x - cr, center.y},
               (MtVec2){center.x + cr, center.y}, 1.0f * d, cross_c);
    batch_line(s, &batch, v, (MtVec2){center.x, center.y - cr},
               (MtVec2){center.x, center.y + cr}, 1.0f * d, cross_c);
  }
  batch_flush(s, &batch);

  /* Çerçeve üst-sol veya kırpılmış üst kenarda okunabilir kamera etiketi. */
  MtRect vis = {0};
  if (clip_rect_to_rect(v, bounds, &vis) && vis.width >= 120.0f &&
      vis.height >= 40.0f) {
    const float safe_top = v.y + 46.0f;
    const float ly = vis.y >= safe_top ? (vis.y + 6.0f) : safe_top;
    if (ly + 24.0f <= v.y + v.height - 4.0f) {
      draw_badge_in_viewport(s, v, vis.x + 6.0f, ly, 0, th->border,
                             th->text_secondary, "Camera 960x600");
    }
  }
}

bool studio_gizmo_hint(const Studio *s, char *out, size_t cap) {
  if (!s || !out || cap < 16U || s->app.playing)
    return false;
  if (s->gizmo.active) {
    const MtEditorNode *n = studio_gizmo_primary_node(s);
    if (!n)
      return false;
    switch (s->gizmo.handle) {
    case STUDIO_GIZMO_HANDLE_MOVE_X:
      SDL_snprintf(out, cap, "Move X: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.translation.x);
      return true;
    case STUDIO_GIZMO_HANDLE_MOVE_Y:
      SDL_snprintf(out, cap, "Move Y: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.translation.y);
      return true;
    case STUDIO_GIZMO_HANDLE_MOVE_FREE:
      SDL_snprintf(out, cap,
                   "Move: %.2f, %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.translation.x,
                   (double)n->transform.translation.y);
      return true;
    case STUDIO_GIZMO_HANDLE_ROTATE_RING:
      SDL_snprintf(out, cap,
                   "Rotate: %+.1f° (%.1f°)  ·  Esc or Right-click to cancel",
                   (double)(s->gizmo.current_delta_rad * kRadToDeg),
                   (double)(n->transform.radians * kRadToDeg));
      return true;
    case STUDIO_GIZMO_HANDLE_SCALE_X:
      SDL_snprintf(out, cap, "Scale X: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.scale.x);
      return true;
    case STUDIO_GIZMO_HANDLE_SCALE_Y:
      SDL_snprintf(out, cap, "Scale Y: %.2f  ·  Esc or Right-click to cancel",
                   (double)n->transform.scale.y);
      return true;
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_0:
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_1:
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_2:
    case STUDIO_GIZMO_HANDLE_SCALE_CORNER_3:
      SDL_snprintf(
          out, cap,
          "Scale Uniform: %.2f x %.2f  ·  Esc or Right-click to cancel",
          (double)n->transform.scale.x, (double)n->transform.scale.y);
      return true;
    default:
      return false;
    }
  }
  switch (s->gizmo.hover) {
  case STUDIO_GIZMO_HANDLE_MOVE_X:
    SDL_strlcpy(out, "Move X axis  ·  Drag to move along X", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_MOVE_Y:
    SDL_strlcpy(out, "Move Y axis  ·  Drag to move along Y", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_MOVE_FREE:
    SDL_strlcpy(out, "Free Move  ·  Drag to move in 2D", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_ROTATE_RING:
    SDL_strlcpy(out, "Rotate ring  ·  Drag to rotate around center", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_SCALE_X:
    SDL_strlcpy(out, "Scale X axis  ·  Drag to scale width", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_SCALE_Y:
    SDL_strlcpy(out, "Scale Y axis  ·  Drag to scale height", cap);
    return true;
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_0:
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_1:
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_2:
  case STUDIO_GIZMO_HANDLE_SCALE_CORNER_3:
    SDL_strlcpy(out, "Scale corner  ·  Drag for proportional scale", cap);
    return true;
  default:
    return false;
  }
}

static void collider_cardinal_world(const MtEditorNode *n,
                                    const StudioCollider *c, MtVec2 out[4]) {
  const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                      n->transform.translation.y + c->offset.y};
  const float hx = c->shape == STUDIO_COLLIDER_CIRCLE
                       ? fmaxf(0.05f, c->radius)
                       : fmaxf(0.05f, c->size.x * 0.5f);
  const float hy = c->shape == STUDIO_COLLIDER_CIRCLE
                       ? fmaxf(0.05f, c->radius)
                       : fmaxf(0.05f, c->size.y * 0.5f);
  out[0] = (MtVec2){ctr.x + hx, ctr.y}; /* Right */
  out[1] = (MtVec2){ctr.x - hx, ctr.y}; /* Left */
  out[2] = (MtVec2){ctr.x, ctr.y + hy}; /* Top */
  out[3] = (MtVec2){ctr.x, ctr.y - hy}; /* Bottom */
}

void studio_colliders_draw(Studio *s, const MtEditorScene *scene) {
  if (!s || !scene || s->physics_bank.count <= 0 || s->app.playing)
    return;
  const StudioTheme *th = studio_theme_current();
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const StudioCollider *c =
        studio_physics_bank_find_const(&s->physics_bank, n->id);
    if (!c || c->shape == STUDIO_COLLIDER_NONE)
      continue;
    const bool selected = !s->app.playing && i == s->app.selected;
    const uint32_t col = c->is_trigger ? th->pause
                         : selected    ? th->focus
                                       : th->play;
    const float lw = selected ? 2.0f : 1.5f;
    const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                        n->transform.translation.y + c->offset.y};
    if (c->shape == STUDIO_COLLIDER_BOX) {
      const float hx = fmaxf(0.05f, c->size.x * 0.5f);
      const float hy = fmaxf(0.05f, c->size.y * 0.5f);
      const MtVec2 wc[4] = {{ctr.x - hx, ctr.y - hy},
                            {ctr.x + hx, ctr.y - hy},
                            {ctr.x + hx, ctr.y + hy},
                            {ctr.x - hx, ctr.y + hy}};
      MtVec2 sc[4];
      bool ok = true;
      for (int k = 0; k < 4; ++k) {
        if (!studio_gizmo_world_to_screen(s, wc[k], &sc[k])) {
          ok = false;
          break;
        }
      }
      if (!ok)
        continue;
      if (selected) {
        const float min_x = fminf(sc[0].x, sc[2].x);
        const float min_y = fminf(sc[0].y, sc[2].y);
        const float bw = fabsf(sc[2].x - sc[0].x);
        const float bh = fabsf(sc[2].y - sc[0].y);
        if (bw > 1.0f && bh > 1.0f)
          studio_ui_box_alpha(s, studio_ui_area(min_x, min_y, bw, bh), col,
                              0.08f);
      }
      for (int k = 0; k < 4; ++k)
        studio_ui_stroke(s, sc[k], sc[(k + 1) % 4], lw, col);
    } else if (c->shape == STUDIO_COLLIDER_CIRCLE) {
      const float r = fmaxf(0.05f, c->radius);
      const int segs = 24;
      MtVec2 prev = {0};
      bool has_prev = false;
      for (int k = 0; k <= segs; ++k) {
        const float ang = (float)k * (6.2831853f / (float)segs);
        const MtVec2 wp = {ctr.x + cosf(ang) * r, ctr.y + sinf(ang) * r};
        MtVec2 sp = {0};
        if (studio_gizmo_world_to_screen(s, wp, &sp)) {
          if (has_prev)
            studio_ui_stroke(s, prev, sp, lw, col);
          prev = sp;
          has_prev = true;
        } else {
          has_prev = false;
        }
      }
    } else if (c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
      MtVec2 sc[STUDIO_COLLIDER_MAX_VERTS];
      bool ok = true;
      for (int k = 0; k < c->poly_count && k < STUDIO_COLLIDER_MAX_VERTS; ++k) {
        const MtVec2 wp = {ctr.x + c->poly_verts[k].x,
                           ctr.y + c->poly_verts[k].y};
        if (!studio_gizmo_world_to_screen(s, wp, &sc[k])) {
          ok = false;
          break;
        }
      }
      if (!ok)
        continue;
      for (int k = 0; k < c->poly_count; ++k)
        studio_ui_stroke(s, sc[k], sc[(k + 1) % c->poly_count], lw, col);
    }

    if (selected) {
      if (c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
        for (int h = 0; h < c->poly_count && h < STUDIO_COLLIDER_MAX_VERTS;
             ++h) {
          const MtVec2 wp = {ctr.x + c->poly_verts[h].x,
                             ctr.y + c->poly_verts[h].y};
          MtVec2 hs = {0};
          if (!studio_gizmo_world_to_screen(s, wp, &hs))
            continue;
          const bool active_h = s->collider_drag_handle == h + 1;
          const MtRect hr =
              studio_ui_area(hs.x - 4.0f, hs.y - 4.0f, 8.0f, 8.0f);
          studio_ui_rounded_framed(s, hr, 2.0f, active_h ? col : th->panel,
                                   col);
        }
      } else {
        MtVec2 hw[4];
        collider_cardinal_world(n, c, hw);
        for (int h = 0; h < 4; ++h) {
          MtVec2 hs = {0};
          if (!studio_gizmo_world_to_screen(s, hw[h], &hs))
            continue;
          const bool active_h = s->collider_drag_handle == h + 1;
          const MtRect hr =
              studio_ui_area(hs.x - 4.0f, hs.y - 4.0f, 8.0f, 8.0f);
          studio_ui_rounded_framed(s, hr, 2.0f, active_h ? col : th->panel,
                                   col);
        }
      }
    }
  }
}

int studio_collider_hit_handle(const Studio *s, const MtEditorScene *scene,
                               MtVec2 mouse) {
  if (!s || !scene || s->app.playing || s->app.selected >= scene->count)
    return 0;
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  if (!n->visible || !studio_node_layer_visible(s, n->id) ||
      studio_is_locked(s, n->id) || studio_node_layer_locked(s, n->id))
    return 0;
  const StudioCollider *c =
      studio_physics_bank_find_const(&s->physics_bank, n->id);
  if (!c || c->shape == STUDIO_COLLIDER_NONE)
    return 0;
  if (c->shape == STUDIO_COLLIDER_POLYGON && c->poly_count >= 3) {
    const MtVec2 ctr = {n->transform.translation.x + c->offset.x,
                        n->transform.translation.y + c->offset.y};
    for (int h = 0; h < c->poly_count && h < STUDIO_COLLIDER_MAX_VERTS; ++h) {
      const MtVec2 wp = {ctr.x + c->poly_verts[h].x,
                         ctr.y + c->poly_verts[h].y};
      MtVec2 hs = {0};
      if (!studio_gizmo_world_to_screen(s, wp, &hs))
        continue;
      const float dx = mouse.x - hs.x;
      const float dy = mouse.y - hs.y;
      if (dx * dx + dy * dy <= 81.0f)
        return h + 1;
    }
    return 0;
  }
  MtVec2 hw[4];
  collider_cardinal_world(n, c, hw);
  for (int h = 0; h < 4; ++h) {
    MtVec2 hs = {0};
    if (!studio_gizmo_world_to_screen(s, hw[h], &hs))
      continue;
    const float dx = mouse.x - hs.x;
    const float dy = mouse.y - hs.y;
    if (dx * dx + dy * dy <= 81.0f)
      return h + 1;
  }
  return 0;
}

void studio_collider_drag_update(Studio *s, const MtEditorScene *scene,
                                 MtVec2 mouse, bool snap) {
  if (!s || !scene || s->collider_drag_handle < 1 ||
      s->collider_drag_handle > STUDIO_COLLIDER_MAX_VERTS ||
      s->app.selected >= scene->count)
    return;
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  StudioCollider *c = studio_physics_bank_find(&s->physics_bank, n->id);
  if (!c || c->shape == STUDIO_COLLIDER_NONE)
    return;
  MtVec2 cur_w = {0};
  if (!studio_gizmo_screen_to_world(s, mouse, &cur_w))
    return;
  const float dx = cur_w.x - s->collider_drag_origin.x;
  const float dy = cur_w.y - s->collider_drag_origin.y;
  const float step =
      (snap && s->app.grid_size > 0.0f) ? s->app.grid_size * 0.5f : 0.0f;
  const StudioCollider base = s->collider_drag_start;

  if (c->shape == STUDIO_COLLIDER_POLYGON) {
    const int vi = s->collider_drag_handle - 1;
    if (vi < 0 || vi >= base.poly_count ||
        base.poly_count > STUDIO_COLLIDER_MAX_VERTS)
      return;
    MtVec2 cand[STUDIO_COLLIDER_MAX_VERTS];
    SDL_memcpy(cand, base.poly_verts, sizeof(cand));
    float nx = base.poly_verts[vi].x + dx;
    float ny = base.poly_verts[vi].y + dy;
    if (step > 0.0f) {
      nx = roundf(nx / step) * step;
      ny = roundf(ny / step) * step;
    }
    cand[vi] = (MtVec2){nx, ny};
    if (studio_polygon_is_convex(cand, base.poly_count)) {
      c->poly_count = base.poly_count;
      SDL_memcpy(c->poly_verts, cand, sizeof(cand));
    }
    return;
  }
  if (c->shape == STUDIO_COLLIDER_CIRCLE) {
    float delta = 0.0f;
    if (s->collider_drag_handle == 1)
      delta = dx;
    else if (s->collider_drag_handle == 2)
      delta = -dx;
    else if (s->collider_drag_handle == 3)
      delta = dy;
    else
      delta = -dy;
    float nr = fmaxf(0.1f, base.radius + delta);
    if (step > 0.0f)
      nr = fmaxf(0.1f, roundf(nr / step) * step);
    c->radius = nr;
  } else if (c->shape == STUDIO_COLLIDER_BOX) {
    if (s->collider_drag_handle == 1) {
      float nw = fmaxf(0.1f, base.size.x + dx);
      if (step > 0.0f)
        nw = fmaxf(0.1f, roundf(nw / step) * step);
      c->size.x = nw;
      c->offset.x = base.offset.x + (nw - base.size.x) * 0.5f;
    } else if (s->collider_drag_handle == 2) {
      float nw = fmaxf(0.1f, base.size.x - dx);
      if (step > 0.0f)
        nw = fmaxf(0.1f, roundf(nw / step) * step);
      c->size.x = nw;
      c->offset.x = base.offset.x - (nw - base.size.x) * 0.5f;
    } else if (s->collider_drag_handle == 3) {
      float nh = fmaxf(0.1f, base.size.y + dy);
      if (step > 0.0f)
        nh = fmaxf(0.1f, roundf(nh / step) * step);
      c->size.y = nh;
      c->offset.y = base.offset.y + (nh - base.size.y) * 0.5f;
    } else {
      float nh = fmaxf(0.1f, base.size.y - dy);
      if (step > 0.0f)
        nh = fmaxf(0.1f, roundf(nh / step) * step);
      c->size.y = nh;
      c->offset.y = base.offset.y - (nh - base.size.y) * 0.5f;
    }
  }
}
