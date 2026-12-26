#include "studio.h"
#include <math.h>

enum {
  BASE = 0x151515,
  BAR = 0x242424,
  PANEL = 0x1e1e1e,
  LINE = 0x2f2f2f,
  FIELD = 0x151515,
  LIGHT = 0xececec,
  WHITE = 0xffffff,
  DIM = 0xa6a6a6,
  ACCENT = 0x0070e0,
  ACCENT_HOVER = 0x1a82eb,
  SELECTED = 0x0070e0,
  HOVER = 0x2c2c2c,
  RED = 0xff6b6b,
  RED_BG = 0xc63636,
  RED_HOVER = 0xd94848,
  GOLD = 0xf5b951
};
static float channel(unsigned x) {
  const float v = (float)(x & 255) / 255;
  return v < 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}
static MtColor color(unsigned rgb) {
  return (MtColor){channel(rgb >> 16), channel(rgb >> 8), channel(rgb), 1};
}
static MtRect area(float x, float y, float w, float h) {
  return (MtRect){x, y, w, h};
}

bool studio_inside(MtRect r, MtVec2 p) {
  return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y &&
         p.y < r.y + r.height;
}

static void box(Studio *s, MtRect r, unsigned rgb) {
  if (mt_ui_rect(s->renderer, r, color(rgb)) != MT_SUCCESS)
    s->ok = false;
}
static void border(Studio *s, MtRect r, unsigned rgb) {
  box(s, area(r.x, r.y, r.width, 1), rgb);
  box(s, area(r.x, r.y + r.height - 1, r.width, 1), rgb);
  box(s, area(r.x, r.y, 1, r.height), rgb);
  box(s, area(r.x + r.width - 1, r.y, 1, r.height), rgb);
}

static void framed(Studio *s, MtRect r, unsigned bg, unsigned edge) {
  box(s, r, bg);
  border(s, r, edge);
}

