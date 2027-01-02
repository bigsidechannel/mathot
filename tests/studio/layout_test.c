#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1.0f; }

static bool send_key(SDL_Keycode key) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = key}};
  return SDL_PushEvent(&e);
}

static bool rects_overlap_160(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool hits_ok_160(const Studio *s) {
  if (!s || s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  for (int i = 0; i < s->hit_count; ++i) {
    const MtRect r = s->edit->hits[i].area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f)
      return false;
  }
  return true;
}

static bool no_overlap_actions_160(const Studio *s, const Action *acts,
                                   int act_count, int expected_min) {
  MtRect rects[64];
  int n = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    bool match = false;
    for (int k = 0; k < act_count; ++k) {
      if (s->edit->hits[i].action == acts[k]) {
        match = true;
        break;
      }
    }
    if (!match)
      continue;
    const MtRect r = s->edit->hits[i].area;
    for (int j = 0; j < n; ++j) {
      if (rects_overlap_160(r, rects[j]))
        return false;
    }
    if (n < 64)
      rects[n++] = r;
  }
  return n >= expected_min;
}

static int find_media_160(const Studio *s, const char *rel) {
  for (int i = 0; i < s->count; ++i) {
    if (SDL_strcmp(s->media[i].path, rel) == 0)
      return i;
  }
  return -1;
}

static int find_folder_160(const Studio *s, const char *rel) {
  for (int i = 0; i < s->edit->folder_count; ++i) {
    if (SDL_strcmp(s->edit->folders[i].path, rel) == 0)
      return i;
  }
  return -1;
}

static bool capture_png_160(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw(s))
      return false;
    if (mt_renderer_capture(s->renderer, clear_bg, &img) != MT_SUCCESS)
      return false;
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}

static bool write_text_file_160(const char *path, const char *text) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const size_t len = SDL_strlen(text);
  const bool ok = fwrite(text, 1, len, fp) == len && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool file_contains_160(const char *path, const char *needle) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  char buf[1024];
  const size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
  fclose(fp);
  buf[n] = '\0';
  return SDL_strstr(buf, needle) != NULL;
}

static bool make_fixture_160(const char *proj_dir, const char *user_png,
                             const char *user_wav) {
  const char *base = SDL_GetBasePath();
  if (!base)
    return false;
  char ref_icons[2048], ref_type[2048];
  if (SDL_snprintf(ref_icons, sizeof(ref_icons), "%seditor-data/icons.png",
                   base) >= (int)sizeof(ref_icons) ||
      SDL_snprintf(ref_type, sizeof(ref_type), "%seditor-data/type.png",
                   base) >= (int)sizeof(ref_type))
    return false;
  if (!SDL_GetPathInfo(ref_icons, NULL) || !SDL_GetPathInfo(ref_type, NULL))
    return false;

  const char *dirs[] = {"assets/icons",      "assets/type",  "assets/editor",
                        "assets/editor/sub", "assets/alpha", "assets/beta",
                        "assets/gamma",      "assets/delta"};
  for (size_t i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i) {
    char p[2048];
    if (SDL_snprintf(p, sizeof(p), "%s/%s", proj_dir, dirs[i]) >=
            (int)sizeof(p) ||
        !SDL_CreateDirectory(p))
      return false;
  }

  struct {
    const char *src;
    const char *dst;
  } copies[] = {
      {user_png, "assets/icons/icons.png"},
      {user_png, "assets/type/type.png"},
      {ref_icons, "assets/editor/icons.png"},
      {user_png, "assets/editor/type.png"},
      {user_png, "assets/editor/custom_prop.png"},
      {user_wav, "assets/editor/sub/extra.wav"},
      {user_png, "assets/alpha/a.png"},
      {user_png, "assets/beta/b.png"},
      {user_png, "assets/gamma/c.png"},
      {user_png, "assets/delta/d.png"},
  };
  for (size_t i = 0; i < sizeof(copies) / sizeof(copies[0]); ++i) {
    char dst[2048];
    if (SDL_snprintf(dst, sizeof(dst), "%s/%s", proj_dir, copies[i].dst) >=
            (int)sizeof(dst) ||
        !SDL_CopyFile(copies[i].src, dst))
      return false;
  }
  return true;
}

