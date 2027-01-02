#include "draw.h"
#include "pixel_snap.h"
#include <math.h>
#include <string.h>

static MtPixelAlignProfile
pixel_profile_from_meta(const MtAssetImportMeta *meta) {
  if (!meta)
    return MT_PIXEL_PROFILE_LEGACY;
  if (meta->profile == MT_ASSET_PROFILE_SMOOTH_2D)
    return MT_PIXEL_PROFILE_SMOOTH_2D;
  if (meta->profile == MT_ASSET_PROFILE_PIXEL_ART)
    return MT_PIXEL_PROFILE_PIXEL_ART;
  return MT_PIXEL_PROFILE_LEGACY;
}

static MtColor lerp_hex_alpha(uint32_t c0, uint32_t c1, float t, float alpha) {
  const float r0 = (float)((c0 >> 16) & 0xFFU) / 255.0f;
  const float g0 = (float)((c0 >> 8) & 0xFFU) / 255.0f;
  const float b0 = (float)(c0 & 0xFFU) / 255.0f;
  const float r1 = (float)((c1 >> 16) & 0xFFU) / 255.0f;
  const float g1 = (float)((c1 >> 8) & 0xFFU) / 255.0f;
  const float b1 = (float)(c1 & 0xFFU) / 255.0f;
  return (MtColor){r0 + (r1 - r0) * t, g0 + (g1 - g0) * t, b0 + (b1 - b0) * t,
                   alpha};
}

static void draw_game_ui_frame(Studio *s, MtRect r, float radius,
                               uint32_t bg_hex, uint32_t border_hex,
                               float alpha) {
  studio_ui_rounded_box_alpha(s, r, radius, bg_hex, alpha);
  const MtColor bc = studio_theme_color(border_hex, alpha);
  const MtLine2 b[4] = {
      studio_ui_rect_line(studio_ui_area(r.x, r.y, r.width, 1.0f), bc),
      studio_ui_rect_line(
          studio_ui_area(r.x, r.y + r.height - 1.0f, r.width, 1.0f), bc),
      studio_ui_rect_line(studio_ui_area(r.x, r.y, 1.0f, r.height), bc),
      studio_ui_rect_line(
          studio_ui_area(r.x + r.width - 1.0f, r.y, 1.0f, r.height), bc)};
  studio_ui_submit_lines(s, b, 4);
}

static float wrap_mod(float v, float period) {
  if (!isfinite(period) || period <= 0.0f)
    return 0.0f;
  float r = fmodf(v, period);
  if (r < 0.0f)
    r += period;
  return r;
}

static float ui_line_height(int font) {
  return font == 2 ? 22.0f : (font == 1 ? 18.0f : 15.0f);
}

static bool ui_wrap_into_lines(const Studio *s, const char *text, int font,
                               float max_w, int max_lines,
                               char lines_out[][128], int *out_count,
                               bool *out_truncated) {
  *out_count = 0;
  *out_truncated = false;
  if (!text || !text[0] || max_w <= 2.0f || max_lines <= 0)
    return true;
  const float ell_w = (float)s->advances[font][studio_glyph(0x2026U)];
  const char *p = text;
  int li = 0;
  while (*p && li < max_lines) {
    char *dst = lines_out[li];
    size_t dlen = 0;
    float dw = 0.0f;
    dst[0] = '\0';
    bool pending_sp = false;
    bool line_full = false;
    while (*p && !line_full) {
      if (*p == '\r') {
        ++p;
        continue;
      }
      if (*p == '\n') {
        ++p;
        break;
      }
      if (*p == ' ' || *p == '\t') {
        while (*p == ' ' || *p == '\t')
          ++p;
        if (dlen > 0)
          pending_sp = true;
        continue;
      }
      const char *wstart = p;
      float ww = 0.0f;
      while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r') {
        const Uint32 cp = SDL_StepUTF8(&p, NULL);
        ww += (float)s->advances[font][studio_glyph(cp)];
      }
      const size_t wbytes = (size_t)(p - wstart);
      const float sp_w =
          pending_sp ? (float)s->advances[font][studio_glyph(' ')] : 0.0f;
      if (dlen == 0 && ww <= max_w && wbytes < 127u) {
        memcpy(dst, wstart, wbytes);
        dlen = wbytes;
        dst[dlen] = '\0';
        dw = ww;
        pending_sp = false;
      } else if (dlen > 0 && dw + sp_w + ww <= max_w &&
                 dlen + (pending_sp ? 1u : 0u) + wbytes < 127u) {
        if (pending_sp) {
          dst[dlen++] = ' ';
          dw += sp_w;
        }
        memcpy(dst + dlen, wstart, wbytes);
        dlen += wbytes;
        dst[dlen] = '\0';
        dw += ww;
        pending_sp = false;
      } else if (dlen > 0) {
        p = wstart;
        line_full = true;
      } else {
        const char *wp = wstart;
        while (wp < p) {
          const char *cp_start = wp;
          const Uint32 cp = SDL_StepUTF8(&wp, NULL);
          const float cw = (float)s->advances[font][studio_glyph(cp)];
          const size_t cbytes = (size_t)(wp - cp_start);
          if (dlen > 0 && dw + cw > max_w) {
            p = cp_start;
            break;
          }
          if (dlen + cbytes >= 127u) {
            p = cp_start;
            break;
          }
          memcpy(dst + dlen, cp_start, cbytes);
          dlen += cbytes;
          dst[dlen] = '\0';
          dw += cw;
        }
        line_full = true;
      }
    }
    ++li;
    while (*p == '\r' || *p == ' ' || *p == '\t')
      ++p;
    if (*p && li == max_lines) {
      *out_truncated = true;
      const char *ell = "\xE2\x80\xA6";
      const size_t ell_bytes = 3u;
      while (dlen > 0 && (dw + ell_w > max_w || dlen + ell_bytes >= 127u)) {
        size_t back = dlen;
        while (back > 0 && ((unsigned char)dst[back - 1] & 0xC0U) == 0x80U)
          --back;
        if (back > 0)
          --back;
        const char *tmp = dst + back;
        const Uint32 cp = SDL_StepUTF8(&tmp, NULL);
        dw -= (float)s->advances[font][studio_glyph(cp)];
        dlen = back;
        dst[dlen] = '\0';
      }
      if (dlen + ell_bytes < 127u) {
        memcpy(dst + dlen, ell, ell_bytes);
        dlen += ell_bytes;
        dst[dlen] = '\0';
      }
      break;
    }
  }
  *out_count = li;
  return !*out_truncated;
}

static void draw_game_ui_text_fitted(Studio *s, MtRect box, int pref_font,
                                     uint32_t tint, const char *text,
                                     bool multiline) {
  if (!text || !text[0] || box.width <= 4.0f || box.height <= 4.0f)
    return;
  if (!multiline) {
    int chosen = 0;
    for (int f = pref_font; f >= 0; --f) {
      if (studio_ui_text_width(s, f, text) <= box.width) {
        chosen = f;
        break;
      }
    }
    studio_ui_label_draw(s, box.x, box.y + box.height * 0.5f, chosen, tint,
                         text, box.width, true, false);
    return;
  }
  char lines[12][128];
  int chosen = 0;
  int line_count = 0;
  bool truncated = false;
  for (int f = pref_font; f >= 0; --f) {
    const float lh = ui_line_height(f);
    const int ml = SDL_clamp((int)floorf(box.height / lh), 1, 12);
    if (ui_wrap_into_lines(s, text, f, box.width, ml, lines, &line_count,
                           &truncated)) {
      chosen = f;
      break;
    }
    if (f == 0)
      chosen = 0;
  }
  const float lh = ui_line_height(chosen);
  for (int i = 0; i < line_count; ++i) {
    const float ly = box.y + lh * ((float)i + 0.5f);
    if (ly + lh * 0.25f > box.y + box.height + 1.0f)
      break;
    studio_ui_label_draw(s, box.x, ly, chosen, tint, lines[i], box.width, true,
                         false);
  }
}