static void image(Studio *s, MtTexture tex, MtRect r, unsigned tint) {
  if (mt_ui_panel(s->renderer, tex, r, color(tint)) != MT_SUCCESS)
    s->ok = false;
}
static void icon(Studio *s, int i, float x, float y, unsigned tint) {
  image(s, s->icons[i], area(x, y, 20, 20), tint);
}
static void label(Studio *s, float x, float y, int font, unsigned tint,
                  const char *text, float limit) {
  float end = x + limit;
  x = roundf(x);
  y = roundf(y);
  while (*text) {
    int i = studio_glyph(SDL_StepUTF8(&text, NULL));
    const int advance = s->advances[font][i];
    if (x + (float)advance > end)
      break;
    if (s->glyph[font][i].id)
      image(s, s->glyph[font][i], area(x - 1, y - 13, 24, 26), tint);
    x += (float)advance;
  }
}
static void stroke(Studio *s, MtVec2 from, MtVec2 to, float thickness,
                   unsigned rgb) {
  const MtLine2 l = {.start = from,
                     .end = to,
                     .color = color(rgb),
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
static void button(Studio *s, MtRect r, Action a, int i, int glyph,
                   const char *name, bool active) {
  bool hover = hot(s, r, a, i);
  bool play = a == COMMAND && i == MT_ECMD_TOGGLE_PLAY;
  unsigned fg = play ? WHITE : active ? WHITE : hover ? WHITE : LIGHT;
  unsigned bg = play     ? (s->app.playing ? (hover ? RED_HOVER : RED_BG)
                            : hover        ? ACCENT_HOVER
                                           : ACCENT)
                : active ? (hover ? ACCENT_HOVER : SELECTED)
                : hover  ? HOVER
                         : BAR;
  framed(s, r, bg, play || active ? bg : LINE);
  float mid = r.y + r.height * .5f;
  float left = r.x + (name ? (play ? 15 : 10) : (r.width - 20) * .5f);
  if (glyph >= 0)
    icon(s, glyph, left, mid - 10, fg);
  if (name)
    label(s, left + (glyph >= 0 ? 26 : 0), mid, 1, fg, name,
          r.width - (glyph >= 0 ? 37 : 12));
}

static void thumbnail_tex(Studio *s, MtTexture tex, float aspect, MtRect r) {
  if (!tex.id || aspect <= 0.0f) {
    icon(s, 13, r.x + r.width / 2 - 10, r.y + r.height / 2 - 10, RED);
    return;
  }
  const float w = fminf(r.width, r.height * aspect), h = w / aspect;
  image(s, tex, area(r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h),
        0xffffff);
}

static void thumbnail(Studio *s, Media *m, MtRect r) {
  if (!m || m->broken || m->audio) {
    icon(s, m && !m->broken && m->audio ? 14 : 13, r.x + r.width / 2 - 10,
         r.y + r.height / 2 - 10, m && !m->broken && m->audio ? ACCENT : RED);
    return;
  }
  thumbnail_tex(s, m->texture, m->aspect, r);
}

/** Oyun önizleme HUD kutusunu eski hap biçimi ve renkleriyle çizer. */
static void game_hud(Studio *s, MtRect r, const char *text) {
  enum { GAME_HUD_BG = 0x11151b, GAME_HUD_TEXT = 0xffc56f };
  box(s, area(r.x + 3, r.y, r.width - 6, r.height), GAME_HUD_BG);
  for (int i = 0; i < 3; ++i) {
    float inset = i == 0 ? 3 : i == 1 ? 1 : 0;
    box(s, area(r.x + (float)i, r.y + inset, 1, r.height - 2 * inset),
        GAME_HUD_BG);
    box(s,
        area(r.x + r.width - 1 - (float)i, r.y + inset, 1,
             r.height - 2 * inset),
        GAME_HUD_BG);
  }
  label(s, r.x + 12, r.y + 14, 1, GAME_HUD_TEXT, text, 96);
}

static void viewport_scene(Studio *s, MtEditorScene *scene, MtRect v,
                           bool draw_grid_and_sel) {
  enum {
    SCENE_TILE_ACCENT = 0x62e8cc,
    SCENE_TILE_RED = 0xff8484,
    SCENE_MISS_BG = 0x973b65,
    SCENE_MISS_LIGHT = 0xeaf0fc
  };
  MtEditorApp *a = &s->app;
  float cx = v.x + v.width / 2, cy = v.y + v.height / 2, z = a->camera.zoom;
  if (s->sky) {
    float w = fmaxf(v.width, v.height * 4 / 3);
    image(s, s->valley, area(cx - w / 2, cy - w * .375f, w, w * .75f),
          0xffffff);
  }
  const float ox = cx - a->camera.position.x * z,
              oy = cy + a->camera.position.y * z;
  if (draw_grid_and_sel && s->grid && !a->playing) {
    const MtColor faint = {.8f, .9f, 1, .085f};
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
    MtColor c = color(a->tiles[i] == 2 ? SCENE_TILE_RED : SCENE_TILE_ACCENT);
    c.a = .47f;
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
      label(s, center.x - 22, center.y, 1, SCENE_MISS_LIGHT, "! Eksik", 56);
      s->non_color_error_drawn = true;
    }
  }
  if (a->playing) {
    char hud[64];
    SDL_snprintf(hud, sizeof(hud), "Puan %lld", (long long)a->preview_score);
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
      stroke(s, bp[i], bp[(i + 1) % 4], 2, ACCENT);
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
        stroke(s, p[i], p[(i + 1) % 4], 2, GOLD);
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
      stroke(s, p[i], p[(i + 1) % 4], 2, ACCENT);
    for (int i = 0; i < 4; ++i) {
      box(s, area(roundf(p[i].x) - 4, roundf(p[i].y) - 4, 8, 8), FIELD);
      box(s, area(roundf(p[i].x) - 3, roundf(p[i].y) - 3, 6, 6), ACCENT);
    }
  }
  if (draw_grid_and_sel && s->show_perf_hud && v.width >= 260.0f &&
      v.height >= 104.0f) {
    const float ms = fmaxf(0.1f, s->perf_frame_ms);
    const float fps = fminf(999.0f, 1000.0f / ms);
    char line1[64], line2[64];
    SDL_snprintf(line1, sizeof(line1), "%.1f ms · %.0f FPS", (double)ms,
                 (double)fps);
    SDL_snprintf(line2, sizeof(line2), "Nesne:%zu Varlık:%d Kural:%d",
                 scene->count, s->count, s->studio_rule_count);
    const MtRect pr = area(v.x + v.width - 248.0f, v.y + 44.0f, 236.0f, 44.0f);
    framed(s, pr, FIELD, ACCENT);
    label(s, pr.x + 10.0f, pr.y + 14.0f, 1, LIGHT, line1, 216.0f);
    label(s, pr.x + 10.0f, pr.y + 32.0f, 0, LIGHT, line2, 216.0f);
    s->perf_hud_drawn = true;
  }
  if (draw_grid_and_sel && s->rule_trace_enabled && v.width >= 260.0f &&
      v.height >= 90.0f) {
    const int show = s->rule_trace_count > 4 ? 4 : s->rule_trace_count;
    const int lines = show > 0 ? show : 1;
    const float top_y =
        (s->perf_hud_drawn && v.width < 540.0f) ? v.y + 94.0f : v.y + 12.0f;
    const MtRect tr =
        area(v.x + 12.0f, top_y, 260.0f, 26.0f + (float)lines * 16.0f);
    framed(s, tr, FIELD, ACCENT);
    char hdr[48];
    SDL_snprintf(hdr, sizeof(hdr), "Kural İzleyici (F4) · %d",
                 s->rule_trace_total);
    label(s, tr.x + 10.0f, tr.y + 14.0f, 1, LIGHT, hdr, 240.0f);
    if (show == 0) {
      label(s, tr.x + 10.0f, tr.y + 32.0f, 0, DIM,
            "Oynat veya '.' ile tek adım izle", 240.0f);
    } else {
      const int start = s->rule_trace_count - show;
      for (int k = 0; k < show; ++k) {
        char row[80];
        SDL_snprintf(row, sizeof(row), "a%llu %s",
                     (unsigned long long)s->rule_trace[start + k].step,
                     s->rule_trace[start + k].text);
        label(s, tr.x + 10.0f, tr.y + 32.0f + (float)k * 16.0f, 0, LIGHT, row,
              240.0f);
      }
    }
    s->rule_trace_drawn = true;
  }
  if (draw_grid_and_sel && !a->playing && v.width >= 238.0f &&
      v.height >= 40.0f) {
    const MtRect ov = area(v.x + v.width - 226.0f, v.y + 8.0f, 218.0f, 28.0f);
    MtColor bg = color(FIELD);
    bg.a = 0.78f;
    if (mt_ui_rect(s->renderer, ov, bg) != MT_SUCCESS)
      s->ok = false;
    border(s, ov, LINE);
    const char *spd = s->pan_speed == 1   ? "Hız 2x"
                      : s->pan_speed == 2 ? "Hız 0.5x"
                                          : "Hız 1x";
    button(s, area(ov.x + 2.0f, ov.y + 3.0f, 76.0f, 22.0f), SHELL_SPEED, 0, -1,
           spd, s->pan_speed != 0);
    button(s, area(ov.x + 86.0f, ov.y + 3.0f, 90.0f, 22.0f), SHELL_GIZMO, 0, 12,
           "Gizmo", !s->hide_gizmo);
    button(s, area(ov.x + 184.0f, ov.y + 3.0f, 32.0f, 22.0f), GRID, 0, 3, NULL,
           s->grid);
  }
}

bool studio_draw_scene_only(Studio *s, MtEditorScene *scene, MtRect v) {
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
  s->ok = true;
  viewport_scene(s, scene, v, false);
  return s->ok;
}

static void viewport(Studio *s, MtEditorScene *scene) {
  viewport_scene(s, scene, s->layout.viewport, true);
}

static void pause_icon(Studio *s, MtRect r, unsigned rgb) {
  const float px = roundf(r.x + (r.width - 8.0f) * 0.5f);
  const float py = roundf(r.y + (r.height - 11.0f) * 0.5f);
  box(s, area(px, py, 2.0f, 11.0f), rgb);
  box(s, area(px + 6.0f, py, 2.0f, 11.0f), rgb);
}

/** Üst menü ve 33px araç şeridinden oluşan 56px kabuk çubuğunu çizer. */
static void top(Studio *s) {
  MtEditorLayout l = s->layout;
  const float tw = l.toolbar.width;
  box(s, area(0, 0, tw, 23), BASE);
  box(s, area(0, 22, tw, 1), LINE);
  box(s, area(0, 23, tw, 33), BAR);
  box(s, area(0, 55, tw, 1), LINE);
  const MtVec2 mark[] = {{12, 18}, {16, 5}, {21, 14}, {26, 5}, {30, 18}};
  for (int i = 0; i < 4; ++i)
    stroke(s, mark[i], mark[i + 1], 2.5f, ACCENT);
  label(s, 36, 11, 1, WHITE, "mathot", 62);
  box(s, area(98, 4, 1, 15), LINE);
  static const char *const menus[3] = {"Dosya", "Düzen", "Görünüm"};
  const float menu_x[3] = {104.0f, 166.0f, 228.0f};
  const float menu_w[3] = {60.0f, 60.0f, 94.0f};
  for (int i = 0; i < 3; ++i) {
    const MtRect mr = area(menu_x[i], 1, menu_w[i], 20);
    const bool open = s->shell_menu == i + 1;
    const bool hov = hot(s, mr, SHELL_MENU, i + 1);
    if (open || hov)
      box(s, mr, open ? SELECTED : HOVER);
    label(s, mr.x + 9, 11, open ? 1 : 0, open || hov ? WHITE : LIGHT, menus[i],
          mr.width - 12);
  }
  const float ty = 26.0f, th = 27.0f;
  button(s, area(10, ty, 84, th), COMMAND, MT_ECMD_SAVE_SCENE, 5, "Kaydet",
         false);
  box(s, area(100, 28, 1, 23), LINE);
  for (int i = 0; i < 3; ++i)
    button(s, area(107 + (float)i * 34.0f, ty, 32, th), TOOL, i, i + 9, NULL,
           s->app.tool == (MtEditorTool)i);
  box(s, area(213, 28, 1, 23), LINE);
  button(s, area(220, ty, 84, th), COMMAND, MT_ECMD_ADD_NODE, 0, "Nesne",
         false);
  box(s, area(310, 28, 1, 23), LINE);
  button(s, area(317, ty, 32, th), COMMAND, MT_ECMD_UNDO, 1, NULL, false);
  button(s, area(353, ty, 32, th), COMMAND, MT_ECMD_REDO, 2, NULL, false);

  const bool playing = s->app.playing;
  const bool paused = playing && s->app.preview.mode == MT_PREVIEW_PAUSED;
  const float core_w = 108.0f;
  const float transport_w = playing ? 168.0f : core_w;
  const float tx = floorf((tw - core_w) * 0.5f);
  box(s, area(tx - 7, 28, 1, 23), LINE);
  if (!playing) {
    button(s, area(tx, ty, 34, th), COMMAND, MT_ECMD_TOGGLE_PLAY, 4, NULL,
           false);
    const MtRect pause_r = area(tx + 38, ty, 32, th);
    framed(s, pause_r, FIELD, LINE);
    pause_icon(s, pause_r, DIM);
    framed(s, area(tx + 74, ty, 34, th), FIELD, LINE);
    icon(s, 18, tx + 81, ty + 3.5f, DIM);
  } else {
    if (paused) {
      button(s, area(tx, ty, 34, th), PREVIEW_PAUSE, 0, 4, NULL, false);
    } else {
      framed(s, area(tx, ty, 34, th), SELECTED, ACCENT);
      icon(s, 4, tx + 7, ty + 3.5f, WHITE);
    }
    const MtRect pause_r = area(tx + 38, ty, 32, th);
    button(s, pause_r, PREVIEW_PAUSE, 0, -1, NULL, paused);
    pause_icon(s, pause_r,
               paused || studio_inside(pause_r, s->mouse) ? WHITE : LIGHT);
    button(s, area(tx + 74, ty, 34, th), COMMAND, MT_ECMD_TOGGLE_PLAY, 18, NULL,
           true);
    button(s, area(tx + 112, ty, 56, th), PREVIEW_STEP, 0, -1, "Adım", false);
  }
  box(s, area(tx + transport_w + 6, 28, 1, 23), LINE);

  button(s, area(tw - 140, ty, 34, th), COMMAND, MT_ECMD_LOAD_SCENE, 6, NULL,
         false);
  box(s, area(tw - 100, 28, 1, 23), LINE);
  button(s, area(tw - 93, ty, 83, th), COMMAND, MT_ECMD_TOGGLE_SNAP, 3,
         "Hizala", s->app.grid_snap);

  MtRect v = l.viewport;
  box(s, area(v.x, v.y - 40, v.width, 40), BASE);
  box(s, area(v.x, v.y - 40, v.width, 1), LINE);
  icon(s, 7, v.x + 14, v.y - 30, ACCENT);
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
  const char *base_title = s->app.playing   ? "Önizleme"
                           : s->has_project ? s->project.name
                                            : "Örnek sahne";
  if (s->has_project && !s->app.playing && scene_short[0]) {
    SDL_snprintf(title_buf, sizeof(title_buf),
                 studio_dirty(s) ? "%s / %s · *" : "%s / %s", base_title,
                 scene_short);
  } else if (studio_dirty(s) && !s->app.playing) {
    SDL_snprintf(title_buf, sizeof(title_buf), "%s · *", base_title);
  } else {
    SDL_strlcpy(title_buf, base_title, sizeof(title_buf));
  }
  const float end = v.x + v.width;
  const bool show_scene_btns =
      s->has_project && !s->app.playing && v.width >= 380.0f;
  const bool show_next_btn =
      show_scene_btns && s->project_scene_count > 1 && v.width >= 450.0f;
  const bool show_zoom_lbl = v.width >= 310.0f;
  const bool show_cam_btns = v.width >= 260.0f;
  float rx = end - 8.0f;
  char zoom[32];
  SDL_snprintf(zoom, sizeof(zoom), "%%%d",
               (int)roundf(s->app.camera.zoom / s->home_zoom * 100));
  if (show_zoom_lbl) {
    label(s, rx - 54.0f, v.y - 20, 1, DIM, zoom, 52.0f);
    rx -= 60.0f;
  }
  if (show_cam_btns) {
    rx -= 32.0f;
    button(s, area(rx, v.y - 34, 32, 28), CENTER, 0, 17, NULL, false);
    rx -= 36.0f;
    button(s, area(rx, v.y - 34, 32, 28), BACKDROP, 0, 13, NULL, s->sky);
    rx -= 8.0f;
  }
  if (v.width >= 180.0f) {
    rx -= 48.0f;
    button(s, area(rx, v.y - 34, 48, 28), PROJECT_OPEN, 0, -1, "Aç",
           s->has_project);
    rx -= 58.0f;
    button(s, area(rx, v.y - 34, 54, 28), PROJECT_NEW, 0, -1, "Yeni", false);
    rx -= 6.0f;
  }
  if (show_scene_btns) {
    rx -= 60.0f;
    button(s, area(rx, v.y - 34, 60, 28), SCENE_NEW, 0, -1, "+Sahne", false);
    rx -= 4.0f;
  }
  if (show_next_btn) {
    rx -= 62.0f;
    button(s, area(rx, v.y - 34, 62, 28), SCENE_NEXT, 0, -1, "Sahne>", false);
    rx -= 4.0f;
  }
  const float title_limit = fmaxf(0.0f, rx - (v.x + 42.0f) - 6.0f);
  if (title_limit >= 24.0f)
    label(s, v.x + 42, v.y - 20, 1,
          studio_dirty(s) && !s->app.playing ? GOLD : LIGHT, title_buf,
          title_limit);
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
  MtRect r = s->layout.hierarchy;
  const float x = r.x;
  box(s, r, PANEL);
  box(s, area(x, r.y, r.width, 34), BAR);
  box(s, area(x, r.y, r.width, 1), s->picking_parent ? ACCENT : LINE);
  box(s, area(x, r.y + 34, r.width, 1), LINE);
  icon(s, 7, x + 14, r.y + 7, s->picking_parent ? ACCENT : DIM);
  label(s, x + 43, r.y + 17, 1, s->picking_parent ? WHITE : LIGHT,
        s->picking_parent ? "Üst nesne seç" : "Sahne ağacı", 136);
  const bool has_filter = s->tree_filter[0] != '\0';
  const float search_w = has_filter ? r.width - 42.0f : r.width - 16.0f;
  const MtRect search_box = area(x + 8, r.y + 40, search_w, 24);
  const bool search_hover = hot(s, search_box, TREE_SEARCH, 0);
  framed(s, search_box, search_hover ? HOVER : FIELD,
         s->searching_tree ? ACCENT : LINE);
  label(s, search_box.x + 8, search_box.y + 12, 0, has_filter ? LIGHT : DIM,
        has_filter ? s->tree_filter : "Ara... (Ctrl+F)", search_box.width - 14);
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
  label(s, x + r.width - (has_filter || s->multi_sel_count > 1 ? 46 : 35),
        r.y + 17, 1, (has_filter || s->multi_sel_count > 1) ? LIGHT : DIM,
        number, 44);
  int rows = SDL_max(1, (int)((r.height - 132) / 32));
  s->row = SDL_clamp(s->row, 0, SDL_max(0, total - rows));
  for (int j = 0; j < rows && s->row + j < total; ++j) {
    const int i = order[s->row + j].index;
    const int depth = has_filter ? 0 : SDL_min(order[s->row + j].depth, 4);
    const float indent = (float)depth * 14.0f;
    const MtEditorNode *n = &scene->nodes[i];
    const float y = r.y + 72 + (float)j * 32;
    const MtRect item = area(x + 8, y, r.width - 16, 30);
    bool hover = hot(s, item, SELECT, i);
    bool primary = (size_t)i == s->app.selected;
    bool multi = studio_is_selected(s, n->id);
    bool selected = primary || multi;
    if (selected) {
      framed(s, item, SELECTED, ACCENT);
    } else if (hover) {
      framed(s, item, HOVER, LINE);
    } else if (j % 2 == 1) {
      box(s, item, BAR);
    }
    if (primary) {
      box(s, area(item.x, item.y, 2, item.height), WHITE);
      s->focus_rect = item;
      s->focus_visible = true;
    } else if (multi) {
      box(s, area(item.x, item.y, 3, item.height), GOLD);
    }
    if (depth > 0) {
      box(s, area(x + 13 + indent - 8, y + 4, 1, 14), selected ? WHITE : LINE);
      box(s, area(x + 13 + indent - 8, y + 17, 7, 1), selected ? WHITE : LINE);
    }
    Media *m = studio_find(s, n->asset);
    framed(s, area(x + 16 + indent, y + 3, 26, 24), FIELD,
           selected ? ACCENT : LINE);
    thumbnail(s, m, area(x + 17 + indent, y + 4, 24, 22));
    label(s, x + 50 + indent, y + 15, selected,
          selected     ? WHITE
          : n->visible ? LIGHT
                       : DIM,
          n->name, fmaxf(20, r.width - 122 - indent));
    const bool locked = studio_is_locked(s, n->id);
    const bool lhover = hot(s, area(x + r.width - 65, y, 22, 30), LOCK_NODE, i);
    label(s, x + r.width - 58, y + 15, locked,
          locked     ? GOLD
          : selected ? WHITE
          : lhover   ? WHITE
                     : DIM,
          locked ? "K" : "·", 16);
    hover = hot(s, area(x + r.width - 41, y, 32, 30), VISIBLE, i);
    icon(s, n->visible ? 8 : 23, x + r.width - 35, y + 5,
         selected || hover ? WHITE : DIM);
  }
  float base = r.y + r.height - 45;
  box(s, area(x, base - 9, r.width, r.y + r.height - (base - 9)), BAR);
  box(s, area(x, base - 9, r.width, 1), LINE);
  box(s, area(s->swap_sides ? x : x + r.width - 1, r.y, 1, r.height), LINE);
  const float half = (r.width - 28) * 0.5f;
  const MtRect left_btn = area(x + 12, base, half, 34);
  const MtRect right_btn = area(x + 16 + half, base, half, 34);
  const bool lhov = hot(s, left_btn, SHELL_PANEL, 9);
  framed(s, left_btn, lhov ? HOVER : BAR, LINE);
  if (!s->hide_left)
    box(s,
        area(left_btn.x + 1, left_btn.y + left_btn.height - 2,
             left_btn.width - 2, 2),
        ACCENT);
  label(s, left_btn.x + 10, left_btn.y + left_btn.height * 0.5f, 1,
        lhov ? WHITE : LIGHT, "Sol F9", left_btn.width - 12);
  const bool rhov = hot(s, right_btn, SHELL_PANEL, 10);
  framed(s, right_btn, rhov ? HOVER : BAR, LINE);
  if (!s->hide_right)
    box(s,
        area(right_btn.x + 1, right_btn.y + right_btn.height - 2,
             right_btn.width - 2, 2),
        ACCENT);
  label(s, right_btn.x + 10, right_btn.y + right_btn.height * 0.5f, 1,
        rhov ? WHITE : LIGHT, "Sağ F10", right_btn.width - 12);
  if (s->app.tool != MT_ETOOL_SELECT) {
    const float sub_y = base - 38;
    button(s, area(x + 12, sub_y, (r.width - 28) * 0.5f, 26), TILE_LAYER, 0, -1,
           s->tile_layer ? "Katman: Ön" : "Katman: Arka", s->tile_layer != 0);
    button(
        s,
        area(x + 16 + (r.width - 28) * 0.5f, sub_y, (r.width - 28) * 0.5f, 26),
        TILE_ERASE, 0, -1, s->tile_erase ? "Silgi" : "Fırça", s->tile_erase);
  }
}

static void inspector(Studio *s, MtEditorScene *scene) {
  const MtRect r = s->layout.inspector;
  const float x = r.x + 16, w = r.width - 32, y = r.y;
  const float bx = s->swap_sides ? r.x : r.x + 1;
  const float bw_bar = r.width - 1;
  box(s, r, PANEL);
  box(s, area(bx, r.y, bw_bar, 44), BAR);
  box(s, area(r.x, r.y, r.width, 1), LINE);
  icon(s, 15, x, y + 12, LIGHT);
  label(s, x + 29, y + 22, 1, LIGHT, "Özellikler", 186);
  box(s, area(r.x, y + 44, r.width, 1), LINE);
  box(s, area(s->swap_sides ? r.x + r.width - 1 : r.x, r.y, 1, r.height), LINE);
  if (s->app.selected >= scene->count) {
    label(s, x, y + 80, 0, DIM, "Bir nesne seçin", w);
    if (!s->app.playing && s->has_project) {
      float py = y + 112;
      if (s->last_prefab_path[0]) {
        button(s, area(x, py, w, 28), PREFAB_PLACE, 0, -1, "+Prefab", false);
        py += 36;
      }
      if (s->prefab_ref_count > 0)
        button(s, area(x, py, w, 28), PREFAB_SYNC, 0, -1, "Yay", false);
    }
    return;
  }
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  const MtTransform2 t = n->transform;
  Media *m = studio_find(s, n->asset);
  MtRect field = area(x, y + 56, w - 78, 34);
  bool hover = hot(s, field, RENAME, 0);
  framed(s, field, hover ? HOVER : FIELD,
         s->editing && s->edit_field < 0 ? ACCENT : LINE);
  icon(s, 22, x + 9, y + 63, ACCENT);
  label(s, x + 37, y + 73, 1, s->editing && s->edit_field < 0 ? WHITE : LIGHT,
        s->editing && s->edit_field < 0 ? s->input : n->name, w - 124);
  button(s, area(x + w - 72, y + 56, 34, 34), DUPLICATE_NODE, 0, -1, "2×",
         false);
  button(s, area(x + w - 34, y + 56, 34, 34), COMMAND, MT_ECMD_DELETE_NODE, 16,
         NULL, false);
  const int pindex = find_node_index(scene, n->parent_id);
  const char *pname = s->picking_parent ? "Ağaçtan seç..."
                      : pindex >= 0     ? scene->nodes[pindex].name
                                        : "Kök";
  label(s, x, y + 113, 0, DIM, "Üst", 64);
  const bool has_parent = n->parent_id != 0;
  const float pw = has_parent ? w - 102 : w - 68;
  MtRect pbox = area(x + 68, y + 98, pw, 30);
  hover = hot(s, pbox, PARENT_PICK, 0);
  framed(s, pbox, hover ? HOVER : FIELD, s->picking_parent ? ACCENT : LINE);
  label(s, x + 78, y + 113, s->picking_parent,
        s->picking_parent ? WHITE
        : has_parent      ? LIGHT
                          : DIM,
        pname, pw - 16);
  if (has_parent)
    button(s, area(x + w - 28, y + 98, 28, 30), PARENT_CLEAR, 0, -1, "×",
           false);
  box(s, area(bx, y + 134, bw_bar, 26), BAR);
  box(s, area(r.x, y + 134, r.width, 1), LINE);
  box(s, area(r.x, y + 160, r.width, 1), LINE);
  icon(s, 12, x, y + 137, ACCENT);
  label(s, x + 28, y + 147, 1, LIGHT, "Dönüşüm", w - 28);
  const char *names[] = {"Konum", "Ölçek", "Dönüş"};
  float vals[] = {t.translation.x, t.translation.y, t.scale.x, t.scale.y,
                  t.radians * 57.29578f};
  const float bw = floorf((w - 74) / 2);
  for (int i = 0; i < 5; ++i) {
    float fy = y + 166 + 36 * (float)(i / 2);
    float fx = x + 68 + (float)(i % 2) * (bw + 6);
    if (i % 2 == 0)
      label(s, x, fy + 15, 0, DIM, names[i / 2], 64);
    MtRect b = area(fx, fy, i == 4 ? w - 68 : bw, 30);
    hover = hot(s, b, PROPERTY, i);
    const bool active_edit = s->editing && s->edit_field == i;
    const unsigned axis = i == 4 ? GOLD : i % 2 ? ACCENT : RED;
    framed(s, b, hover || s->field == i ? HOVER : FIELD,
           active_edit || s->field == i ? ACCENT : LINE);
    box(s, area(b.x + 1, b.y + 1, 2, b.height - 2), axis);
    label(s, fx + 9, fy + 15, 1, axis, i == 4 ? "°" : i % 2 ? "Y" : "X", 16);
    char value[40];
    if (active_edit)
      SDL_strlcpy(value, s->input, sizeof(value));
    else
      SDL_snprintf(value, sizeof(value), "%.2f", (double)vals[i]);
    label(s, fx + 27, fy + 15, 0, active_edit ? WHITE : LIGHT, value,
          b.width - 30);
  }
  box(s, area(bx, y + 280, bw_bar, 34), BAR);
  box(s, area(r.x, y + 280, r.width, 1), LINE);
  box(s, area(r.x, y + 314, r.width, 1), LINE);
  icon(s, 13, x, y + 287, ACCENT);
  const bool missing_asset = !m || m->broken;
  label(s, x + 28, y + 297, 1, LIGHT, "Görsel",
        missing_asset && !s->app.playing ? w - 138 : w - 28);
  if (missing_asset) {
    s->non_color_error_drawn = true;
    if (!s->app.playing)
      button(s, area(x + w - 104, y + 285, 104, 24), REBIND_ASSET, 0, -1,
             "Yeniden bağla", false);
  }
  framed(s, area(x, y + 320, w, 76), FIELD, missing_asset ? RED : LINE);
  thumbnail(s, m, area(x + 10, y + 328, w - 20, 60));
  char asset_lbl[MT_SCENE_ASSET_PATH_MAX + 8];
  SDL_snprintf(asset_lbl, sizeof(asset_lbl), "%s%s",
               missing_asset ? "[!] " : "", n->asset);
  label(s, x, y + 412, 0, missing_asset ? RED : DIM, asset_lbl, w);
  box(s, area(bx, y + 432, bw_bar, 32), BAR);
  box(s, area(r.x, y + 432, r.width, 1), LINE);
  box(s, area(r.x, y + 464, r.width, 1), LINE);
  icon(s, 19, x, y + 438, ACCENT);
  char rules[80];
  const size_t total = (size_t)s->studio_rule_count + s->app.rule_count;
  SDL_snprintf(rules, sizeof(rules), "Kurallar  ·  %zu", total);
  label(s, x + 28, y + 448, 1, LIGHT, rules, w - 28);
  SDL_snprintf(rules, sizeof(rules), "Proje %d   ·   Yerleşik %zu",
               s->studio_rule_count, s->app.rule_count);
  label(s, x, y + 481, 0, DIM, rules, w);
  if (s->app.playing) {
    SDL_snprintf(rules, sizeof(rules), "Puan  %lld",
                 (long long)s->app.preview_score);
    label(s, x, y + 513, 1, GOLD, rules, w);
  } else
    button(s, area(x, y + 496, w, 34), COMMAND, MT_ECMD_ADD_RULE, 0,
           "Puan kuralı ekle", false);
  if (r.height >= 620) {
    if (!s->app.playing && s->has_project) {
      const float bw = floorf((w - 8.0f) / 3.0f);
      button(s, area(x, y + 538, bw, 28), PREFAB_SAVE, 0, -1, "Prefab", false);
      button(s, area(x + bw + 4.0f, y + 538, bw, 28), PREFAB_PLACE, 0, -1,
             "+Prefab", false);
      button(s,
             area(x + (bw + 4.0f) * 2.0f, y + 538, w - (bw + 4.0f) * 2.0f, 28),
             PREFAB_SYNC, 0, -1, "Yay", false);
      bool is_prefab_inst = false;
      for (int k = 0; k < s->prefab_ref_count; ++k) {
        if (s->prefab_refs[k].node_id == n->id) {
          is_prefab_inst = true;
          break;
        }
      }
      if (is_prefab_inst && r.height >= 690) {
        const float hw = floorf((w - 6.0f) * 0.5f);
        button(s, area(x, y + 572, hw, 28), PREFAB_RESET, 0, -1, "Prefab'a dön",
               false);
        button(s, area(x + hw + 6.0f, y + 572, w - hw - 6.0f, 28),
               PREFAB_DETACH, 0, -1, "Ayır", false);
      }
    }
    if (s->has_project)
      button(s, area(x, y + r.height - 86, w, 34), EXPORT_GAME, 0, -1,
             "Oyunu paketle", false);
    button(s, area(x, y + r.height - 46, w, 34), COMMAND,
           MT_ECMD_EXPORT_MANIFEST, 21, "Varlık listesi yaz", false);
  } else if (r.height >= 568) {
    if (s->has_project) {
      const float hw = floorf((w - 6.0f) * 0.5f);
      button(s, area(x, y + r.height - 40, hw, 32), COMMAND,
             MT_ECMD_EXPORT_MANIFEST, 21, "Manifest", false);
      button(s, area(x + hw + 6.0f, y + r.height - 40, w - hw - 6.0f, 32),
             EXPORT_GAME, 0, -1, "Paketle", false);
    } else {
      button(s, area(x, y + r.height - 40, w, 32), COMMAND,
             MT_ECMD_EXPORT_MANIFEST, 21, "Varlık listesi yaz", false);
    }
  }
}

static const char *rule_node_name(const Studio *s, uint64_t id) {
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (s->app.scene.nodes[i].id == id)
      return s->app.scene.nodes[i].name;
  return id ? "Eksik nesne" : "Sahne";
}

static void rule_browser(Studio *s, float w, float y, float height) {
  button(s, area(14, y + 44, 96, 26), RULE_ADD_MOVE, 0, -1, "+ Hareket", false);
  button(s, area(116, y + 44, 118, 26), RULE_ADD_COLLIDE_AUDIO, 0, -1,
         "+ Temas Sesi", false);
  button(s, area(240, y + 44, 132, 26), RULE_ADD_COLLIDE_SCORE, 0, -1,
         "+ Temas Puanı", false);
  button(s, area(378, y + 44, 148, 26), RULE_ADD_TIMER_SCENE, 0, -1,
         "+ Yeniden Başlat", false);
  button(s, area(532, y + 44, 84, 26), RULE_CLEAR, 0, -1, "Temizle", false);
  if (!s->app.playing)
    button(s, area(622, y + 44, 76, 26), RULE_UNDO, 0, -1, "Geri al", false);
  button(s, area(704, y + 44, 64, 26), RULE_TRACE_TOGGLE, 0, -1, "İzle",
         s->rule_trace_enabled);
  const int visible = SDL_max(1, (int)((height - 80) / 22));
  const int count = s->studio_rule_count;
  s->offset = SDL_clamp(s->offset, 0, SDL_max(count - visible, 0));
  if (!count) {
    label(s, 18, y + 96, 0, DIM, "Nesne seçin ve bir kural ekleyin.", w - 36);
    return;
  }
  if (count > visible) {
    button(s, area(w - 84, y + 9, 32, 28), BROWSER_PREV, 0, -1, "<", false);
    button(s, area(w - 46, y + 9, 32, 28), BROWSER_NEXT, 0, -1, ">", false);
  }
  static const char *trigs[] = {"Girdi", "Temas", "Süre"};
  static const char *acts[] = {"Hareket", "Ses", "Sahne", "+10 puan"};
  for (int j = 0; j < visible && j + s->offset < count; ++j) {
    int i = j + s->offset;
    const StudioRule *r = &s->studio_rules[i];
    const char *trigger = r->trigger >= 0 && r->trigger <= SR_TRIG_TIMER
                              ? trigs[r->trigger]
                              : "Geçersiz";
    const char *action = r->effect >= 0 && r->effect <= SR_ACT_ADD_SCORE
                             ? acts[r->effect]
                             : "Geçersiz";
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
    const char *prefix = bad_dst   ? "[!] Eksik hedef: "
                         : bad_src ? "[!] Eksik kaynak: "
                         : bad_wav ? "[!] Eksik ses: "
                         : row_err ? "[!] "
                                   : "";
    if (r->trigger == SR_TRIG_COLLIDE)
      SDL_snprintf(detail, sizeof(detail), "%s%s + %s   %s", prefix, name,
                   rule_node_name(s, r->target_id), r->payload);
    else if (r->trigger == SR_TRIG_TIMER) {
      SDL_snprintf(detail, sizeof(detail), "%s%s", prefix,
                   SDL_strcmp(r->payload, "restart") == 0 ? "Yeniden başlat"
                                                          : r->payload);
      SDL_snprintf(value, sizeof(value), "%u ms", r->interval_ms);
    } else {
      SDL_snprintf(detail, sizeof(detail), "%s%s", prefix, name);
      if (r->trigger == SR_TRIG_INPUT && r->effect == SR_ACT_MOVE)
        SDL_snprintf(value, sizeof(value), "%.1f birim/sn", (double)r->speed);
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
    const MtRect row_r = area(14, mid - 10, w - 28, 20);
    framed(s, row_r, BAR, row_err ? RED : LINE);
    box(s, area(row_r.x + 1, row_r.y + 1, 2, row_r.height - 2),
        row_err ? RED : ACCENT);
    label(s, 23, mid, 0, DIM, num, 24);
    label(s, 54, mid, 1, LIGHT, trigger, 78);
    label(s, 138, mid, 0, LIGHT, action, 92);
    label(s, 236, mid, 0, row_err ? RED : LIGHT, detail,
          SDL_max(60.0f, detail_w));
    if (value[0]) {
      label(s, w - 236, mid, 0, LIGHT, value, 100);
      if (editable && has_scene)
        button(s, area(w - 340, mid - 10, 60, 20), RULE_NEXT_SCENE, i, -1,
               "Sahne", false);
      else if (editable && has_source)
        button(s, area(w - 340, mid - 10, 60, 20), RULE_NEXT_SOURCE, i, -1,
               "Kaynak", false);
      if (editable && has_step) {
        button(s, area(w - 274, mid - 10, 32, 20), RULE_DECREASE, i, -1, "-",
               false);
        button(s, area(w - 130, mid - 10, 32, 20), RULE_INCREASE, i, -1, "+",
               false);
      }
    } else if (editable && has_target) {
      if (has_audio) {
        button(s, area(w - 290, mid - 10, 60, 20), RULE_NEXT_SOURCE, i, -1,
               "Kaynak", false);
        button(s, area(w - 224, mid - 10, 60, 20), RULE_NEXT_TARGET, i, -1,
               "Hedef", false);
        button(s, area(w - 158, mid - 10, 60, 20), RULE_NEXT_AUDIO, i, -1,
               "Ses", false);
      } else {
        button(s, area(w - 224, mid - 10, 60, 20), RULE_NEXT_SOURCE, i, -1,
               "Kaynak", false);
        button(s, area(w - 158, mid - 10, 60, 20), RULE_NEXT_TARGET, i, -1,
               "Hedef", false);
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
  s->browser_hint_visible = false;
  s->browser_hint_rect = area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < 120.0f)
    sh = 172.0f;
  float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  float y = s->layout.statusbar.y - sh;
  box(s, area(0, y, w, sh), BASE);
  box(s, area(0, y, w, 41), BAR);
  box(s, area(0, y, w, 1), LINE);
  if (s->filter >= 3)
    box(s, area(0, y + 41, w, 1), LINE);
  icon(s, 6, 15, y + 13, ACCENT);
  label(s, 44, y + 23, 1, LIGHT, "Varlıklar", 100);
  const char *filters[] = {"Tümü", "Görsel", "Ses"};
  for (int i = 0; i < 3; ++i)
    button(s, area(141 + (float)i * 72, y + 10, 66, 26), FILTER, i, -1,
           filters[i], s->filter == i);
  char diag_label[32];
  SDL_snprintf(diag_label, sizeof(diag_label), "Tanı %d", s->diag_count);
  button(s, area(357, y + 10, 74, 26), FILTER, 3, -1, diag_label,
         s->filter == 3);
  button(s, area(437, y + 10, 58, 26), FILTER, 4, -1, "Anim", s->filter == 4);
  button(s, area(501, y + 10, 62, 26), FILTER, 5, -1, "Efekt", s->filter == 5);
  button(s, area(569, y + 10, 62, 26), FILTER, 6, -1, "Kural", s->filter == 6);
  if (s->filter == 6) {
    rule_browser(s, w, y, sh);
    return;
  }
  if (s->filter == 5) {
    const char *align_h[] = {"Sol", "Orta", "Sağ"};
    const char *align_v[] = {"Üst", "Orta", "Alt"};
    char t1[48], t2[48], t3[48], t4[48];
    SDL_snprintf(t1, sizeof(t1), "Ömür: %u ms", s->fx.particle_life_ms);
    SDL_snprintf(t2, sizeof(t2), "Ses: %%%d",
                 (int)roundf(s->fx.audio_volume * 100.0f));
    SDL_snprintf(t3, sizeof(t3), "HUD Yatay: %s", align_h[s->fx.hud_h]);
    SDL_snprintf(t4, sizeof(t4), "HUD Dikey: %s", align_v[s->fx.hud_v]);
    label(s, 18, y + 60, 0, LIGHT, t1, 130);
    button(s, area(152, y + 46, 36, 26), FX_LIFE_DEC, 0, -1, "-", false);
    button(s, area(192, y + 46, 36, 26), FX_LIFE_INC, 0, -1, "+", false);
    button(s, area(236, y + 46, 74, 26), FX_BURST, 0, -1, "Patlat", false);
    label(s, 18, y + 96, 0, LIGHT, t2, 130);
    button(s, area(152, y + 82, 36, 26), FX_VOL_DEC, 0, -1, "-", false);
    button(s, area(192, y + 82, 36, 26), FX_VOL_INC, 0, -1, "+", false);
    button(s, area(18, y + 118, 140, 28), FX_HUD_H, 0, -1, t3, false);
    button(s, area(166, y + 118, 140, 28), FX_HUD_V, 0, -1, t4, false);
    if (!s->app.playing)
      button(s, area(314, y + 118, 74, 28), FX_RESET, 0, -1, "Sıfırla", false);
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
    button(s, area(14, y + 44, 68, 22), ANIM_ADD, 0, -1, "+ Kare", false);
    button(s, area(88, y + 44, 32, 22), ANIM_MOVE_LEFT, 0, -1, "<", false);
    button(s, area(124, y + 44, 32, 22), ANIM_MOVE_RIGHT, 0, -1, ">", false);
    button(s, area(164, y + 44, 46, 22), ANIM_DEC_MS, 0, -1, "-ms", false);
    button(s, area(214, y + 44, 48, 22), ANIM_INC_MS, 0, -1, "+ms", false);
    button(s, area(270, y + 44, 68, 22), ANIM_MODE, 0, -1,
           mode == MT_ANIM_LOOP ? "Döngü" : "Tek", mode == MT_ANIM_LOOP);
    button(s, area(344, y + 44, 68, 22), ANIM_PLAY, 0, -1,
           s->anim_playing ? "Dur" : "Oynat", s->anim_playing);
    if (!s->app.playing && frame_count > 0)
      button(s, area(418, y + 44, 52, 22), ANIM_DELETE, 0, -1, "Sil", false);
    if (!s->app.playing) {
      if (w >= 546.0f)
        button(s, area(476, y + 44, 66, 22), ANIM_ADD_PNG, 0, -1, "+PNG",
               false);
      if (w >= 618.0f)
        button(s, area(548, y + 44, 66, 22), ANIM_BIND_PNG, 0, -1, "Bağla",
               false);
      if (w >= 712.0f)
        button(s, area(620, y + 44, 88, 22), ANIM_NEXT_PNG, 0, -1, "PNG>",
               false);
      button(s, area(14, y + 70, 68, 22), ANIM_ADD_ATLAS, 0, -1, "+Atlas",
             false);
      button(s, area(86, y + 70, 68, 22), ANIM_BIND_ATLAS, 0, -1, "A.Bağla",
             false);
      button(s, area(158, y + 70, 68, 22), ANIM_NEXT_ATLAS, 0, -1, "Atlas>",
             false);
      button(s, area(230, y + 70, 64, 22), ANIM_NEXT_ATLAS_FRAME, 0, -1,
             "Kare>", false);
      button(s, area(298, y + 70, 64, 22), ANIM_RELOAD_ATLAS, 0, -1, "Yenile",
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
    const float info_x = s->app.playing ? 14.0f : 370.0f;
    const float info_w = fmaxf(80.0f, w - info_x - 10.0f);
    if (!s->app.playing && ai >= 0 && afi >= 0) {
      const StudioAtlas *at = &s->atlases[ai];
      const StudioAtlasFrame *af = &at->frames[afi];
      framed(s, area(info_x, y + 73, 18, 16), FIELD, LINE);
      thumbnail_tex(s, af->texture, af->aspect,
                    area(info_x + 1, y + 74, 16, 14));
      char atlas_info[192];
      SDL_snprintf(atlas_info, sizeof(atlas_info),
                   "Atlas: %s#%s (%dx%d · %d,%d)", at->name, af->id, af->w,
                   af->h, af->x, af->y);
      label(s, info_x + 22.0f, y + 81, 0, LIGHT, atlas_info,
            fmaxf(40.0f, info_w - 24.0f));
    } else if (!s->app.playing && broken_atlas >= 0) {
      s->non_color_error_drawn = true;
      char err_info[192];
      SDL_snprintf(err_info, sizeof(err_info), "[!] Bozuk atlas: %s",
                   s->atlases[broken_atlas].name);
      label(s, info_x, y + 81, 0, RED, err_info, info_w);
    } else {
      char obj_info[192];
      const int pi = studio_active_png_index(s);
      if (sel_node && clip) {
        SDL_snprintf(obj_info, sizeof(obj_info), "Nesne: %s · %zu kare (%s)",
                     sel_node->name, clip->count,
                     clip->mode == MT_ANIM_LOOP ? "Döngü" : "Tek");
      } else if (sel_node && pi >= 0) {
        SDL_snprintf(obj_info, sizeof(obj_info), "Nesne: %s · PNG: %s",
                     sel_node->name, s->media[pi].name);
      } else if (sel_node) {
        SDL_snprintf(obj_info, sizeof(obj_info), "Nesne: %s · Klip yok",
                     sel_node->name);
      } else {
        SDL_strlcpy(obj_info, "Nesne seçili değil (genel çizelge)",
                    sizeof(obj_info));
      }
      label(s, info_x, y + 81, 0, sel_node ? LIGHT : DIM, obj_info, info_w);
    }
    if (!frame_count) {
      const char *empty_msg =
          clip       ? "Klip boş. +PNG veya +Atlas ile kare ekleyin."
          : sel_node ? "Kare eklemek için +PNG, +Atlas veya + Kare tıklayın."
                     : "Kare eklemek için + Kare tıklayın.";
      label(s, 18, y + 128, 0, DIM, empty_msg, fmaxf(120.0f, w - 36.0f));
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
    const int cols = SDL_max(1, (int)((w - 28) / 86));
    for (size_t j = 0; j < frame_count && (int)j < cols; ++j) {
      const MtAnimFrame f = clip ? clip->frames[j] : s->timeline.frames[j];
      const MtRect card = area(14 + (float)j * 86, y + 96, 80, 72);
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
          framed(s, card,
                 active  ? SELECTED
                 : hover ? HOVER
                         : BAR,
                 miss     ? RED
                 : active ? GOLD
                 : sel    ? ACCENT
                          : LINE);
          framed(s, area(card.x + 6, card.y + 4, 68, 32), FIELD,
                 miss ? RED : LINE);
          if (af)
            thumbnail_tex(s, af->texture, af->aspect,
                          area(card.x + 8, card.y + 6, 64, 28));
          else
            icon(s, 13, card.x + 30, card.y + 10, RED);
          label(s, card.x + 6, card.y + 46, 1,
                miss     ? RED
                : active ? WHITE
                         : LIGHT,
                miss ? "[!] Eksik" : af->id, 68);
          label(s, card.x + 6, card.y + 61, 0, active ? WHITE : DIM, t2, 68);
        } else {
          Media *fm = src->kind == STUDIO_ANIM_SRC_PNG_PATH
                          ? studio_find(s, src->data.png.path)
                          : NULL;
          const bool miss = src->kind == STUDIO_ANIM_SRC_PNG_PATH &&
                            (!fm || fm->broken || fm->audio || !fm->texture.id);
          if (miss)
            s->non_color_error_drawn = true;
          framed(s, card,
                 active  ? SELECTED
                 : hover ? HOVER
                         : BAR,
                 miss     ? RED
                 : active ? GOLD
                 : sel    ? ACCENT
                          : LINE);
          framed(s, area(card.x + 6, card.y + 4, 68, 32), FIELD,
                 miss ? RED : LINE);
          thumbnail(s, fm, area(card.x + 8, card.y + 6, 64, 28));
          label(s, card.x + 6, card.y + 46, 1,
                miss     ? RED
                : active ? WHITE
                         : LIGHT,
                miss ? "[!] Eksik" : (fm ? fm->name : "Kare"), 68);
          label(s, card.x + 6, card.y + 61, 0, active ? WHITE : DIM, t2, 68);
        }
      } else {
        framed(s, card,
               active  ? SELECTED
               : hover ? HOVER
                       : BAR,
               active ? GOLD
               : sel  ? ACCENT
                      : LINE);
        char t1[24];
        SDL_snprintf(t1, sizeof(t1), "Kare %u", f.frame_index);
        label(s, card.x + 8, card.y + 24, 1, active ? WHITE : LIGHT, t1, 68);
        label(s, card.x + 8, card.y + 50, 0, active ? WHITE : DIM, t2, 68);
      }
    }
    return;
  }
  if (s->filter == 3) {
    if (!s->diag_count) {
      label(s, 22, y + 88, 0, DIM, "Önizleme tanısı temiz.", 340);
      return;
    }
    const int visible = 4;
    s->offset = SDL_clamp(s->offset, 0, SDL_max(s->diag_count - visible, 0));
    if (s->diag_count > visible) {
      button(s, area(w - 84, y + 9, 32, 28), BROWSER_PREV, 0, -1, "<", false);
      button(s, area(w - 46, y + 9, 32, 28), BROWSER_NEXT, 0, -1, ">", false);
    }
    for (int j = 0; j < visible && j + s->offset < s->diag_count; ++j) {
      const int idx = j + s->offset;
      const MtRect row_r = area(14, y + 46 + (float)j * 29, w - 28, 26);
      const bool hover = hot(s, row_r, DIAG_JUMP, idx);
      framed(s, row_r, hover ? HOVER : BAR, LINE);
      box(s, area(row_r.x + 1, row_r.y + 1, 2, row_r.height - 2), RED);
      label(s, row_r.x + 12, row_r.y + 13, 0, RED, s->diags[idx].message,
            row_r.width - 24);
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
    button(s, area(w - 84, y + 9, 32, 28), BROWSER_PREV, 0, -1, "<", false);
    button(s, area(w - 46, y + 9, 32, 28), BROWSER_NEXT, 0, -1, ">", false);
  }
  const float right_edge = has_arrows ? w - 92.0f : w - 16.0f;
  const float search_x = 644.0f;
  const float search_w = 144.0f;
  const float hint_inline_x = search_x + search_w + 10.0f;
  const bool inline_hint = (right_edge - hint_inline_x) >= 120.0f;
  if (inline_hint) {
    box(s, area(0, y + 41, w, 1), LINE);
    const float sw = has_af ? search_w - 24.0f : search_w;
    const MtRect sb = area(search_x, y + 11, sw, 24);
    const bool shover = hot(s, sb, ASSET_SEARCH, 0);
    framed(s, sb, shover ? HOVER : FIELD, s->searching_assets ? ACCENT : LINE);
    label(s, sb.x + 7, sb.y + 12, 0, has_af ? LIGHT : DIM,
          has_af ? s->asset_filter : "Varlık ara...", sb.width - 12);
    if (has_af)
      button(s, area(search_x + sw + 2, y + 11, 22, 24), ASSET_SEARCH_CLEAR, 0,
             -1, "×", false);
    const float avail = right_edge - hint_inline_x;
    const char *hint = avail >= 250.0f ? "PNG veya WAV dosyasını buraya bırak"
                                       : "PNG/WAV bırak";
    label(s, hint_inline_x, y + 23, 0, DIM, hint, avail);
    s->browser_hint_rect = area(hint_inline_x, y + 14, avail, 18);
    s->browser_hint_visible = true;
  } else {
    box(s, area(0, y + 36, w, 20), PANEL);
    box(s, area(0, y + 56, w, 1), LINE);
    const float sw = has_af ? 124.0f : 148.0f;
    const MtRect sb = area(16, y + 37, sw, 18);
    const bool shover = hot(s, sb, ASSET_SEARCH, 0);
    framed(s, sb, shover ? HOVER : FIELD, s->searching_assets ? ACCENT : LINE);
    label(s, sb.x + 6, sb.y + 9, 0, has_af ? LIGHT : DIM,
          has_af ? s->asset_filter : "Varlık ara...", sb.width - 10);
    if (has_af)
      button(s, area(16 + sw + 2, y + 37, 22, 18), ASSET_SEARCH_CLEAR, 0, -1,
             "×", false);
    const float hx = 172.0f;
    const float hint_w = SDL_max(120.0f, w - hx - 16.0f);
    label(s, hx, y + 46, 0, DIM, "PNG veya WAV dosyasını buraya bırak", hint_w);
    s->browser_hint_rect = area(hx, y + 39, hint_w, 14);
    s->browser_hint_visible = true;
  }
  const float card_y = inline_hint ? y + 48.0f : y + 58.0f;
  const float card_h = inline_hint ? 110.0f : 102.0f;
  const float thumb_bg_h = inline_hint ? 74.0f : 66.0f;
  const float thumb_h = inline_hint ? 64.0f : 56.0f;
  const float name_dy = inline_hint ? 94.0f : 86.0f;
  if (!count)
    label(s, 22, card_y + 45.0f, 0, DIM, "Bu filtrede varlık yok.", 340);
  for (int j = 0; j < columns && j + s->offset < count; ++j) {
    int i = indices[j + s->offset];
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
    float x = 14 + (float)j * 118;
    MtRect b = area(x, card_y, 108, card_h);
    bool hover = hot(s, b, ASSET, i);
    bool selected =
        s->app.selected < s->app.scene.count &&
        SDL_strcmp(s->app.scene.nodes[s->app.selected].asset, m->path) == 0;
    bool png_picked = !m->audio && !m->broken && s->selected_asset == i;
    framed(s, b,
           selected ? (hover ? ACCENT_HOVER : SELECTED)
           : hover  ? HOVER
                    : BAR,
           selected     ? ACCENT
           : png_picked ? GOLD
                        : LINE);
    framed(s, area(x + 4, card_y + 4, 100, thumb_bg_h), FIELD,
           selected     ? ACCENT
           : png_picked ? GOLD
                        : LINE);
    thumbnail(s, m, area(x + 9, card_y + 9, 90, thumb_h));
    label(s, x + 10, card_y + name_dy, selected,
          selected    ? WHITE
          : m->broken ? RED
                      : LIGHT,
          caption, 90);
    if (selected || png_picked || hover)
      box(s, area(x + 1, card_y + card_h - 2, 106, 2),
          selected     ? WHITE
          : png_picked ? GOLD
                       : ACCENT);
  }
}

/** Alt panelde son durum iletilerini en yeni ilk sırayla gösteren Çıktı
 * Günlüğü.
 */
static void output_log(Studio *s) {
  s->browser_hint_visible = false;
  s->browser_hint_rect = area(0, 0, 0, 0);
  float sh = s->layout.statusbar.y -
             (s->layout.viewport.y + s->layout.viewport.height);
  if (sh < 120.0f)
    sh = 172.0f;
  const float w = s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
  const float y = s->layout.statusbar.y - sh;
  box(s, area(0, y, w, sh), BASE);
  box(s, area(0, y, w, 34), BAR);
  box(s, area(0, y, w, 1), LINE);
  box(s, area(0, y + 34, w, 1), LINE);
  icon(s, 15, 14, y + 7, ACCENT);
  label(s, 42, y + 17, 1, LIGHT, "Çıktı Günlüğü", fmaxf(40.0f, w - 160.0f));
  if (w >= 220.0f)
    button(s, area(w - 86.0f, y + 5.0f, 74.0f, 24.0f), SHELL_LOG, 0, -1,
           "Varlıklar", false);
  const int count = SDL_clamp(s->log_count, 0, 6);
  const int max_rows = SDL_clamp((int)((sh - 42.0f) / 20.0f), 1, 6);
  const int rows = SDL_min(count, max_rows);
  if (rows <= 0) {
    label(s, 18, y + 58, 0, DIM, "Henüz günlük kaydı yok.",
          fmaxf(40.0f, w - 36.0f));
    return;
  }
  for (int i = 0; i < rows; ++i) {
    const float ry = y + 40.0f + (float)i * 20.0f;
    const MtRect rr = area(12, ry, fmaxf(40.0f, w - 24.0f), 18);
    if (i % 2 == 0)
      box(s, rr, PANEL);
    box(s, area(rr.x, rr.y + 2, 2, 14), i == 0 ? ACCENT : LINE);
    label(s, rr.x + 10, ry + 9, i == 0 ? 1 : 0, i == 0 ? WHITE : LIGHT,
          s->log_lines[i], fmaxf(24.0f, rr.width - 16.0f));
  }
}

/** Açık üst menüye (Dosya, Düzen, Görünüm) ait açılır komut listesini çizer. */
static void shell_dropdown(Studio *s) {
  if (s->shell_menu < 1 || s->shell_menu > 3)
    return;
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
  MenuItem items[10];
  int count = 0;
  float mx = 104.0f;
  if (s->shell_menu == 1) {
    mx = 104.0f;
    items[count++] =
        (MenuItem){"Yeni Proje...", "", PROJECT_NEW, 0, false, false};
    items[count++] =
        (MenuItem){"Proje Aç...", "", PROJECT_OPEN, 0, false, true};
    items[count++] = (MenuItem){"Sahneyi Kaydet",   "S",   COMMAND,
                                MT_ECMD_SAVE_SCENE, false, false};
    items[count++] = (MenuItem){"Sahneyi Yükle",    "L",   COMMAND,
                                MT_ECMD_LOAD_SCENE, false, true};
    if (s->has_project) {
      items[count++] = (MenuItem){"Yeni Sahne", "", SCENE_NEW, 0, false, false};
      if (s->project_scene_count > 1)
        items[count++] =
            (MenuItem){"Sonraki Sahne", "", SCENE_NEXT, 0, false, false};
      items[count++] =
          (MenuItem){"Oyunu Paketle", "", EXPORT_GAME, 0, false, false};
    }
    items[count++] = (MenuItem){"Varlık Listesi Yaz",    "E",   COMMAND,
                                MT_ECMD_EXPORT_MANIFEST, false, false};
  } else if (s->shell_menu == 2) {
    mx = 166.0f;
    items[count++] =
        (MenuItem){"Geri Al", "Z", COMMAND, MT_ECMD_UNDO, false, false};
    items[count++] =
        (MenuItem){"Yinele", "Y", COMMAND, MT_ECMD_REDO, false, true};
    items[count++] =
        (MenuItem){"Nesne Ekle", "N", COMMAND, MT_ECMD_ADD_NODE, false, false};
    items[count++] =
        (MenuItem){"Nesneyi Çoğalt", "Ctrl+D", DUPLICATE_NODE, 0, false, false};
    items[count++] = (MenuItem){"Nesneyi Sil",       "Sil", COMMAND,
                                MT_ECMD_DELETE_NODE, false, true};
    items[count++] =
        (MenuItem){"Izgaraya Hizala", "G",  COMMAND, MT_ECMD_TOGGLE_SNAP,
                   s->app.grid_snap,  false};
  } else {
    mx = 228.0f;
    items[count++] =
        (MenuItem){"Sol Panel", "F9", SHELL_PANEL, 9, !s->hide_left, false};
    items[count++] =
        (MenuItem){"Sağ Panel", "F10", SHELL_PANEL, 10, !s->hide_right, false};
    items[count++] = (MenuItem){
        "İçerik Rafı", "F11", SHELL_PANEL, 11, !s->hide_bottom && !s->show_log,
        false};
    items[count++] =
        (MenuItem){"Çıktı Günlüğü", "F7", SHELL_LOG, 0, s->show_log, true};
    items[count++] = (MenuItem){"Panelleri Takas Et", "F12", SHELL_PANEL, 12,
                                s->swap_sides,        false};
    items[count++] =
        (MenuItem){"Düzeni Sıfırla", "F8", SHELL_PANEL, 8, false, true};
    items[count++] = (MenuItem){"Izgara", "", GRID, 0, s->grid, false};
    items[count++] = (MenuItem){"Seçim Tutamaçları", "",   SHELL_GIZMO, 0,
                                !s->hide_gizmo,      false};
    items[count++] = (MenuItem){"Arka Plan", "", BACKDROP, 0, s->sky, false};
    items[count++] =
        (MenuItem){"Kamerayı Ortala", "F", CENTER, 0, false, false};
  }
  const float mw = 248.0f;
  float mh = 8.0f;
  for (int i = 0; i < count; ++i)
    mh += 26.0f + (items[i].separator ? 5.0f : 0.0f);
  const MtRect card = area(mx, 23.0f, mw, mh);
  framed(s, card, PANEL, LINE);
  box(s, area(card.x, card.y, card.width, 1), ACCENT);
  float ry = card.y + 4.0f;
  for (int i = 0; i < count; ++i) {
    const MtRect rr = area(card.x + 4.0f, ry, mw - 8.0f, 24.0f);
    const bool hov = hot(s, rr, items[i].action, items[i].index);
    const bool has_sc = items[i].shortcut[0] != '\0';
    if (hov)
      box(s, rr, SELECTED);
    if (items[i].checked)
      box(s, area(rr.x + 6.0f, rr.y + 8.0f, 6.0f, 8.0f), hov ? WHITE : ACCENT);
    label(s, rr.x + 18.0f, rr.y + 12.0f, hov ? 1 : 0, hov ? WHITE : LIGHT,
          items[i].text, has_sc ? mw - 86.0f : mw - 30.0f);
    if (has_sc)
      label(s, rr.x + mw - 64.0f, rr.y + 12.0f, 0, hov ? WHITE : DIM,
            items[i].shortcut, 54.0f);
    ry += 26.0f;
    if (items[i].separator) {
      box(s, area(card.x + 8.0f, ry + 2.0f, mw - 16.0f, 1.0f), LINE);
      ry += 5.0f;
    }
  }
}

static void recovery_banner(Studio *s) {
  if (!s->has_recovery || s->app.playing || s->pending != PENDING_NONE)
    return;
  const MtRect vp = s->layout.viewport;
  if (vp.width < 240.0f || vp.height < 80.0f)
    return;
  const float bw = fminf(vp.width - 16.0f, 444.0f);
  const float bh = 36.0f;
  const float bx = floorf(vp.x + (vp.width - bw) * 0.5f);
  const float by = floorf(vp.y + vp.height - bh - 10.0f);
  const MtRect card = area(bx, by, bw, bh);
  framed(s, card, PANEL, GOLD);
  const float btn_w = 78.0f, btn_h = 26.0f, btn_y = by + 5.0f;
  const float discard_x = bx + bw - btn_w - 8.0f;
  const float apply_x = discard_x - btn_w - 6.0f;
  const char *msg =
      bw >= 360.0f ? "[!] Otomatik kayıt bulundu" : "[!] Otomatik kayıt";
  label(s, bx + 10.0f, by + 11.0f, 0, GOLD, msg, apply_x - (bx + 14.0f));
  button(s, area(apply_x, btn_y, btn_w, btn_h), RECOVERY_APPLY, 0, -1, "Kurtar",
         true);
  button(s, area(discard_x, btn_y, btn_w, btn_h), RECOVERY_DISCARD, 0, -1,
         "Yoksay", false);
  s->recovery_banner_drawn = true;
  s->non_color_error_drawn = true;
}

static void prompt_dialog(Studio *s) {
  if (s->pending == PENDING_NONE)
    return;
  const float sw = (float)s->app.width, sh = (float)s->app.height;
  MtColor dim = {0.0f, 0.0f, 0.0f, 0.58f};
  if (mt_ui_rect(s->renderer, area(0, 0, sw, sh), dim) != MT_SUCCESS)
    s->ok = false;
  const float cw = 432, ch = 154;
  const float cx = floorf((sw - cw) * 0.5f);
  const float cy = floorf((sh - ch) * 0.5f);
  const MtRect card = area(cx, cy, cw, ch);
  s->hit_count = 0;
  framed(s, card, PANEL, GOLD);
  label(s, cx + 22, cy + 30, 1, LIGHT, "Kaydedilmemiş değişiklikler var",
        cw - 44);
  const char *detail =
      s->pending == PENDING_QUIT
          ? "Çıkmadan önce değişiklikleri kaydetmek ister misiniz?"
      : s->pending == PENDING_LOAD ? "Yeniden yüklemeden önce kaydedilsin mi?"
                                   : "Proje değiştirmeden önce kaydedilsin mi?";
  label(s, cx + 22, cy + 62, 0, DIM, detail, cw - 44);
  button(s, area(cx + 22, cy + 100, 118, 34), PROMPT_SAVE, 0, 5, "Kaydet",
         true);
  button(s, area(cx + 152, cy + 100, 116, 34), PROMPT_DISCARD, 0, -1, "Vazgeç",
         false);
  button(s, area(cx + 280, cy + 100, 130, 34), PROMPT_CANCEL, 0, -1, "İptal",
         false);
}

bool studio_draw(Studio *s) {
  s->hit_count = 0;
  s->focus_visible = false;
  s->non_color_error_drawn = false;
  s->recovery_banner_drawn = false;
  s->perf_hud_drawn = false;
  s->rule_trace_drawn = false;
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
  MtRect bar = s->layout.statusbar;
  box(s, bar, FIELD);
  box(s, area(bar.x, bar.y, bar.width, 1), LINE);
  button(s, area(bar.x + 6.0f, bar.y + 3.0f, 88.0f, 22.0f), SHELL_PANEL, 11, -1,
         "İçerik F11", !s->hide_bottom && !s->show_log);
  button(s, area(bar.x + 98.0f, bar.y + 3.0f, 88.0f, 22.0f), SHELL_LOG, 0, -1,
         "Günlük F7", !s->hide_bottom && s->show_log);
  box(s, area(bar.x + 192.0f, bar.y + 5.0f, 1.0f, 18.0f), LINE);
  const float status_x = bar.x + 202.0f;
  const float status_limit = fmaxf(40.0f, bar.width - 295.0f - status_x);
  label(s, status_x, bar.y + 14, 0, DIM, s->app.status, status_limit);
  const char *hint = "Sağ tuş: Kaydır    ·    Tekerlek: Yakınlaştır";
  for (int i = s->hit_count - 1; i >= 0; --i) {
    Hit h = s->hits[i];
    if (!studio_inside(h.area, s->mouse))
      continue;
    switch (h.action) {
    case SHELL_MENU:
      hint = "Menü komutlarını aç veya kapat";
      break;
    case SHELL_PANEL:
      hint = h.index == 11 ? "İçerik rafını göster veya gizle   ·   F11"
                           : "Panel görünümünü düzenle";
      break;
    case SHELL_LOG:
      hint = "Çıktı günlüğünü göster veya gizle   ·   F7";
      break;
    case SHELL_SPEED:
      hint = "Kamera kaydırma hızı (1x / 2x / 0.5x)";
      break;
    case SHELL_GIZMO:
      hint = "Seçim tutamaçlarını göster veya gizle";
      break;
    case RENAME:
      hint = "Nesne adını düzenle";
      break;
    case DUPLICATE_NODE:
      hint = "Seçili nesneyi çoğalt   ·   Ctrl+D";
      break;
    case PARENT_PICK:
      hint = "Üst nesneyi ağaçtan seç";
      break;
    case PARENT_CLEAR:
      hint = "Üst nesneyi Kök yap";
      break;
    case PROJECT_NEW:
      hint = "Boş klasörde yeni proje oluştur";
      break;
    case PROJECT_OPEN:
      hint = "Proje (.mtproj) aç";
      break;
    case RECOVERY_APPLY:
      hint = "Otomatik kaydı sahneye geri yükle";
      break;
    case RECOVERY_DISCARD:
      hint = "Otomatik kaydı sil ve mevcut sahneyle devam et";
      break;
    case PREFAB_RESET:
      hint = "Yerel değişiklikleri kaynak Prefab'a döndür   ·   Ctrl+Shift+R";
      break;
    case PREFAB_DETACH:
      hint = "Seçili nesneyi Prefab bağlantısından ayır";
      break;
    case PREVIEW_PAUSE:
      hint = "Önizlemeyi duraklat veya sürdür   ·   P";
      break;
    case PREVIEW_STEP:
      hint = "Tek sabit adım ilerlet   ·   .";
      break;
    case DIAG_JUMP:
      hint = "İlgili nesneye git ve seç";
      break;
    case ANIM_ADD_PNG:
      hint = "Seçili PNG'yi seçili nesnenin klibine kare olarak ekle";
      break;
    case ANIM_BIND_PNG:
      hint = "Seçili PNG'yi seçili animasyon karesine bağla";
      break;
    case ANIM_NEXT_PNG:
      hint = "Sonraki geçerli PNG kaynağını seç";
      break;
    case ANIM_ADD_ATLAS:
      hint = "Seçili atlas karesini seçili nesnenin klibine ekle";
      break;
    case ANIM_BIND_ATLAS:
      hint = "Seçili atlas karesini seçili animasyon karesine bağla";
      break;
    case ANIM_NEXT_ATLAS:
      hint = "Sonraki geçerli atlas dosyasını seç";
      break;
    case ANIM_NEXT_ATLAS_FRAME:
      hint = "Atlastaki sonraki kararlı kare kimliğini seç";
      break;
    case ANIM_RELOAD_ATLAS:
      hint = "Projedeki atlas dosyalarını yeniden yükle";
      break;
    case PROPERTY:
      hint = "Tıkla: yaz   ·   Sürükle: ayarla";
      break;
    case ASSET:
      hint = s->media[h.index].broken  ? "Bozuk dosya"
             : s->media[h.index].audio ? "Dinlemek için tıkla"
                                       : "Sahneye veya özelliklere sürükle";
      break;
    case TOOL:
      hint = h.index == 0   ? "Seç ve taşı   ·   1"
             : h.index == 1 ? "Karo çiz   ·   2"
                            : "Çarpışma alanı çiz   ·   3";
      break;
    case VISIBLE:
      hint = "Göster veya gizle";
      break;
    case GRID:
      hint = "Izgarayı aç/kapa   ·   [ / ]: adım boyutu";
      break;
    case CENTER:
      hint = "Kamerayı sıfırla   ·   F";
      break;
    case BACKDROP:
      hint = "Arka planı göster veya gizle";
      break;
    case COMMAND:
      if (h.index == MT_ECMD_LOAD_SCENE)
        hint = "Kaydı aç   ·   L";
      if (h.index == MT_ECMD_UNDO)
        hint = "Geri al   ·   Z";
      if (h.index == MT_ECMD_REDO)
        hint = "Yinele   ·   Y";
      break;
    default:
      break;
    }
    break;
  }
  label(s, bar.width - 287, bar.y + 14, 0, DIM, hint, 282);
  const int split =
      s->drag_split ? s->drag_split : studio_splitter_hit(s, s->mouse);
  if (split == 1)
    box(s,
        area((s->swap_sides ? s->layout.hierarchy.x : s->layout.viewport.x) - 1,
             s->layout.hierarchy.y, 3, s->layout.hierarchy.height),
        ACCENT);
  else if (split == 2)
    box(s,
        area((s->swap_sides ? s->layout.viewport.x : s->layout.inspector.x) - 1,
             s->layout.inspector.y, 3, s->layout.inspector.height),
        ACCENT);
  else if (split == 3)
    box(s,
        area(0, s->layout.viewport.y + s->layout.viewport.height - 1,
             s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x, 3),
        ACCENT);
  if (s->drag_asset >= 0)
    thumbnail(s, &s->media[s->drag_asset],
              area(s->mouse.x - 30, s->mouse.y - 30, 60, 60));
  shell_dropdown(s);
  prompt_dialog(s);
  return s->ok;
}
