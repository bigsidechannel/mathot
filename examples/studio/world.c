#include "draw.h"
#include <math.h>

static void game_hud(Studio *s, MtRect r, const char *text) {
  enum { GAME_HUD_BG = 0x11151B, GAME_HUD_TEXT = 0xFFC56F };
  studio_ui_rounded_box_alpha(s, r, 6.0f, GAME_HUD_BG, 1.0f);
  studio_ui_label(s, r.x + 12, r.y + 14, 1, GAME_HUD_TEXT, text, 96);
}

void studio_render_world(Studio *s, MtEditorScene *scene, MtRect v,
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
  if (s->renderer)
    (void)mt_renderer_effect(s->renderer, s->lighting.gpu_post_fx);
  const bool lit_active =
      s->lighting.enabled || s->lighting.shader_preset != STUDIO_SHADER_NONE;
  MtOccluder2 occ[256];
  size_t occ_count = 0;
  if (s->lighting.enabled && s->lighting.shadows_enabled)
    occ_count = studio_lighting_build_occluders(s, scene, occ, 256);
  if (draw_grid_and_sel && !a->playing && !s->sky)
    studio_ui_box(s, v, th->background);
  float cx = v.x + v.width / 2, cy = v.y + v.height / 2, z = a->camera.zoom;
  if (s->sky) {
    float w = fmaxf(v.width, v.height * 4 / 3);
    studio_ui_image(s, s->valley,
                    studio_ui_area(cx - w / 2, cy - w * .375f, w, w * .75f),
                    0xFFFFFFU);
  }
  const float ox = cx - a->camera.position.x * z,
              oy = cy + a->camera.position.y * z;
  if (draw_grid_and_sel && s->grid && !a->playing) {
    const MtColor faint = studio_theme_color(th->text_primary, th->grid_alpha);
    float d = z * a->grid_size;
    while (d < 24)
      d *= 2;
    MtLine2 gbatch[128];
    size_t gcount = 0;
    for (float x = v.x + fmodf(ox - v.x, d); x < v.x + v.width; x += d) {
      if (gcount == 128) {
        studio_ui_submit_lines(s, gbatch, gcount);
        gcount = 0;
      }
      gbatch[gcount++] = studio_ui_rect_line(
          studio_ui_area(floorf(x), v.y, 1, v.height), faint);
    }
    for (float y = v.y + fmodf(oy - v.y, d); y < v.y + v.height; y += d) {
      if (gcount == 128) {
        studio_ui_submit_lines(s, gbatch, gcount);
        gcount = 0;
      }
      gbatch[gcount++] = studio_ui_rect_line(
          studio_ui_area(v.x, floorf(y), v.width, 1), faint);
    }
    studio_ui_submit_lines(s, gbatch, gcount);
  }
  {
    MtLine2 tbatch[128];
    size_t tcount = 0;
    for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
      const uint8_t tid = s->tiles.bg[i];
      if (!tid)
        continue;
      const float x =
          ox + (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2) * z;
      const float y =
          oy -
          (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
      if (tcount == 128) {
        studio_ui_submit_lines(s, tbatch, tcount);
        tcount = 0;
      }
      const uint32_t hex = studio_tile_palette_color(tid);
      tbatch[tcount++] = studio_ui_rect_line(studio_ui_area(x, y, z, z),
                                             studio_theme_color(hex, 0.65f));
    }
    studio_ui_submit_lines(s, tbatch, tcount);
  }
  if (s->lighting.enabled && s->lighting.shadows_enabled &&
      s->lighting.shadow_strength > 0.01f) {
    MtLine2 sh_batch[64];
    size_t sh_count = 0;
    const MtColor sh_col = {
        0.02f, 0.03f, 0.05f,
        0.35f * SDL_clamp(s->lighting.shadow_strength, 0.0f, 1.0f)};
    for (size_t i = 0; i < scene->count; ++i) {
      const MtEditorNode *n = &scene->nodes[i];
      if (!n->visible)
        continue;
      const MtVec2 pos = n->transform.translation;
      const MtVec2 sz = {fabsf(n->transform.scale.x) * z,
                         fabsf(n->transform.scale.y) * z};
      if (sz.x <= 2.0f || sz.y <= 2.0f)
        continue;
      MtVec2 dir = {0.22f, -0.16f};
      float best_w = 0.0f;
      for (int li = 0; li < s->lighting.count; ++li) {
        const StudioLight *l = &s->lighting.lights[li];
        if (!l->enabled || !l->cast_shadows || l->kind != STUDIO_LIGHT_POINT)
          continue;
        const MtVec2 lp = studio_light_world_pos(l, scene);
        const float dx = pos.x - lp.x;
        const float dy = pos.y - lp.y;
        const float dist = hypotf(dx, dy);
        if (dist > 0.05f && dist < l->radius) {
          const float w = l->intensity * (1.0f - dist / l->radius);
          if (w > best_w) {
            best_w = w;
            dir = (MtVec2){(dx / dist) * 0.30f, (dy / dist) * 0.22f};
          }
        }
      }
      const float sx = ox + (pos.x + dir.x) * z;
      const float sy = oy - (pos.y + dir.y) * z + sz.y * 0.38f;
      const float sw = sz.x * 0.78f;
      const float sh = fmaxf(4.0f, sz.y * 0.18f);
      if (sh_count == 64) {
        studio_ui_submit_lines(s, sh_batch, sh_count);
        sh_count = 0;
      }
      sh_batch[sh_count++] = studio_ui_rect_line(
          studio_ui_area(sx - sw * 0.5f, sy - sh * 0.5f, sw, sh), sh_col);
    }
    studio_ui_submit_lines(s, sh_batch, sh_count);
  }
  MtSprite sbatch[64];
  size_t scount = 0;
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible)
      continue;
    const MtTransform2 t = n->transform;
    const MtVec2 center = {ox + t.translation.x * z, oy - t.translation.y * z};
    const MtVec2 size = {fabsf(t.scale.x) * z, fabsf(t.scale.y) * z};
    if (size.x <= 0 || size.y <= 0)
      continue;
    const MtColor sprite_tint =
        lit_active ? studio_lighting_sample_point(s, scene, t.translation, occ,
                                                  occ_count)
                   : (MtColor){1.0f, 1.0f, 1.0f, 1.0f};
    StudioAnimResolved resolved = {0};
    if (studio_anim_resolve_node(s, n, &resolved) && resolved.valid &&
        resolved.texture.id) {
      if (scount == 64) {
        studio_ui_submit_sprites(s, sbatch, scount);
        scount = 0;
      }
      sbatch[scount++] = (MtSprite){.texture = resolved.texture,
                                    .center = center,
                                    .size = size,
                                    .radians = t.radians,
                                    .screen_space = true,
                                    .tint = sprite_tint};
    } else {
      studio_ui_submit_sprites(s, sbatch, scount);
      scount = 0;
      const MtRect miss = studio_ui_area(center.x - size.x / 2,
                                         center.y - size.y / 2, size.x, size.y);
      studio_ui_box(s, miss, SCENE_MISS_BG);
      studio_ui_box(s, studio_ui_area(miss.x, miss.y, miss.width, 2),
                    SCENE_MISS_LIGHT);
      studio_ui_box(
          s, studio_ui_area(miss.x, miss.y + miss.height - 2, miss.width, 2),
          SCENE_MISS_LIGHT);
      studio_ui_label(s, center.x - 28, center.y, 1, SCENE_MISS_LIGHT,
                      "! Missing", 64);
      s->non_color_error_drawn = true;
    }
  }
  studio_ui_submit_sprites(s, sbatch, scount);
  {
    const MtColor red = studio_theme_color(SCENE_TILE_RED, 0.47f);
    MtLine2 tbatch[128];
    size_t tcount = 0;
    for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
      const uint8_t fg_id = s->tiles.fg[i];
      const bool has_col = s->tiles.col[i] != 0 || a->tiles[i] == 2;
      if (!fg_id && !has_col)
        continue;
      const float x =
          ox + (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2) * z;
      const float y =
          oy -
          (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
      if (fg_id) {
        if (tcount == 128) {
          studio_ui_submit_lines(s, tbatch, tcount);
          tcount = 0;
        }
        const uint32_t hex = studio_tile_palette_color(fg_id);
        tbatch[tcount++] = studio_ui_rect_line(studio_ui_area(x, y, z, z),
                                               studio_theme_color(hex, 0.85f));
      }
      if (has_col) {
        if (tcount == 128) {
          studio_ui_submit_lines(s, tbatch, tcount);
          tcount = 0;
        }
        tbatch[tcount++] = studio_ui_rect_line(studio_ui_area(x, y, z, z), red);
      }
    }
    if (s->tile_rect_active && !a->playing) {
      int c0 = (int)floorf(s->tile_rect_start.x +
                           ((float)MT_EDITOR_TILE_COLS * 0.5f));
      int r0 = (int)floorf(s->tile_rect_start.y +
                           ((float)MT_EDITOR_TILE_ROWS * 0.5f));
      int c1 =
          (int)floorf(s->tile_rect_end.x + ((float)MT_EDITOR_TILE_COLS * 0.5f));
      int r1 =
          (int)floorf(s->tile_rect_end.y + ((float)MT_EDITOR_TILE_ROWS * 0.5f));
      if (c0 > c1) {
        const int t = c0;
        c0 = c1;
        c1 = t;
      }
      if (r0 > r1) {
        const int t = r0;
        r0 = r1;
        r1 = t;
      }
      c0 = SDL_clamp(c0, 0, MT_EDITOR_TILE_COLS - 1);
      c1 = SDL_clamp(c1, 0, MT_EDITOR_TILE_COLS - 1);
      r0 = SDL_clamp(r0, 0, MT_EDITOR_TILE_ROWS - 1);
      r1 = SDL_clamp(r1, 0, MT_EDITOR_TILE_ROWS - 1);
      const float rx = ox + (float)(c0 - MT_EDITOR_TILE_COLS / 2) * z;
      const float ry = oy - (float)(r1 - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
      const float rw = (float)(c1 - c0 + 1) * z;
      const float rh = (float)(r1 - r0 + 1) * z;
      const uint32_t preview_hex =
          s->tile_erase ? SCENE_TILE_RED
                        : studio_tile_palette_color(
                              s->tile_brush >= 1 ? s->tile_brush : 1);
      if (tcount == 128) {
        studio_ui_submit_lines(s, tbatch, tcount);
        tcount = 0;
      }
      tbatch[tcount++] =
          studio_ui_rect_line(studio_ui_area(rx, ry, rw, rh),
                              studio_theme_color(preview_hex, 0.35f));
    }
    studio_ui_submit_lines(s, tbatch, tcount);
  }
  if (s->lighting.shader_preset == STUDIO_SHADER_VIGNETTE ||
      s->lighting.shader_preset == STUDIO_SHADER_NIGHT ||
      s->lighting.shader_preset == STUDIO_SHADER_NOIR) {
    const float str = SDL_clamp(s->lighting.shader_strength, 0.0f, 1.0f);
    const float bw = fmaxf(12.0f, fminf(v.width, v.height) * 0.08f);
    const MtColor vc = {0.01f, 0.015f, 0.025f, 0.36f * str};
    MtLine2 vlines[4] = {
        studio_ui_rect_line(studio_ui_area(v.x, v.y, v.width, bw), vc),
        studio_ui_rect_line(
            studio_ui_area(v.x, v.y + v.height - bw, v.width, bw), vc),
        studio_ui_rect_line(studio_ui_area(v.x, v.y + bw, bw,
                                           fmaxf(1.0f, v.height - bw * 2.0f)),
                            vc),
        studio_ui_rect_line(studio_ui_area(v.x + v.width - bw, v.y + bw, bw,
                                           fmaxf(1.0f, v.height - bw * 2.0f)),
                            vc)};
    studio_ui_submit_lines(s, vlines, 4);
  }
  if (draw_grid_and_sel && !a->playing && s->lighting.enabled) {
    for (int li = 0; li < s->lighting.count; ++li) {
      const StudioLight *l = &s->lighting.lights[li];
      if (!l->enabled || l->kind != STUDIO_LIGHT_POINT)
        continue;
      const MtVec2 wp = studio_light_world_pos(l, scene);
      const float lx = ox + wp.x * z;
      const float ly = oy - wp.y * z;
      const float lr = fmaxf(6.0f, l->radius * z);
      const bool sel = (li == s->selected_light);
      const MtColor c_ring =
          studio_theme_color(l->color_hex, sel ? 0.85f : 0.42f);
      const MtColor c_core =
          studio_theme_color(l->color_hex, sel ? 1.0f : 0.75f);
      MtVec2 pts[24];
      for (int k = 0; k < 24; ++k) {
        const float ang = (float)k * (6.2831853f / 24.0f);
        pts[k] = (MtVec2){lx + cosf(ang) * lr, ly + sinf(ang) * lr};
      }
      (void)mt_renderer_polyline(s->renderer, a->camera,
                                 (MtPolyline2){.points = pts,
                                               .count = 24,
                                               .color = c_ring,
                                               .thickness = sel ? 1.75f : 1.0f,
                                               .closed = true,
                                               .screen_space = true});
      MtLine2 cross[2] = {{.start = {lx - 6.0f, ly},
                           .end = {lx + 6.0f, ly},
                           .color = c_core,
                           .thickness = 2.0f,
                           .screen_space = true},
                          {.start = {lx, ly - 6.0f},
                           .end = {lx, ly + 6.0f},
                           .color = c_core,
                           .thickness = 2.0f,
                           .screen_space = true}};
      studio_ui_submit_lines(s, cross, 2);
    }
  }
  if (a->playing) {
    char hud[64];
    SDL_snprintf(hud, sizeof(hud), "Score %lld", (long long)a->preview_score);
    MtRect hr = studio_ui_area(v.x + 12, v.y + 12, 112, 28);
    (void)mt_ui_anchor_rect(v, (MtVec2){112, 28}, s->fx.hud_h, s->fx.hud_v,
                            (MtVec2){12, 12}, &hr);
    s->last_hud_rect = hr;
    game_hud(s, hr, hud);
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
  studio_render_world(s, scene, v, false);
  return s->ok;
}