static bool test_corrupt_layouts_160(Studio *s, const char *cfg_path) {
  static const char *const kBad[] = {
      "bozuk-duzen-v99\nleft_w=200\nright_w=240\nbottom_h=172\n",
      "mathot-layout-v1\ncustom=1\nleft_w=NaN\nright_w=240\nbottom_h=172\n",
      "mathot-layout-v1\ncustom=1\nleft_w=200\nright_w=Inf\nbottom_h=172\n",
      "mathot-layout-v1\ncustom=1\nleft_w=-10\nright_w=240\nbottom_h=172\n",
      "mathot-layout-v1\ncustom=1\nleft_w=0\nright_w=240\nbottom_h=172\n",
      "mathot-layout-v1\ncustom=1\nleft_w=200\nright_w=240\nbottom_h=172\n"
      "unknown=1\n",
      "mathot-layout-v1\ncustom=1\nleft_w=200\nright_w=240\nbottom_h=172\n"
      "console=2\n",
  };
  for (size_t i = 0; i < sizeof(kBad) / sizeof(kBad[0]); ++i) {
    s->layout_overflow = false;
    if (!write_text_file_160(cfg_path, kBad[i]) ||
        studio_layout_load(s, cfg_path) != -1 || !s->layout_overflow)
      return false;
  }
  /* Dizin yolu da reddedilmeli. */
  char bad_dir[1152];
  if (SDL_snprintf(bad_dir, sizeof(bad_dir), "%s.dir", cfg_path) >=
      (int)sizeof(bad_dir))
    return false;
  (void)SDL_CreateDirectory(bad_dir);
  s->layout_overflow = false;
  const bool dir_ok =
      studio_layout_load(s, bad_dir) == -1 && s->layout_overflow;
  (void)SDL_RemovePath(bad_dir);
  return dir_ok;
}