static void draw_game_ui_rect_border(Studio *s, MtRect r, float thick,
                                     uint32_t hex, float alpha) {
  const MtColor c = studio_theme_color(hex, alpha);
  const MtLine2 b[4] = {
      studio_ui_rect_line(studio_ui_area(r.x, r.y, r.width, thick), c),
      studio_ui_rect_line(
          studio_ui_area(r.x, r.y + r.height - thick, r.width, thick), c),
      studio_ui_rect_line(studio_ui_area(r.x, r.y, thick, r.height), c),
      studio_ui_rect_line(
          studio_ui_area(r.x + r.width - thick, r.y, thick, r.height), c)};
  studio_ui_submit_lines(s, b, 4);
}

static void draw_game_ui_focus_chrome(Studio *s, MtRect pv, MtRect r,
                                      float alpha) {
  const float ox0 = fmaxf(pv.x, r.x - 3.0f);
  const float oy0 = fmaxf(pv.y, r.y - 3.0f);
  const float ox1 = fminf(pv.x + pv.width, r.x + r.width + 3.0f);
  const float oy1 = fminf(pv.y + pv.height, r.y + r.height + 3.0f);
  if (ox1 > ox0 + 4.0f && oy1 > oy0 + 4.0f)
    draw_game_ui_rect_border(s, studio_ui_area(ox0, oy0, ox1 - ox0, oy1 - oy0),
                             2.0f, 0xF2F7FFU, alpha);
  draw_game_ui_rect_border(s, r, 2.0f, 0xF2F7FFU, alpha);
  studio_ui_box_alpha(s,
                      studio_ui_area(r.x + 2.0f, r.y + 2.0f, 4.0f,
                                     fmaxf(2.0f, r.height - 4.0f)),
                      0xF5FAFFU, alpha);
}

static void draw_game_ui_widgets(Studio *s, MtRect v, bool edit_ghost) {
  if (s->game_ui.count <= 0) {
    s->game_ui_overflow_count = 0;
    return;
  }
  MtRect pv = v;
  if (edit_ghost && s->hud_preview_aspect != 0) {
    const float target_ar = s->hud_preview_aspect == 1   ? (16.0f / 9.0f)
                            : s->hud_preview_aspect == 2 ? (4.0f / 3.0f)
                                                         : (9.0f / 16.0f);
    float pw = v.width - 16.0f;
    float ph = pw / target_ar;
    if (ph > v.height - 16.0f) {
      ph = v.height - 16.0f;
      pw = ph * target_ar;
    }
    if (pw > 32.0f && ph > 32.0f) {
      pv = studio_ui_area(v.x + (v.width - pw) * 0.5f,
                          v.y + (v.height - ph) * 0.5f, pw, ph);
      const MtColor bc =
          studio_theme_color(studio_theme_current()->focus, 0.65f);
      const MtLine2 frame[4] = {
          studio_ui_rect_line(studio_ui_area(pv.x, pv.y, pv.width, 1.5f), bc),
          studio_ui_rect_line(
              studio_ui_area(pv.x, pv.y + pv.height - 1.5f, pv.width, 1.5f),
              bc),
          studio_ui_rect_line(studio_ui_area(pv.x, pv.y, 1.5f, pv.height), bc),
          studio_ui_rect_line(
              studio_ui_area(pv.x + pv.width - 1.5f, pv.y, 1.5f, pv.height),
              bc)};
      studio_ui_submit_lines(s, frame, 4);
    }
  }
  studio_game_ui_solve_layout(&s->game_ui, pv.width, pv.height);
  s->game_ui_overflow_count =
      studio_game_ui_check_layout_overflow(&s->game_ui, pv.width, pv.height);
  const int uf = s->game_ui.text_scale >= 1.35f ? 2 : 1;
  const float alpha_mul = edit_ghost ? 0.72f : 1.0f;
  for (int i = 0; i < s->game_ui.count; ++i) {
    const StudioUiWidget *w = &s->game_ui.items[i];
    if (!w->visible)
      continue;
    const MtRect r = studio_ui_area(pv.x + w->computed.x, pv.y + w->computed.y,
                                    fmaxf(2.0f, w->computed.width),
                                    fmaxf(2.0f, w->computed.height));
    const char *disp = studio_game_ui_resolve_text(&s->game_ui, w->text);
    const bool focused = w->focusable && s->game_ui.focused_id != 0 &&
                         s->game_ui.focused_id == w->id;
    const bool edit_sel = edit_ghost && i == s->selected_ui_widget;
    const uint32_t border_hex = (focused || edit_sel) ? 0x5EC2FFU : 0x3A4556U;
    if (w->kind == STUDIO_UI_PANEL || w->kind == STUDIO_UI_CONTAINER_H ||
        w->kind == STUDIO_UI_CONTAINER_V) {
      draw_game_ui_frame(s, r, 6.0f, w->bg_hex, border_hex, 0.88f * alpha_mul);
    } else if (w->kind == STUDIO_UI_PROGRESS) {
      draw_game_ui_frame(s, r, 5.0f, w->bg_hex, border_hex, 0.92f * alpha_mul);
      const double span = (double)w->max_value - (double)w->min_value;
      const float frac =
          (isfinite(w->value) && isfinite(w->min_value) &&
           isfinite(w->max_value) && span > 1e-6)
              ? (float)SDL_clamp(
                    ((double)w->value - (double)w->min_value) / span, 0.0, 1.0)
              : 0.0f;
      if (frac > 0.0f) {
        const float fw = fmaxf(2.0f, (r.width - 4.0f) * frac);
        studio_ui_rounded_box_alpha(
            s,
            studio_ui_area(r.x + 2.0f, r.y + 2.0f, fw,
                           fmaxf(2.0f, r.height - 4.0f)),
            4.0f, w->fg_hex, 0.96f * alpha_mul);
      }
      if (disp[0])
        draw_game_ui_text_fitted(s,
                                 studio_ui_area(r.x + 8.0f, r.y,
                                                fmaxf(12.0f, r.width - 16.0f),
                                                r.height),
                                 uf, 0xF4F7FCU, disp, false);
    } else if (w->kind == STUDIO_UI_BUTTON) {
      draw_game_ui_frame(s, r, 6.0f, focused ? 0x24405CU : w->bg_hex,
                         border_hex, 0.95f * alpha_mul);
      if (focused) {
        draw_game_ui_focus_chrome(s, pv, r, alpha_mul);
        studio_ui_label_draw(s, r.x + 10.0f, r.y + r.height * 0.5f, 1,
                             0xF5FAFFU, ">", 12.0f, false, false);
      }
      if (disp[0]) {
        const float tx = focused ? r.x + 22.0f : r.x + 10.0f;
        const float tw = focused ? fmaxf(12.0f, r.width - 28.0f)
                                 : fmaxf(12.0f, r.width - 20.0f);
        draw_game_ui_text_fitted(s, studio_ui_area(tx, r.y, tw, r.height), uf,
                                 w->fg_hex, disp, false);
      }
    } else if (w->kind == STUDIO_UI_IMAGE) {
      Media *m = w->text[0] ? studio_find(s, w->text) : NULL;
      if (m && !m->audio && !m->broken && m->texture.id) {
        if (m->import_meta.has_explicit) {
          const MtSpriteRegion ui_reg = {
              .texture = m->texture,
              .center = {r.x + r.width * 0.5f, r.y + r.height * 0.5f},
              .size = {r.width, r.height},
              .uv_min = {0.0f, 0.0f},
              .uv_max = {1.0f, 1.0f},
              .tint = studio_tint_for_import_meta((MtColor){1, 1, 1, alpha_mul},
                                                  &m->import_meta),
              .screen_space = true,
              .filter = studio_filter_for_import_meta(&m->import_meta, false,
                                                      MT_FILTER_LINEAR),
              .blend = studio_blend_for_import_meta(&m->import_meta)};
          if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                         &ui_reg, 1) != MT_SUCCESS)
            s->ok = false;
        } else {
          studio_ui_image(s, m->texture, r, 0xFFFFFFU);
        }
      } else {
        draw_game_ui_frame(s, r, 4.0f, w->bg_hex, border_hex,
                           0.85f * alpha_mul);
      }
    } else {
      if (disp[0]) {
        const bool multi = r.height >= 30.0f || SDL_strchr(disp, '\n') != NULL;
        draw_game_ui_text_fitted(s,
                                 studio_ui_area(r.x + 4.0f, r.y,
                                                fmaxf(12.0f, r.width - 8.0f),
                                                r.height),
                                 uf, w->fg_hex, disp, multi);
      }
    }
    if (focused && w->kind != STUDIO_UI_BUTTON)
      draw_game_ui_focus_chrome(s, pv, r, alpha_mul);
  }
}