bool studio_check_panels_160(Studio *s, int step, bool compact, char **args) {
  static MtVec2 orig_pos = {0};
  static float max_lw = 0.0f, max_rw = 0.0f, max_bh = 0.0f;
  static float saved_pref_lw = 0.0f;
  static bool saw_drag_node = false;
  static bool shot_saved = false;
  const char *cfg_path = args[0];
  const char *proj_dir = args[1];
  const char *user_png = args[2];
  const char *user_wav = args[3];
  const char *shot_path = args[4];
  const float d = SDL_GetWindowPixelDensity(s->window);
  SDL_strlcpy(s->edit->layout_cfg_path, cfg_path,
              sizeof(s->edit->layout_cfg_path));

  switch (step) {
  case 0: {
    saw_drag_node = false;
    shot_saved = false;
    if (!studio_new_project(s, proj_dir, "Layout160"))
      return false;
    if (!make_fixture_160(proj_dir, user_png, user_wav))
      return false;
    studio_reload_assets(s);
    /* Gerçek dahili kopya elenir; farklı içerikli type.png ve kullanıcı
     * klasörleri korunur. */
    if (find_media_160(s, "assets/editor/icons.png") >= 0 ||
        find_media_160(s, "assets/editor/type.png") < 0 ||
        find_media_160(s, "assets/editor/custom_prop.png") < 0 ||
        find_media_160(s, "assets/editor/sub/extra.wav") < 0 ||
        find_media_160(s, "assets/icons/icons.png") < 0 ||
        find_media_160(s, "assets/type/type.png") < 0 ||
        find_folder_160(s, "assets/editor") < 0 ||
        find_folder_160(s, "assets/editor/sub") < 0 ||
        find_folder_160(s, "assets/icons") < 0 ||
        find_folder_160(s, "assets/type") < 0)
      return false;
    return studio_test_key(SDLK_N);
  }
  case 1: {
    if (s->app.scene.count != 1 || !hits_ok_160(s) || s->ui_clipped_count != 0)
      return false;
    if (shot_path && shot_path[0] && !capture_png_160(s, shot_path))
      return false;
    shot_saved = (shot_path && shot_path[0]);
    /* Odak, seçim ve history kurulumu (test-only). */
    s->app.selected = 0;
    s->editing = true;
    s->edit_field = 1;
    orig_pos = s->app.scene.nodes[0].transform.translation;
    s->app.scene.nodes[0].transform.translation.x = orig_pos.x + 1.5f;
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;
    orig_pos = s->app.scene.nodes[0].transform.translation;
    MtRect r1, r2, r3;
    if (!studio_splitter_rect(s, 1, &r1) || !studio_splitter_rect(s, 2, &r2) ||
        !studio_splitter_rect(s, 3, &r3))
      return false;
    /* Sol ayırıcıyı minimumun altına sürükle -> STUDIO_LEFT_MIN_W. */
    const float sx = (r1.x + 1.0f) / d;
    const float sy = (r1.y + 80.0f) / d;
    return studio_test_drag((MtVec2){sx, sy}, (MtVec2){40.0f / d, sy},
                            SDL_BUTTON_LEFT);
  }
  case 2: {
    if (s->layout_overflow || !hits_ok_160(s) || s->ui_clipped_count != 0 ||
        !nearf(s->layout.hierarchy.width, (float)STUDIO_LEFT_MIN_W) ||
        s->layout.viewport.width < (float)STUDIO_VIEWPORT_MIN_W ||
        s->app.selected != 0 || !s->editing || s->edit_field != 1 ||
        !nearf(s->app.scene.nodes[0].transform.translation.x, orig_pos.x))
      return false;
    /* Sol ayırıcıyı maksimumun üstüne sürükle. */
    studio_layout_drag_bounds(s, 1, NULL, &max_lw);
    MtRect r1;
    if (!studio_splitter_rect(s, 1, &r1))
      return false;
    const float sx = (r1.x + 1.0f) / d;
    const float sy = (r1.y + 80.0f) / d;
    return studio_test_drag((MtVec2){sx, sy},
                            (MtVec2){((float)s->app.width - 20.0f) / d, sy},
                            SDL_BUTTON_LEFT);
  }
  case 3: {
    if (s->layout_overflow || !hits_ok_160(s) || s->ui_clipped_count != 0 ||
        !nearf(s->layout.hierarchy.width, max_lw) ||
        s->layout.viewport.width < (float)STUDIO_VIEWPORT_MIN_W ||
        s->app.selected != 0 || !s->editing || s->edit_field != 1)
      return false;
    /* Daraltılmış tuvalde altı kapsül aracı için çakışma kontrolü (D17.11: tek
     * yakınlaştırma göstergesi). */
    static const Action kCaps[4] = {GIZMO_MODE, CENTER, SHELL_GIZMO, GRID};
    if (!no_overlap_actions_160(s, kCaps, 4, 6))
      return false;
    /* Sağ ayırıcıyı maksimumun üstüne sürükle. */
    studio_layout_drag_bounds(s, 2, NULL, &max_rw);
    MtRect r2;
    if (!studio_splitter_rect(s, 2, &r2))
      return false;
    const float sx = (r2.x + 1.0f) / d;
    const float sy = (r2.y + 80.0f) / d;
    return studio_test_drag((MtVec2){sx, sy}, (MtVec2){20.0f / d, sy},
                            SDL_BUTTON_LEFT);
  }
  case 4: {
    if (s->layout_overflow || !hits_ok_160(s) || s->ui_clipped_count != 0 ||
        !nearf(s->layout.inspector.width, max_rw) ||
        s->layout.viewport.width < (float)STUDIO_VIEWPORT_MIN_W ||
        s->app.selected != 0 || !s->editing || s->edit_field != 1)
      return false;
    /* Sağ ayırıcıyı minimumun altına sürükle -> STUDIO_RIGHT_MIN_W. */
    MtRect r2;
    if (!studio_splitter_rect(s, 2, &r2))
      return false;
    const float sx = (r2.x + 1.0f) / d;
    const float sy = (r2.y + 80.0f) / d;
    return studio_test_drag((MtVec2){sx, sy},
                            (MtVec2){((float)s->app.width - 20.0f) / d, sy},
                            SDL_BUTTON_LEFT);
  }
  case 5: {
    if (s->layout_overflow || !hits_ok_160(s) || s->ui_clipped_count != 0 ||
        !nearf(s->layout.inspector.width, (float)STUDIO_RIGHT_MIN_W) ||
        s->app.selected != 0 || !s->editing || s->edit_field != 1)
      return false;
    /* Alt ayırıcıyı maksimumun üstüne sürükle. */
    studio_layout_drag_bounds(s, 3, NULL, &max_bh);
    MtRect r3;
    if (!studio_splitter_rect(s, 3, &r3))
      return false;
    const float sx = (r3.x + 80.0f) / d;
    const float sy = (r3.y + 1.0f) / d;
    return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx, 40.0f / d},
                            SDL_BUTTON_LEFT);
  }
  case 6: {
    const float bh = s->layout.statusbar.y -
                     (s->layout.viewport.y + s->layout.viewport.height);
    if (s->layout_overflow || !hits_ok_160(s) || s->ui_clipped_count != 0 ||
        !nearf(bh, max_bh) ||
        s->layout.viewport.height < (float)STUDIO_VIEWPORT_MIN_H ||
        s->app.selected != 0 || !s->editing || s->edit_field != 1)
      return false;
    /* Üç ayırıcı sürüklemesi history yığınını bozmamış olmalı (undo -> redo).
     */
    {
      bool applied = false;
      if (mt_editor_history_undo(s->app.history, &s->app.scene, &applied) !=
              MT_SUCCESS ||
          !applied ||
          !nearf(s->app.scene.nodes[0].transform.translation.x,
                 orig_pos.x - 1.5f))
        return false;
      applied = false;
      if (mt_editor_history_redo(s->app.history, &s->app.scene, &applied) !=
              MT_SUCCESS ||
          !applied ||
          !nearf(s->app.scene.nodes[0].transform.translation.x, orig_pos.x))
        return false;
    }
    /* Dar Outliner'da Tile bar (2 satır) kırpmasız ve çakışmasız çizilmeli. */
    s->panel_left_w = (float)STUDIO_LEFT_MIN_W;
    s->layout_custom = true;
    studio_apply_layout(s);
    return studio_test_click(s, TOOL, 1);
  }
  case 7: {
    static const Action kTileActs[2] = {TILE_LAYER, TILE_ERASE};
    if (s->app.tool != MT_ETOOL_TILE_PAINT || !hits_ok_160(s) ||
        s->ui_clipped_count != 0 || !no_overlap_actions_160(s, kTileActs, 2, 2))
      return false;
    if (!studio_test_click(s, TOOL, 0))
      return false;
    /* Alt ayırıcıyı minimumun altına sürükle -> STUDIO_BOTTOM_MIN_H. */
    MtRect r3;
    if (!studio_splitter_rect(s, 3, &r3))
      return false;
    const float sx = (r3.x + 80.0f) / d;
    const float sy = (r3.y + 1.0f) / d;
    return studio_test_drag((MtVec2){sx, sy},
                            (MtVec2){sx, ((float)s->app.height - 10.0f) / d},
                            SDL_BUTTON_LEFT);
  }
  case 8: {
    const float bh = s->layout.statusbar.y -
                     (s->layout.viewport.y + s->layout.viewport.height);
    static const Action kCatsAndTabs[2] = {FILTER, BOTTOM_TAB};
    if (s->layout_overflow || !hits_ok_160(s) || s->ui_clipped_count != 0 ||
        !nearf(bh, (float)STUDIO_BOTTOM_MIN_H) ||
        !no_overlap_actions_160(s, kCatsAndTabs, 2, 8))
      return false;
    /* Min yükseklikte Folders kaydırması çalışmalı. */
    return studio_test_click(s, FOLDER_SCROLL, 1);
  }
  case 9: {
    if (s->edit->folder_scroll < 1 || !hits_ok_160(s) ||
        s->ui_clipped_count != 0)
      return false;
    /* Kullanıcı assets/editor/type.png kartını viewport'a sürükle. */
    const int idx = find_media_160(s, "assets/editor/type.png");
    if (idx < 0)
      return false;
    const int ed_folder = find_folder_160(s, "assets/editor");
    if (ed_folder < 0)
      return false;
    SDL_strlcpy(s->asset_folder, "assets/editor", sizeof(s->asset_folder));
    s->filter = 0;
    s->offset = 0;
    if (!studio_draw(s))
      return false;
    MtVec2 card_pt = {0};
    if (!studio_test_hit(s, ASSET, idx, &card_pt))
      return false;
    const MtRect vp = s->layout.viewport;
    const MtVec2 drop_pt = {(vp.x + vp.width * 0.5f) / d,
                            (vp.y + vp.height * 0.5f) / d};
    return studio_test_drag(card_pt, drop_pt, SDL_BUTTON_LEFT);
  }
  case 10: {
    saw_drag_node =
        (s->app.scene.count == 2 && SDL_strcmp(s->app.scene.nodes[1].asset,
                                               "assets/editor/type.png") == 0);
    if (!saw_drag_node)
      return false;
    /* Console sekmesine geç ve console=1 kalıcılığını doğrula. */
    return studio_test_click(s, BOTTOM_TAB, 1);
  }
  case 11: {
    if (!s->show_log || !file_contains_160(cfg_path, "console=1"))
      return false;
    s->show_log = false;
    if (studio_layout_load(s, cfg_path) != 1 || !s->show_log)
      return false;
    /* Panel gizleme/takas: F9, F10, F11 (Console açıkken ilki Drawer'a geçer,
     * ikincisi alt paneli gizler), F12. */
    return send_key(SDLK_F9) && send_key(SDLK_F10) && send_key(SDLK_F11) &&
           send_key(SDLK_F11) && send_key(SDLK_F12);
  }
  case 12: {
    if (!s->hide_left || !s->hide_right || !s->hide_bottom || !s->swap_sides)
      return false;
    /* Küçültme/geri yükleme: panel_* tercihleri korunmalı. */
    s->hide_left = s->hide_right = s->hide_bottom = false;
    s->panel_left_w = 480.0f;
    s->panel_right_w = 420.0f;
    s->panel_bottom_h = 340.0f;
    saved_pref_lw = s->panel_left_w;
    studio_apply_layout(s);
    SDL_Event ev_min = {.window = {.type = SDL_EVENT_WINDOW_MINIMIZED}};
    SDL_Event ev_sz = {.window = {.type = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED,
                                  .data1 = 960,
                                  .data2 = 660}};
    SDL_Event ev_res = {.window = {.type = SDL_EVENT_WINDOW_RESTORED}};
    return SDL_PushEvent(&ev_min) && SDL_PushEvent(&ev_sz) &&
           SDL_PushEvent(&ev_res);
  }
  case 13: {
    if (!nearf(s->panel_left_w, saved_pref_lw) ||
        s->layout.viewport.width < (float)STUDIO_VIEWPORT_MIN_W ||
        s->layout.viewport.height < (float)STUDIO_VIEWPORT_MIN_H)
      return false;
    /* Corrupt / NaN / Inf / negatif / dizin testleri. */
    if (!test_corrupt_layouts_160(s, cfg_path))
      return false;
    /* F8 ile tek işlemde sıfırla. */
    return send_key(SDLK_F8);
  }
  case 14: {
    if (s->layout_custom || s->layout_overflow || s->hide_left ||
        s->hide_right || !s->hide_bottom || s->swap_sides || s->show_log ||
        !hits_ok_160(s) || s->ui_clipped_count != 0)
      return false;
    /* Saf dahili assets/editor klasörünü bırak -> medya ve Folders'dan
     * gizlenmeli. */
    char p1[2048], p2[2048], p3[2048], p4[2048];
    if (SDL_snprintf(p1, sizeof(p1), "%s/assets/editor/type.png", proj_dir) >=
            (int)sizeof(p1) ||
        SDL_snprintf(p2, sizeof(p2), "%s/assets/editor/custom_prop.png",
                     proj_dir) >= (int)sizeof(p2) ||
        SDL_snprintf(p3, sizeof(p3), "%s/assets/editor/sub/extra.wav",
                     proj_dir) >= (int)sizeof(p3) ||
        SDL_snprintf(p4, sizeof(p4), "%s/assets/editor/sub", proj_dir) >=
            (int)sizeof(p4))
      return false;
    (void)SDL_RemovePath(p1);
    (void)SDL_RemovePath(p2);
    (void)SDL_RemovePath(p3);
    (void)SDL_RemovePath(p4);
    studio_reload_assets(s);
    if (find_media_160(s, "assets/editor/icons.png") >= 0 ||
        find_folder_160(s, "assets/editor") >= 0 ||
        find_media_160(s, "assets/icons/icons.png") < 0 ||
        find_media_160(s, "assets/type/type.png") < 0)
      return false;
    printf("PANELS_160_OK compact=%d size=%ux%u min_max=1 focus_hist=1 "
           "console_save=1 corrupt=1 restore=1 folders_scroll=1 "
           "editor_filter=1 drag_ok=%d shot=%d clipped=%d overlap=0\n",
           compact ? 1 : 0, s->app.width, s->app.height, saw_drag_node ? 1 : 0,
           shot_saved ? 1 : 0, s->ui_clipped_count);
    fflush(stdout);
    return true;
  }
  default:
    return false;
  }
}