static MtPostEffect studio_post_effect_for_preset(StudioShaderPreset preset) {
  switch (preset) {
  case STUDIO_SHADER_VIGNETTE:
    return MT_POST_VIGNETTE;
  case STUDIO_SHADER_SUNSET:
    return MT_POST_SUNSET;
  case STUDIO_SHADER_NIGHT:
    return MT_POST_NIGHT;
  case STUDIO_SHADER_SEPIA:
    return MT_POST_SEPIA;
  case STUDIO_SHADER_NOIR:
    return MT_POST_NOIR;
  case STUDIO_SHADER_BLOOM:
    return MT_POST_BLOOM_LITE;
  case STUDIO_SHADER_CRT:
    return MT_POST_CRT;
  case STUDIO_SHADER_NONE:
  default:
    return MT_POST_NONE;
  }
}

static MtColor studio_hex_rgb(uint32_t hex) {
  return (MtColor){(float)((hex >> 16) & 0xFFU) / 255.0f,
                   (float)((hex >> 8) & 0xFFU) / 255.0f,
                   (float)(hex & 0xFFU) / 255.0f, 1.0f};
}

static void render_gpu_lightmap_pass(Studio *s, MtEditorScene *scene, MtRect v,
                                     float ox, float oy, float z) {
  if (!s->renderer || !s->lighting.enabled || !s->light_radial_tex.id ||
      v.width < 4.0f || v.height < 4.0f)
    return;
  const uint32_t lw = (uint32_t)SDL_clamp((int)(v.width * 0.5f), 64, 1024);
  const uint32_t lh = (uint32_t)SDL_clamp((int)(v.height * 0.5f), 64, 1024);
  if (!s->lightmap_rt.id || s->lightmap_w != lw || s->lightmap_h != lh) {
    if (s->lightmap_rt.id)
      (void)mt_render_target_release(s->renderer, s->lightmap_rt);
    s->lightmap_rt = (MtRenderTarget){0};
    if (mt_render_target_create(s->renderer, lw, lh, &s->lightmap_rt) !=
        MT_SUCCESS) {
      s->ok = false;
      return;
    }
    s->lightmap_w = lw;
    s->lightmap_h = lh;
  }
  const MtColor amb_rgb = studio_hex_rgb(s->lighting.ambient_hex);
  const float amb = SDL_clamp(s->lighting.ambient, 0.05f, 1.0f);
  const MtColor amb_clear = {amb_rgb.r * amb, amb_rgb.g * amb, amb_rgb.b * amb,
                             1.0f};
  if (mt_renderer_begin_target(s->renderer, s->lightmap_rt, amb_clear) !=
      MT_SUCCESS) {
    s->ok = false;
    return;
  }
  const MtCamera2 cam = {.zoom = 1.0f};
  const float sx = (float)lw / v.width;
  const float sy = (float)lh / v.height;
  for (int li = 0; li < s->lighting.count; ++li) {
    const StudioLight *l = &s->lighting.lights[li];
    if (!l->enabled || l->intensity <= 0.001f)
      continue;
    const MtColor lc = studio_hex_rgb(l->color_hex);
    if (l->kind == STUDIO_LIGHT_DIRECTIONAL) {
      const MtSpriteRegion quad = {
          .texture = {0},
          .center = {(float)lw * 0.5f, (float)lh * 0.5f},
          .size = {(float)lw, (float)lh},
          .uv_min = {0.0f, 0.0f},
          .uv_max = {1.0f, 1.0f},
          .tint = {lc.r, lc.g, lc.b,
                   SDL_clamp(l->intensity * 0.75f, 0.0f, 1.0f)},
          .screen_space = true,
          .filter = MT_FILTER_LINEAR,
          .blend = MT_BLEND_ADDITIVE};
      if (mt_renderer_sprite_regions(s->renderer, cam, &quad, 1) != MT_SUCCESS)
        s->ok = false;
      continue;
    }
    const MtVec2 wp = studio_light_world_pos(l, scene);
    const float lx = (ox + wp.x * z - v.x) * sx;
    const float ly = (oy - wp.y * z - v.y) * sy;
    const float diam_x = fmaxf(4.0f, l->radius * 2.0f * z * sx);
    const float diam_y = fmaxf(4.0f, l->radius * 2.0f * z * sy);
    float rem = SDL_clamp(l->intensity, 0.0f, 3.0f);
    while (rem > 0.001f) {
      const float alpha = SDL_clamp(rem, 0.0f, 1.0f);
      const MtSpriteRegion glow = {.texture = s->light_radial_tex,
                                   .center = {lx, ly},
                                   .size = {diam_x, diam_y},
                                   .uv_min = {0.0f, 0.0f},
                                   .uv_max = {1.0f, 1.0f},
                                   .tint = {lc.r, lc.g, lc.b, alpha},
                                   .screen_space = true,
                                   .filter = MT_FILTER_LINEAR,
                                   .blend = MT_BLEND_ADDITIVE};
      if (mt_renderer_sprite_regions(s->renderer, cam, &glow, 1) != MT_SUCCESS)
        s->ok = false;
      rem -= alpha;
    }
  }
  if (s->lighting.shadows_enabled && s->lighting.shadow_strength > 0.01f) {
    const float sh_a =
        SDL_clamp(s->lighting.shadow_strength, 0.0f, 1.0f) * 0.65f;
    for (size_t i = 0; i < scene->count; ++i) {
      const MtEditorNode *n = &scene->nodes[i];
      if (!n->visible || !studio_node_layer_visible(s, n->id))
        continue;
      const MtVec2 pos = n->transform.translation;
      const float nw = fabsf(n->transform.scale.x) * z * sx;
      const float nh = fabsf(n->transform.scale.y) * z * sy;
      if (nw < 2.0f || nh < 2.0f)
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
            dir = (MtVec2){(dx / dist) * 0.35f, (dy / dist) * 0.24f};
          }
        }
      }
      const float sh_x = (ox + (pos.x + dir.x) * z - v.x) * sx;
      const float sh_y = (oy - (pos.y + dir.y) * z - v.y) * sy + nh * 0.32f;
      const MtSpriteRegion sh = {.texture = {0},
                                 .center = {sh_x, sh_y},
                                 .size = {nw * 0.85f, fmaxf(3.0f, nh * 0.28f)},
                                 .uv_min = {0.0f, 0.0f},
                                 .uv_max = {1.0f, 1.0f},
                                 .tint = {0.02f, 0.03f, 0.05f, sh_a},
                                 .screen_space = true,
                                 .filter = MT_FILTER_LINEAR,
                                 .blend = MT_BLEND_ALPHA};
      if (mt_renderer_sprite_regions(s->renderer, cam, &sh, 1) != MT_SUCCESS)
        s->ok = false;
    }
  }
  if (mt_renderer_end_target(s->renderer) != MT_SUCCESS) {
    s->ok = false;
    return;
  }
  const MtTexture lm_tex =
      mt_render_target_texture(s->renderer, s->lightmap_rt);
  if (lm_tex.id) {
    const MtSpriteRegion comp = {
        .texture = lm_tex,
        .center = {v.x + v.width * 0.5f, v.y + v.height * 0.5f},
        .size = {v.width, v.height},
        .uv_min = {0.0f, 0.0f},
        .uv_max = {1.0f, 1.0f},
        .tint = {1.0f, 1.0f, 1.0f, 1.0f},
        .screen_space = true,
        .filter = MT_FILTER_LINEAR,
        .blend = MT_BLEND_MULTIPLY};
    if (mt_renderer_sprite_regions(s->renderer, cam, &comp, 1) != MT_SUCCESS)
      s->ok = false;
  }
}

typedef struct {
  MtRect view;
  float zoom;
  bool pixel_snap;
  bool foreground;
} ParallaxPass;

/* Draws one parallax plane. Background layers use z_order <= 0, foreground
 * layers use z_order > 0, and both keep the ascending z_order sequence. */