bool studio_check_layout(Studio *s, int step, const char *cfg_path, int mode) {
  static float init_lw = 0.0f, init_rw = 0.0f, init_bh = 0.0f;
  static MtVec2 orig_pos = {0};
  const float d = SDL_GetWindowPixelDensity(s->window);
  SDL_strlcpy(s->edit->layout_cfg_path, cfg_path,
              sizeof(s->edit->layout_cfg_path));
  if (mode == 1) {
    if (step == 0) {
      if (s->app.scene.count < 3)
        return false;
      s->app.selected = 2;
      s->edit_field = 1;
      orig_pos = s->app.scene.nodes[2].transform.translation;
      init_lw = s->layout.hierarchy.width;
      init_rw = s->layout.inspector.width;
      init_bh = s->layout.statusbar.y -
                (s->layout.viewport.y + s->layout.viewport.height);
      const float sx = s->layout.viewport.x / d;
      const float sy = (s->layout.viewport.y + 80.0f) / d;
      return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx + 40.0f / d, sy},
                              SDL_BUTTON_LEFT);
    }
    if (step == 1) {
      if (!s->layout_custom || s->layout_overflow ||
          !nearf(s->layout.hierarchy.width, init_lw + 40.0f) ||
          s->app.selected != 2 || s->edit_field != 1 ||
          !nearf(s->app.scene.nodes[2].transform.translation.x, orig_pos.x))
        return false;
      const float sx = s->layout.inspector.x / d;
      const float sy = (s->layout.inspector.y + 80.0f) / d;
      return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx - 30.0f / d, sy},
                              SDL_BUTTON_LEFT);
    }
    if (step == 2) {
      if (s->layout_overflow ||
          !nearf(s->layout.inspector.width, init_rw + 30.0f) ||
          s->app.selected != 2 || s->edit_field != 1 ||
          !nearf(s->app.scene.nodes[2].transform.translation.x, orig_pos.x))
        return false;
      const float sx = (s->layout.viewport.x + 80.0f) / d;
      const float sy = (s->layout.viewport.y + s->layout.viewport.height) / d;
      return studio_test_drag((MtVec2){sx, sy}, (MtVec2){sx, sy - 30.0f / d},
                              SDL_BUTTON_LEFT);
    }
    if (step == 3) {
      const float bh = s->layout.statusbar.y -
                       (s->layout.viewport.y + s->layout.viewport.height);
      MtVec2 pt;
      if (s->layout_overflow || !nearf(bh, init_bh + 30.0f) ||
          s->app.selected != 2 || s->edit_field != 1 ||
          !nearf(s->app.scene.nodes[2].transform.translation.x, orig_pos.x) ||
          !studio_test_world_point(s, orig_pos, &pt) ||
          !SDL_GetPathInfo(cfg_path, NULL))
        return false;
      printf("layout_save_ok lw=%.0f rw=%.0f bh=%.0f vw=%.0f vh=%.0f sel=%zu "
             "focus=%d\n",
             (double)s->layout.hierarchy.width,
             (double)s->layout.inspector.width, (double)bh,
             (double)s->layout.viewport.width,
             (double)s->layout.viewport.height, s->app.selected, s->edit_field);
      fflush(stdout);
      return true;
    }
    return false;
  }

  if (mode == 2) {
    static float pre_vw = 0.0f, pre_vh = 0.0f;
    if (step == 0) {
      if (studio_layout_load(s, cfg_path) != 1)
        return false;
      if (s->layout.viewport.width < 240.0f ||
          s->layout.viewport.height < 160.0f)
        return false;
      pre_vw = s->layout.viewport.width;
      pre_vh = s->layout.viewport.height;
      /* F9/F10/F11 gizleme + F12 kenar takası -> dosyada saklanmalı. */
      return send_key(SDLK_F9) && send_key(SDLK_F10) && send_key(SDLK_F11) &&
             send_key(SDLK_F12);
    }
    if (step == 1) {
      if (!s->hide_left || !s->hide_right || !s->hide_bottom ||
          !s->swap_sides || s->layout.viewport.width <= pre_vw + 200.0f ||
          s->layout.viewport.height <= pre_vh + 100.0f)
        return false;
      s->hide_left = s->hide_right = s->hide_bottom = s->swap_sides = false;
      if (studio_layout_load(s, cfg_path) != 1 || !s->hide_left ||
          !s->hide_right || !s->hide_bottom || !s->swap_sides)
        return false;
      /* Takaslı düzende paneller açıkken hierarchy sağda, inspector solda. */
      s->hide_left = s->hide_right = false;
      studio_apply_layout(s);
      if (s->layout.hierarchy.x <= s->layout.inspector.x)
        return false;
      /* Küçük ekranda pencere dışına taşan düzeni dene */
      s->panel_left_w = 500.0f;
      s->panel_right_w = 500.0f;
      s->panel_bottom_h = 460.0f;
      studio_apply_layout(s);
      if (!s->layout_overflow || s->layout.viewport.width < 240.0f)
        return false;
      return send_key(SDLK_F8);
    }
    if (step == 2) {
      if (s->layout_custom || s->layout_overflow || s->hide_left ||
          s->hide_right || !s->hide_bottom || s->swap_sides ||
          s->layout.hierarchy.x >= s->layout.inspector.x)
        return false;
      printf("layout_reload_reset_ok vw=%.0f vh=%.0f\n",
             (double)s->layout.viewport.width,
             (double)s->layout.viewport.height);
      fflush(stdout);
    }
    return true;
  }

  if (mode == 3) {
    if (step == 0) {
      if (studio_layout_load(s, cfg_path) != -1 || !s->layout_overflow)
        return false;
      return send_key(SDLK_F8);
    }
    if (step == 2) {
      if (s->layout_custom || s->layout_overflow)
        return false;
      printf("layout_corrupt_reset_ok vw=%.0f vh=%.0f\n",
             (double)s->layout.viewport.width,
             (double)s->layout.viewport.height);
      fflush(stdout);
    }
    return true;
  }

  return false;
}