static void render_parallax_pass(Studio *s, ParallaxPass pass) {
  int count = s->camera2d.parallax_count;
  if (count <= 0)
    return;
  if (count > STUDIO_PARALLAX_MAX)
    count = STUDIO_PARALLAX_MAX;
  int porder[STUDIO_PARALLAX_MAX] = {0};
  for (int li = 0; li < count; ++li)
    porder[li] = li;
  for (int i = 0; i < count; ++i) {
    for (int j = i + 1; j < count; ++j) {
      if (s->camera2d.parallax[porder[j]].z_order <
          s->camera2d.parallax[porder[i]].z_order) {
        const int tmp = porder[i];
        porder[i] = porder[j];
        porder[j] = tmp;
      }
    }
  }
  const MtRect v = pass.view;
  const float z = pass.zoom;
  for (int oi = 0; oi < count; ++oi) {
    const int li = porder[oi];
    const StudioParallaxLayer *pl = &s->camera2d.parallax[li];
    if (pass.foreground ? pl->z_order <= 0 : pl->z_order > 0)
      continue;
    const float opacity =
        (pl->opacity > 0.0f && pl->opacity <= 1.0f) ? pl->opacity : 1.0f;
    const MtVec2 po = studio_camera2d_parallax_offset(&s->camera2d, li);
    Media *pm = pl->asset_path[0] ? studio_find(s, pl->asset_path) : NULL;
    const float pw = fmaxf(1.0f, v.width);
    const float ph = fmaxf(1.0f, v.height * 0.45f);
    const float base_x = v.x - wrap_mod(po.x * z, pw);
    const float base_y =
        v.y + v.height - ph +
        (pl->repeat_y ? wrap_mod(po.y * z * 0.5f, ph * 0.5f) : po.y * z * 0.5f);
    int count_x = 1;
    if (pl->repeat_x) {
      count_x = (int)ceilf(v.width / pw) + 1;
      if (count_x < 1)
        count_x = 1;
      if (count_x > 16)
        count_x = 16;
    }
    int count_y = 1;
    if (pl->repeat_y) {
      count_y = (int)ceilf(v.height / ph) + 1;
      if (count_y < 1)
        count_y = 1;
      if (count_y > 16)
        count_y = 16;
    }
    const bool textured = pm && !pm->audio && !pm->broken && pm->texture.id;
    const MtPixelAlignProfile par_profile =
        textured ? pixel_profile_from_meta(&pm->import_meta)
                 : MT_PIXEL_PROFILE_LEGACY;
    for (int ty = 0; ty < count_y; ++ty) {
      for (int tx = 0; tx < count_x; ++tx) {
        const float raw_x = base_x + (float)tx * pw;
        const float raw_y = base_y - (float)ty * ph;
        const MtPixelParallaxPos ppos =
            mt_pixel_align_parallax_pos((MtPixelParallaxInput){
                .raw_x = raw_x,
                .raw_y = raw_y,
                .profile = par_profile,
                .game_pixel_perfect = pass.pixel_snap,
            });
        const float px = ppos.x;
        const float py = ppos.y;
        if (!textured) {
          if (tx != 0 || ty != 0)
            continue;
          const MtColor band = {0.07f + 0.02f * (float)(li % 3),
                                0.10f + 0.02f * (float)(li % 3), 0.16f, 0.32f};
          MtLine2 pline = studio_ui_rect_line(
              studio_ui_area(v.x, py + (float)li * 14.0f, v.width,
                             fmaxf(8.0f, ph * 0.35f)),
              band);
          studio_ui_submit_lines(s, &pline, 1);
          continue;
        }
        const MtRect area = studio_ui_area(px, py, pw, ph);
        if (opacity >= 0.999f && !pm->import_meta.has_explicit) {
          studio_ui_image(s, pm->texture, area, 0xFFFFFFU);
          continue;
        }
        const MtSpriteRegion region = {
            .texture = pm->texture,
            .center = {area.x + area.width * 0.5f, area.y + area.height * 0.5f},
            .size = {area.width, area.height},
            .uv_min = {0.0f, 0.0f},
            .uv_max = {1.0f, 1.0f},
            .tint = studio_tint_for_import_meta(
                (MtColor){1.0f, 1.0f, 1.0f, opacity}, &pm->import_meta),
            .screen_space = true,
            .filter = studio_filter_for_import_meta(
                &pm->import_meta, pass.pixel_snap, MT_FILTER_LINEAR),
            .blend = studio_blend_for_import_meta(&pm->import_meta)};
        if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                       &region, 1) != MT_SUCCESS)
          s->ok = false;
      }
    }
  }
}

static bool scene_needs_legacy_score_hud(const Studio *s) {
  if (!s)
    return false;
  if (s->app.scene.count == 0U && s->app.preview.runtime.count == 0U)
    return false;
  if (s->app.preview_score != 0 || s->fx.hud_h != MT_ALIGN_START ||
      s->fx.hud_v != MT_ALIGN_START)
    return true;
  for (size_t i = 0U; i < s->app.rule_count; ++i) {
    if (s->app.rules[i].effect == MT_EFFECT_ADD_SCORE)
      return true;
  }
  for (int i = 0; i < s->studio_rule_count; ++i) {
    if (s->studio_rules[i].effect == SR_ACT_ADD_SCORE)
      return true;
  }
  return false;
}

static void draw_legacy_bound_score_hud(Studio *s, MtRect v) {
  enum { LEGACY_HUD_BG = 0x11151B, LEGACY_HUD_TEXT = 0xFFC56F };
  if (!scene_needs_legacy_score_hud(s)) {
    s->last_hud_rect = (MtRect){0};
    return;
  }
  MtHudBinding score_bind = {0};
  score_bind.widget_id = 1U;
  score_bind.kind = MT_HUD_BIND_TEXT;
  score_bind.var_id = s->score_var_id;
  SDL_strlcpy(score_bind.var_name, "score", sizeof score_bind.var_name);
  SDL_strlcpy(score_bind.format, "Score {value}", sizeof score_bind.format);
  MtHudEvalOut eval = {0};
  if (mt_hud_eval_binding(&score_bind, &s->var_store, NULL, &eval, NULL) !=
          MT_SUCCESS ||
      !eval.ok) {
    s->last_hud_rect = (MtRect){0};
    return;
  }
  MtRect hr = studio_ui_area(v.x + 12.0f, v.y + 12.0f, 112.0f, 28.0f);
  (void)mt_ui_anchor_rect(v, (MtVec2){112.0f, 28.0f}, s->fx.hud_h, s->fx.hud_v,
                          (MtVec2){12.0f, 12.0f}, &hr);
  s->last_hud_rect = hr;
  studio_ui_rounded_box_alpha(s, hr, 6.0f, LEGACY_HUD_BG, 1.0f);
  studio_ui_label(s, hr.x + 12.0f, hr.y + 14.0f, 1, LEGACY_HUD_TEXT, eval.text,
                  96.0f);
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
  s->last_visible_nodes = 0U;
  s->last_culled_nodes = 0U;
  const bool gpu_lightmap_active =
      s->renderer && s->lighting.enabled && s->light_radial_tex.id;
  if (s->renderer) {
    if (s->lighting.gpu_post_fx &&
        s->lighting.shader_preset != STUDIO_SHADER_NONE) {
      const MtPostProcess2 cfg = {
          .effect = studio_post_effect_for_preset(s->lighting.shader_preset),
          .strength = SDL_clamp(s->lighting.shader_strength, 0.0f, 1.0f),
          .region = v};
      (void)mt_renderer_post_process(s->renderer, cfg);
    } else {
      (void)mt_renderer_post_process(s->renderer, (MtPostProcess2){0});
    }
  }
  const bool cpu_grade_active = !gpu_lightmap_active &&
                                !s->lighting.gpu_post_fx &&
                                s->lighting.shader_preset != STUDIO_SHADER_NONE;
  const bool draw_sky = s->sky && s->valley.id != 0U;
  if (draw_grid_and_sel && !a->playing && !draw_sky)
    studio_ui_box(s, v, th->background);
  const float cx = v.x + v.width / 2, cy = v.y + v.height / 2;
  const MtViewScaleResult view_scale = mt_view_resolve_scale((MtViewScaleQuery){
      .mode = a->playing ? MT_VIEW_SCALE_GAME : MT_VIEW_SCALE_EDIT,
      .view_w = v.width,
      .view_h = v.height,
      .edit_zoom = a->camera.zoom,
      .edit_home_zoom = s->home_zoom,
      .game_zoom = s->camera2d.zoom,
      .game_pixel_perfect = s->camera2d.pixel_perfect,
      .base_width = s->camera2d.base_width,
      .base_height = s->camera2d.base_height,
  });
  const float z = view_scale.effective_zoom;
  const bool pixel_snap = view_scale.game_pixel_perfect;
  if (draw_sky) {
    float w = fmaxf(v.width, v.height * 4 / 3);
    studio_ui_image(s, s->valley,
                    studio_ui_area(cx - w / 2, cy - w * .375f, w, w * .75f),
                    0xFFFFFFU);
  }
  /* Stage 12: Multi-layer z-sorted 2D parallax backdrop layers. */
  render_parallax_pass(s, (ParallaxPass){.view = v,
                                         .zoom = z,
                                         .pixel_snap = pixel_snap,
                                         .foreground = false});
  const bool cam2d_active =
      s->camera2d.follow_node_id != 0 || s->camera2d.shake_trauma > 0.0001f ||
      s->camera2d.use_bounds || s->camera2d.zone_count > 0;
  const MtVec2 cam_pos =
      (a->playing && cam2d_active)
          ? (MtVec2){s->camera2d.pos.x + s->camera2d.shake_offset.x,
                     s->camera2d.pos.y + s->camera2d.shake_offset.y}
          : a->camera.position;
  const MtPixelAlignOrigin cam_origin =
      mt_pixel_align_origin((MtPixelOriginQuery){
          .view_cx = cx,
          .view_cy = cy,
          .cam_x = cam_pos.x,
          .cam_y = cam_pos.y,
          .zoom = z,
      });
  const float ox = pixel_snap ? cam_origin.snapped_x : cam_origin.smooth_x;
  const float oy = pixel_snap ? cam_origin.snapped_y : cam_origin.smooth_y;
  studio_map_draw(s, v, (MtVec2){cam_origin.smooth_x, cam_origin.smooth_y}, z);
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
  const float tile_hw = (float)MT_EDITOR_TILE_COLS * 0.5f;
  const float tile_hh = (float)MT_EDITOR_TILE_ROWS * 0.5f;
  const MtRect tile_view_grid = {
      .x = a->camera.position.x - (v.width * 0.5f) / z + tile_hw - 1.0f,
      .y = a->camera.position.y - (v.height * 0.5f) / z + tile_hh - 1.0f,
      .width = v.width / z + 2.0f,
      .height = v.height / z + 2.0f};
  const StudioChunkRange tile_cr = studio_tilemap_visible_chunks(
      MT_EDITOR_TILE_COLS, MT_EDITOR_TILE_ROWS, 8, 1.0f, tile_view_grid);
  const int tile_ai = s->tile_use_atlas ? studio_active_atlas_index(s) : -1;
  const StudioAtlas *tile_atlas =
      (tile_ai >= 0 && s->atlases[tile_ai].sheet_texture.id &&
       s->atlases[tile_ai].frame_count > 0)
          ? &s->atlases[tile_ai]
          : NULL;
  const MtPixelAlignProfile tile_profile =
      tile_atlas ? pixel_profile_from_meta(&tile_atlas->import_meta)
                 : MT_PIXEL_PROFILE_LEGACY;
  {
    /* Stage 13: Chunk-culled background tilemap pass. */
    MtLine2 tbatch[128];
    size_t tcount = 0;
    MtSpriteRegion sbatch[128];
    size_t scount = 0;
    for (int cy_i = tile_cr.cy0; cy_i <= tile_cr.cy1; ++cy_i) {
      for (int cx_i = tile_cr.cx0; cx_i <= tile_cr.cx1; ++cx_i) {
        const int r0 = cy_i * 8;
        const int c0 = cx_i * 8;
        const int r1 = SDL_min(MT_EDITOR_TILE_ROWS, r0 + 8);
        const int c1 = SDL_min(MT_EDITOR_TILE_COLS, c0 + 8);
        for (int row = r0; row < r1; ++row) {
          for (int col = c0; col < c1; ++col) {
            const int i = row * MT_EDITOR_TILE_COLS + col;
            const uint8_t tid = s->tiles.bg[i];
            if (!tid)
              continue;
            const MtPixelTileRect tr = mt_pixel_align_tile_rect(
                cam_origin,
                (MtPixelTileInput){
                    .world_x = (float)(col - MT_EDITOR_TILE_COLS / 2),
                    .world_y = (float)(row - MT_EDITOR_TILE_ROWS / 2),
                    .world_w = 1.0f,
                    .world_h = 1.0f,
                    .zoom = z,
                    .profile = tile_profile,
                    .game_pixel_perfect = pixel_snap,
                });
            const float x = tr.x;
            const float y = tr.y;
            const float tw = tr.width;
            const float th_t = tr.height;
            if (tile_atlas) {
              const StudioAtlasFrame *af =
                  &tile_atlas->frames[(tid - 1) % tile_atlas->frame_count];
              if (scount == 128) {
                if (mt_renderer_sprite_regions(s->renderer,
                                               (MtCamera2){.zoom = 1}, sbatch,
                                               scount) != MT_SUCCESS)
                  s->ok = false;
                scount = 0;
              }
              sbatch[scount++] = (MtSpriteRegion){
                  .texture = tile_atlas->sheet_texture,
                  .center = {x + tw * 0.5f, y + th_t * 0.5f},
                  .size = {tw, th_t},
                  .uv_min = af->uv_min,
                  .uv_max = af->uv_max,
                  .tint = studio_tint_for_import_meta(
                      (MtColor){0.72f, 0.72f, 0.78f, 0.85f},
                      &tile_atlas->import_meta),
                  .screen_space = true,
                  .filter = studio_filter_for_import_meta(
                      &tile_atlas->import_meta, pixel_snap, MT_FILTER_LINEAR),
                  .blend =
                      studio_blend_for_import_meta(&tile_atlas->import_meta)};
            } else {
              if (tcount == 128) {
                studio_ui_submit_lines(s, tbatch, tcount);
                tcount = 0;
              }
              const uint32_t hex = studio_tile_palette_color(tid);
              tbatch[tcount++] =
                  studio_ui_rect_line(studio_ui_area(x, y, tw, th_t),
                                      studio_theme_color(hex, 0.65f));
            }
          }
        }
      }
    }
    if (scount > 0 &&
        mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1}, sbatch,
                                   scount) != MT_SUCCESS)
      s->ok = false;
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
      if (!n->visible || !studio_node_layer_visible(s, n->id))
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
  MtSpriteRegion rbatch[64];
  size_t rcount = 0;
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (!n->visible || !studio_node_layer_visible(s, n->id)) {
      s->last_culled_nodes++;
      continue;
    }
    const MtTransform2 t = n->transform;
    if (fabsf(t.scale.x) * z <= 0.0f || fabsf(t.scale.y) * z <= 0.0f) {
      s->last_culled_nodes++;
      continue;
    }
    StudioAnimResolved resolved = {0};
    const bool has_resolved = studio_anim_resolve_node(s, n, &resolved) &&
                              resolved.valid && resolved.texture.id;
    const MtPixelAlignProfile sp_profile =
        has_resolved ? pixel_profile_from_meta(&resolved.import_meta)
                     : MT_PIXEL_PROFILE_LEGACY;
    const MtPixelSpritePlacement pl =
        mt_pixel_align_sprite(cam_origin, (MtPixelSpriteInput){
                                              .world_x = t.translation.x,
                                              .world_y = t.translation.y,
                                              .scale_x = t.scale.x,
                                              .scale_y = t.scale.y,
                                              .zoom = z,
                                              .profile = sp_profile,
                                              .game_pixel_perfect = pixel_snap,
                                          });
    const MtVec2 size = {pl.size_w, pl.size_h};
    const MtVec2 center = {pl.center_x, pl.center_y};
    const float cull_r = 0.5f * hypotf(size.x, size.y) + 2.0f;
    if (center.x + cull_r < v.x || center.x - cull_r > v.x + v.width ||
        center.y + cull_r < v.y || center.y - cull_r > v.y + v.height) {
      s->last_culled_nodes++;
      continue;
    }
    s->last_visible_nodes++;
    const MtColor sprite_tint =
        cpu_grade_active
            ? studio_shader_grade_color((MtColor){1.0f, 1.0f, 1.0f, 1.0f},
                                        s->lighting.shader_preset,
                                        s->lighting.shader_strength)
            : (MtColor){1.0f, 1.0f, 1.0f, 1.0f};
    if (has_resolved) {
      if (rcount == 64) {
        if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                       rbatch, rcount) != MT_SUCCESS)
          s->ok = false;
        rcount = 0;
      }
      rbatch[rcount++] = (MtSpriteRegion){
          .texture = resolved.texture,
          .center = center,
          .size = size,
          .uv_min = resolved.uv_min,
          .uv_max = resolved.uv_max,
          .radians = t.radians,
          .screen_space = true,
          .tint =
              studio_tint_for_import_meta(sprite_tint, &resolved.import_meta),
          .filter = studio_filter_for_import_meta(&resolved.import_meta,
                                                  pixel_snap, MT_FILTER_LINEAR),
          .blend = studio_blend_for_import_meta(&resolved.import_meta)};
    } else {
      if (rcount > 0) {
        if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                       rbatch, rcount) != MT_SUCCESS)
          s->ok = false;
        rcount = 0;
      }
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
  if (rcount > 0) {
    if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1}, rbatch,
                                   rcount) != MT_SUCCESS)
      s->ok = false;
  }
  {
    const MtColor red = studio_theme_color(SCENE_TILE_RED, 0.47f);
    MtLine2 tbatch[128];
    size_t tcount = 0;
    MtSpriteRegion sbatch[128];
    size_t scount = 0;
    for (int cy_i = tile_cr.cy0; cy_i <= tile_cr.cy1; ++cy_i) {
      for (int cx_i = tile_cr.cx0; cx_i <= tile_cr.cx1; ++cx_i) {
        const int r0 = cy_i * 8;
        const int c0 = cx_i * 8;
        const int r1 = SDL_min(MT_EDITOR_TILE_ROWS, r0 + 8);
        const int c1 = SDL_min(MT_EDITOR_TILE_COLS, c0 + 8);
        for (int row = r0; row < r1; ++row) {
          for (int col = c0; col < c1; ++col) {
            const int i = row * MT_EDITOR_TILE_COLS + col;
            const uint8_t fg_id = s->tiles.fg[i];
            const bool has_col = s->tiles.col[i] != 0 || a->tiles[i] == 2;
            if (!fg_id && !has_col)
              continue;
            const MtPixelTileRect tr = mt_pixel_align_tile_rect(
                cam_origin,
                (MtPixelTileInput){
                    .world_x = (float)(col - MT_EDITOR_TILE_COLS / 2),
                    .world_y = (float)(row - MT_EDITOR_TILE_ROWS / 2),
                    .world_w = 1.0f,
                    .world_h = 1.0f,
                    .zoom = z,
                    .profile = tile_profile,
                    .game_pixel_perfect = pixel_snap,
                });
            const float x = tr.x;
            const float y = tr.y;
            const float tw = tr.width;
            const float th_t = tr.height;
            if (fg_id) {
              if (tile_atlas) {
                const StudioAtlasFrame *af =
                    &tile_atlas->frames[(fg_id - 1) % tile_atlas->frame_count];
                if (scount == 128) {
                  if (mt_renderer_sprite_regions(s->renderer,
                                                 (MtCamera2){.zoom = 1}, sbatch,
                                                 scount) != MT_SUCCESS)
                    s->ok = false;
                  scount = 0;
                }
                sbatch[scount++] = (MtSpriteRegion){
                    .texture = tile_atlas->sheet_texture,
                    .center = {x + tw * 0.5f, y + th_t * 0.5f},
                    .size = {tw, th_t},
                    .uv_min = af->uv_min,
                    .uv_max = af->uv_max,
                    .tint = studio_tint_for_import_meta(
                        (MtColor){1.0f, 1.0f, 1.0f, 1.0f},
                        &tile_atlas->import_meta),
                    .screen_space = true,
                    .filter = studio_filter_for_import_meta(
                        &tile_atlas->import_meta, pixel_snap, MT_FILTER_LINEAR),
                    .blend =
                        studio_blend_for_import_meta(&tile_atlas->import_meta)};
              } else {
                if (tcount >= 122) {
                  studio_ui_submit_lines(s, tbatch, tcount);
                  tcount = 0;
                }
                const uint32_t hex = studio_tile_palette_color(fg_id);
                tbatch[tcount++] =
                    studio_ui_rect_line(studio_ui_area(x, y, tw, th_t),
                                        studio_theme_color(hex, 0.85f));
                const uint8_t mask4 =
                    studio_autotile_mask4(s->tiles.fg, MT_EDITOR_TILE_COLS,
                                          MT_EDITOR_TILE_ROWS, col, row, fg_id);
                const float bevel = fmaxf(2.0f, z * 0.12f);
                const MtColor hi = {1.0f, 1.0f, 1.0f, 0.28f};
                const MtColor lo = {0.0f, 0.0f, 0.0f, 0.26f};
                if ((mask4 & 4U) == 0U)
                  tbatch[tcount++] =
                      studio_ui_rect_line(studio_ui_area(x, y, tw, bevel), hi);
                if ((mask4 & 1U) == 0U)
                  tbatch[tcount++] = studio_ui_rect_line(
                      studio_ui_area(x, y + th_t - bevel, tw, bevel), lo);
                if ((mask4 & 8U) == 0U)
                  tbatch[tcount++] = studio_ui_rect_line(
                      studio_ui_area(x, y, bevel, th_t), lo);
                if ((mask4 & 2U) == 0U)
                  tbatch[tcount++] = studio_ui_rect_line(
                      studio_ui_area(x + tw - bevel, y, bevel, th_t), lo);
              }
            }
            if (has_col) {
              if (tcount == 128) {
                studio_ui_submit_lines(s, tbatch, tcount);
                tcount = 0;
              }
              tbatch[tcount++] =
                  studio_ui_rect_line(studio_ui_area(x, y, tw, th_t), red);
            }
          }
        }
      }
    }
    if (scount > 0 &&
        mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1}, sbatch,
                                   scount) != MT_SUCCESS)
      s->ok = false;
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
  if (gpu_lightmap_active)
    render_gpu_lightmap_pass(s, scene, v, ox, oy, z);
  /* Stage 14: GPU-accelerated 2D particle pool rendering (additive glow). */
  if (s->particle_bank.active_count > 0 && s->particle_bank.pool) {
    MtSpriteRegion pbatch[128];
    size_t pcount = 0;
    for (int pi = 0; pi < s->particle_bank.pool_capacity; ++pi) {
      const StudioParticle *pt = &s->particle_bank.pool[pi];
      if (!pt->alive)
        continue;
      const float t =
          SDL_clamp(pt->age / fmaxf(pt->lifetime, 0.001f), 0.0f, 1.0f);
      const float sz = fmaxf(
          2.0f, (pt->size_start + (pt->size_end - pt->size_start) * t) * z);
      const float px = ox + pt->pos.x * z;
      const float py = oy - pt->pos.y * z;
      const MtColor col =
          lerp_hex_alpha(pt->color_start, pt->color_end, t, (1.0f - t) * 0.92f);
      const bool add = pt->preset == STUDIO_PARTICLE_FIRE ||
                       pt->preset == STUDIO_PARTICLE_SPARKS ||
                       pt->preset == STUDIO_PARTICLE_EXPLOSION;
      if (pcount == 128) {
        if (mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1},
                                       pbatch, pcount) != MT_SUCCESS)
          s->ok = false;
        pcount = 0;
      }
      pbatch[pcount++] = (MtSpriteRegion){
          .texture = {0},
          .center = {px, py},
          .size = {sz, sz},
          .uv_min = {0.0f, 0.0f},
          .uv_max = {1.0f, 1.0f},
          .tint = col,
          .screen_space = true,
          .filter = pixel_snap ? MT_FILTER_NEAREST : MT_FILTER_LINEAR,
          .blend = add ? MT_BLEND_ADDITIVE : MT_BLEND_ALPHA};
    }
    if (pcount > 0 &&
        mt_renderer_sprite_regions(s->renderer, (MtCamera2){.zoom = 1}, pbatch,
                                   pcount) != MT_SUCCESS)
      s->ok = false;
  }
  /* Stage 12: Foreground parallax silhouettes sit in front of the scene and
   * behind the Stage 19 debug overlays. */
  render_parallax_pass(s, (ParallaxPass){.view = v,
                                         .zoom = z,
                                         .pixel_snap = pixel_snap,
                                         .foreground = true});
  /* Stage 19: Live debugger X-ray overlays (nav grid & 2D camera bounds). */
  if (s->live_debugger.show_nav_grid) {
    MtLine2 nbatch[128];
    size_t ncount = 0;
    const MtColor blocked_col = {0.95f, 0.35f, 0.28f, 0.34f};
    const MtColor open_col = {0.22f, 0.85f, 0.72f, 0.14f};
    for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
      const bool blocked = studio_nav_blocked(s, i);
      if (!blocked && (i % 3 != 0))
        continue;
      const float x =
          ox + (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2) * z;
      const float y =
          oy -
          (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2 + 1) * z;
      if (ncount == 128) {
        studio_ui_submit_lines(s, nbatch, ncount);
        ncount = 0;
      }
      nbatch[ncount++] = studio_ui_rect_line(
          studio_ui_area(x + 2.0f, y + 2.0f, fmaxf(2.0f, z - 4.0f),
                         fmaxf(2.0f, z - 4.0f)),
          blocked ? blocked_col : open_col);
    }
    studio_ui_submit_lines(s, nbatch, ncount);
  }
  if (s->live_debugger.show_nav_grid && s->nav_path_len > 1) {
    MtVec2 ppts[64];
    const int hw = MT_EDITOR_TILE_COLS / 2;
    const int hh = MT_EDITOR_TILE_ROWS / 2;
    const int npts = s->nav_path_len < 64 ? s->nav_path_len : 64;
    for (int pi = 0; pi < npts; ++pi) {
      ppts[pi] = (MtVec2){ox + ((float)(s->nav_path[pi].x - hw) + 0.5f) * z,
                          oy - ((float)(s->nav_path[pi].y - hh) + 0.5f) * z};
    }
    (void)mt_renderer_polyline(
        s->renderer, a->camera,
        (MtPolyline2){.points = ppts,
                      .count = (size_t)npts,
                      .color = (MtColor){0.25f, 0.95f, 0.65f, 0.95f},
                      .thickness = 2.5f,
                      .closed = false,
                      .screen_space = true});
  }
  if (s->live_debugger.show_nav_grid && s->ai_bank.count > 0) {
    const int hw = MT_EDITOR_TILE_COLS / 2;
    const int hh = MT_EDITOR_TILE_ROWS / 2;
    for (int ai = 0; ai < s->ai_bank.count && ai < STUDIO_AI_AGENTS_MAX; ++ai) {
      const StudioAiAgent *ag = &s->ai_bank.items[ai];
      if (ag->path_len <= 1)
        continue;
      MtVec2 apts[64];
      const int npts = ag->path_len < 64 ? ag->path_len : 64;
      for (int pi = 0; pi < npts; ++pi) {
        apts[pi] = (MtVec2){ox + ((float)(ag->path[pi].x - hw) + 0.5f) * z,
                            oy - ((float)(ag->path[pi].y - hh) + 0.5f) * z};
      }
      (void)mt_renderer_polyline(
          s->renderer, a->camera,
          (MtPolyline2){.points = apts,
                        .count = (size_t)npts,
                        .color = (MtColor){1.0f, 0.62f, 0.18f, 0.92f},
                        .thickness = 2.0f,
                        .closed = false,
                        .screen_space = true});
    }
  }
  if (s->live_debugger.show_skeleton && s->skeleton.count > 0) {
    for (int bi = 0; bi < s->skeleton.count; ++bi) {
      const StudioBone2D *b = &s->skeleton.bones[bi];
      const MtVec2 p0 = {ox + b->world_pos.x * z, oy - b->world_pos.y * z};
      const MtVec2 p1 = {ox + b->world_tip.x * z, oy - b->world_tip.y * z};
      const MtLine2 bone_line = {.start = p0,
                                 .end = p1,
                                 .color = (MtColor){0.98f, 0.78f, 0.25f, 0.95f},
                                 .thickness = 3.0f,
                                 .screen_space = true};
      studio_ui_submit_lines(s, &bone_line, 1);
      studio_ui_box(s, studio_ui_area(p0.x - 3.0f, p0.y - 3.0f, 6.0f, 6.0f),
                    0x5EC2FFU);
    }
  }
  if (s->live_debugger.show_camera_bounds && s->camera2d.use_bounds) {
    const float bx0 = ox + s->camera2d.min_x * z;
    const float bx1 = ox + s->camera2d.max_x * z;
    const float by0 = oy - s->camera2d.max_y * z;
    const float by1 = oy - s->camera2d.min_y * z;
    const MtVec2 bpts[4] = {{bx0, by0}, {bx1, by0}, {bx1, by1}, {bx0, by1}};
    (void)mt_renderer_polyline(
        s->renderer, a->camera,
        (MtPolyline2){.points = bpts,
                      .count = 4,
                      .color = (MtColor){0.37f, 0.76f, 1.0f, 0.85f},
                      .thickness = 2.0f,
                      .closed = true,
                      .screen_space = true});
  }
  if (s->live_debugger.show_camera_bounds && s->camera2d.zone_count > 0) {
    for (int zi = 0; zi < s->camera2d.zone_count; ++zi) {
      const StudioCameraZone *zn = &s->camera2d.zones[zi];
      const bool active = s->camera2d.zone_rig_initialized &&
                          s->camera2d.zone_rig.active_zone_id == zn->zone.id;
      const MtVec2 tpts[4] = {
          {ox + zn->zone.trigger.min.x * z, oy - zn->zone.trigger.max.y * z},
          {ox + zn->zone.trigger.max.x * z, oy - zn->zone.trigger.max.y * z},
          {ox + zn->zone.trigger.max.x * z, oy - zn->zone.trigger.min.y * z},
          {ox + zn->zone.trigger.min.x * z, oy - zn->zone.trigger.min.y * z}};
      (void)mt_renderer_polyline(
          s->renderer, a->camera,
          (MtPolyline2){.points = tpts,
                        .count = 4,
                        .color = (MtColor){0.28f, 0.92f, 0.86f, 0.55f},
                        .thickness = 1.5f,
                        .closed = true,
                        .screen_space = true});
      const MtVec2 zpts[4] = {
          {ox + zn->zone.bounds.min.x * z, oy - zn->zone.bounds.max.y * z},
          {ox + zn->zone.bounds.max.x * z, oy - zn->zone.bounds.max.y * z},
          {ox + zn->zone.bounds.max.x * z, oy - zn->zone.bounds.min.y * z},
          {ox + zn->zone.bounds.min.x * z, oy - zn->zone.bounds.min.y * z}};
      (void)mt_renderer_polyline(
          s->renderer, a->camera,
          (MtPolyline2){.points = zpts,
                        .count = 4,
                        .color = active ? (MtColor){0.45f, 0.85f, 1.0f, 0.95f}
                                        : (MtColor){0.30f, 0.55f, 0.95f, 0.55f},
                        .thickness = active ? 2.5f : 1.5f,
                        .closed = true,
                        .screen_space = true});
    }
  }
  if ((s->live_debugger.show_camera_bounds ||
       (!s->hide_bottom && !s->show_log && s->filter == 5 &&
        s->fx_subtab == 3 && s->sys_page == 3)) &&
      (s->camera2d.deadzone.x > 0.01f || s->camera2d.deadzone.y > 0.01f)) {
    const float dw = fmaxf(4.0f, s->camera2d.deadzone.x * z);
    const float dh = fmaxf(4.0f, s->camera2d.deadzone.y * z);
    const MtVec2 dpts[4] = {{cx - dw, cy - dh},
                            {cx + dw, cy - dh},
                            {cx + dw, cy + dh},
                            {cx - dw, cy + dh}};
    (void)mt_renderer_polyline(
        s->renderer, a->camera,
        (MtPolyline2){.points = dpts,
                      .count = 4,
                      .color = (MtColor){0.98f, 0.78f, 0.25f, 0.72f},
                      .thickness = 1.5f,
                      .closed = true,
                      .screen_space = true});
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
  if (a->playing && (s->live_debugger.show_colliders || s->show_colliders) &&
      s->physics_bank.count > 0) {
    const MtColor col_static = {0.28f, 0.90f, 0.56f, 0.78f};
    const MtColor col_dyn = {0.24f, 0.82f, 0.96f, 0.86f};
    const MtColor col_dyn_hit = {0.98f, 0.45f, 0.22f, 0.92f};
    const MtColor col_kin = {0.76f, 0.44f, 0.96f, 0.86f};
    const MtColor col_trig = {0.96f, 0.78f, 0.24f, 0.88f};
    const MtColor col_vel = {0.98f, 0.94f, 0.35f, 0.92f};
    const MtColor col_hit_solid = {0.98f, 0.32f, 0.36f, 0.95f};
    const MtColor col_hit_trig = {0.98f, 0.80f, 0.22f, 0.95f};
    MtLine2 vbatch[96];
    size_t vcount = 0;
    for (int ci = 0; ci < s->physics_bank.count; ++ci) {
      const StudioCollider *col = &s->physics_bank.items[ci];
      if (col->shape == STUDIO_COLLIDER_NONE)
        continue;
      const MtEditorNode *cn = NULL;
      for (size_t k = 0; k < scene->count; ++k) {
        if (scene->nodes[k].id == col->node_id) {
          cn = &scene->nodes[k];
          break;
        }
      }
      if (!cn || !cn->visible)
        continue;
      const StudioPhysicsRuntime *rt = NULL;
      for (int ri = 0; ri < s->physics_runtime_count; ++ri) {
        if (s->physics_runtime[ri].node_id == col->node_id) {
          rt = &s->physics_runtime[ri];
          break;
        }
      }
      const MtColor col_c =
          col->is_trigger ? col_trig
          : col->body_type == STUDIO_BODY_DYNAMIC
              ? (rt && rt->hit_last_step ? col_dyn_hit : col_dyn)
          : col->body_type == STUDIO_BODY_KINEMATIC ? col_kin
                                                    : col_static;
      const float cx_w = ox + (cn->transform.translation.x + col->offset.x) * z;
      const float cy_w = oy - (cn->transform.translation.y + col->offset.y) * z;
      if (col->shape == STUDIO_COLLIDER_CIRCLE) {
        const float cr = fmaxf(2.0f, col->radius * z);
        MtVec2 pts[24];
        for (int k = 0; k < 24; ++k) {
          const float ang = (float)k * (6.2831853f / 24.0f);
          pts[k] = (MtVec2){cx_w + cosf(ang) * cr, cy_w + sinf(ang) * cr};
        }
        (void)mt_renderer_polyline(s->renderer, a->camera,
                                   (MtPolyline2){.points = pts,
                                                 .count = 24,
                                                 .color = col_c,
                                                 .thickness = 1.75f,
                                                 .closed = true,
                                                 .screen_space = true});
      } else if (col->shape == STUDIO_COLLIDER_POLYGON &&
                 col->poly_count >= 3) {
        MtVec2 pts[STUDIO_COLLIDER_MAX_VERTS];
        const int pcnt = col->poly_count <= STUDIO_COLLIDER_MAX_VERTS
                             ? col->poly_count
                             : STUDIO_COLLIDER_MAX_VERTS;
        for (int k = 0; k < pcnt; ++k)
          pts[k] = (MtVec2){cx_w + col->poly_verts[k].x * z,
                            cy_w - col->poly_verts[k].y * z};
        (void)mt_renderer_polyline(s->renderer, a->camera,
                                   (MtPolyline2){.points = pts,
                                                 .count = (size_t)pcnt,
                                                 .color = col_c,
                                                 .thickness = 1.75f,
                                                 .closed = true,
                                                 .screen_space = true});
      } else {
        const float hw = fmaxf(1.0f, col->size.x * 0.5f * z);
        const float hh = fmaxf(1.0f, col->size.y * 0.5f * z);
        const MtVec2 bpts[4] = {{cx_w - hw, cy_w - hh},
                                {cx_w + hw, cy_w - hh},
                                {cx_w + hw, cy_w + hh},
                                {cx_w - hw, cy_w + hh}};
        (void)mt_renderer_polyline(s->renderer, a->camera,
                                   (MtPolyline2){.points = bpts,
                                                 .count = 4,
                                                 .color = col_c,
                                                 .thickness = 1.75f,
                                                 .closed = true,
                                                 .screen_space = true});
      }
      if (col->body_type == STUDIO_BODY_DYNAMIC && rt) {
        const float spd = hypotf(rt->velocity.x, rt->velocity.y);
        if (spd > 0.05f) {
          float dx = rt->velocity.x * 0.22f * z;
          float dy = -rt->velocity.y * 0.22f * z;
          const float len = hypotf(dx, dy);
          if (len > 120.0f) {
            dx *= 120.0f / len;
            dy *= 120.0f / len;
          }
          const float el = hypotf(dx, dy);
          if (el > 1.0f) {
            const float ux = dx / el;
            const float uy = dy / el;
            const float ex = cx_w + dx;
            const float ey = cy_w + dy;
            if (vcount >= 92) {
              studio_ui_submit_lines(s, vbatch, vcount);
              vcount = 0;
            }
            vbatch[vcount++] = (MtLine2){.start = {cx_w, cy_w},
                                         .end = {ex, ey},
                                         .color = col_vel,
                                         .thickness = 2.0f,
                                         .screen_space = true};
            vbatch[vcount++] = (MtLine2){
                .start = {ex, ey},
                .end = {ex - ux * 6.0f - uy * 3.5f, ey - uy * 6.0f + ux * 3.5f},
                .color = col_vel,
                .thickness = 2.0f,
                .screen_space = true};
            vbatch[vcount++] = (MtLine2){
                .start = {ex, ey},
                .end = {ex - ux * 6.0f + uy * 3.5f, ey - uy * 6.0f - ux * 3.5f},
                .color = col_vel,
                .thickness = 2.0f,
                .screen_space = true};
          }
        }
      }
    }
    for (int ci = 0; ci < s->debug_contact_count; ++ci) {
      const StudioPhysicsContact *ct = &s->debug_contacts[ci];
      const float px = ox + ct->point.x * z;
      const float py = oy - ct->point.y * z;
      const MtColor hc = ct->is_trigger ? col_hit_trig : col_hit_solid;
      if (vcount >= 92) {
        studio_ui_submit_lines(s, vbatch, vcount);
        vcount = 0;
      }
      vbatch[vcount++] = (MtLine2){.start = {px - 4.0f, py},
                                   .end = {px + 4.0f, py},
                                   .color = hc,
                                   .thickness = 2.0f,
                                   .screen_space = true};
      vbatch[vcount++] = (MtLine2){.start = {px, py - 4.0f},
                                   .end = {px, py + 4.0f},
                                   .color = hc,
                                   .thickness = 2.0f,
                                   .screen_space = true};
      vbatch[vcount++] = (MtLine2){
          .start = {px, py},
          .end = {px + ct->normal.x * 18.0f, py - ct->normal.y * 18.0f},
          .color = hc,
          .thickness = 2.0f,
          .screen_space = true};
    }
    if (vcount > 0)
      studio_ui_submit_lines(s, vbatch, vcount);
  }
  if (((draw_grid_and_sel && !a->playing) || s->live_debugger.show_lights) &&
      s->lighting.enabled) {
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
  if (draw_grid_and_sel && !a->playing)
    studio_map_guides(s, v, (MtVec2){ox, oy}, z);
  if (a->playing) {
    studio_sync_hud_bindings(s);
    if (s->game_ui.count > 0) {
      draw_game_ui_widgets(s, v, false);
      s->last_hud_rect = (MtRect){0};
      for (int wi = 0; wi < s->game_ui.count; ++wi) {
        if (s->game_ui.items[wi].visible) {
          const MtRect cw = s->game_ui.items[wi].computed;
          s->last_hud_rect =
              studio_ui_area(v.x + cw.x, v.y + cw.y, cw.width, cw.height);
          break;
        }
      }
    } else {
      draw_legacy_bound_score_hud(s, v);
    }
  } else if (s->hud_edit_preview ||
             (!s->hide_bottom && !s->show_log && s->filter == 5 &&
              s->fx_subtab == 3 && (s->sys_page == 1 || s->sys_page == 7))) {
    draw_game_ui_widgets(s, v, true);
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
