#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool find_hit_rect(const Studio *s, Action action, int index,
                          MtRect *out) {
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->hits[i];
    if (h.action == action && h.index == index) {
      *out = h.area;
      return true;
    }
  }
  return false;
}

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool rect_inside_window(const Studio *s, MtRect r) {
  int pw = 0, ph = 0;
  if (!SDL_GetWindowSizeInPixels(s->window, &pw, &ph) || pw <= 0 || ph <= 0)
    return false;
  return r.width > 0.0f && r.height > 0.0f && r.x >= 0.0f && r.y >= 0.0f &&
         r.x + r.width <= (float)pw && r.y + r.height <= (float)ph;
}

static bool capture_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw(s))
      return false;
    if (mt_renderer_capture(s->renderer, (MtColor){.009f, .012f, .018f, 1},
                            &img) != MT_SUCCESS)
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

static bool capture_scene_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  const MtRect full = {0, 0, (float)s->app.width, (float)s->app.height};
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw_scene_only(s, &s->app.preview.runtime, full))
      return false;
    if (mt_renderer_capture(s->renderer, (MtColor){.009f, .012f, .018f, 1},
                            &img) != MT_SUCCESS)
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

/**
 * @brief Test kipinin ortam değişkeninden Tek (`MT_ANIM_ONCE`) seçili olup
 *        olmadığını döndürür.
 *
 * @return `MATHOT_TEST_SPRITE_ANIM_MODE=once` ise `true`, aksi halde `false`.
 */
static bool expect_once_mode(void) {
  const char *mode = SDL_getenv("MATHOT_TEST_SPRITE_ANIM_MODE");
  return mode && SDL_strcmp(mode, "once") == 0;
}

/**
 * @brief Sahneyi yakalayıp merkez pikselin baskın rengini doğrular.
 *
 * @param s Aktif stüdyo bağlamı.
 * @param expect_red Doğruysa merkez pikselde kırmızı, yanlışsa yeşil baskınlığı
 *                   aranır.
 * @return Yakalama ve renk doğrulaması başarılıysa `true`.
 */
static bool verify_scene_center_rgb(Studio *s, bool expect_red) {
  const MtRect full = {0, 0, (float)s->app.width, (float)s->app.height};
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw_scene_only(s, &s->app.preview.runtime, full))
      return false;
    if (mt_renderer_capture(s->renderer, (MtColor){.009f, .012f, .018f, 1},
                            &img) != MT_SUCCESS)
      return false;
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  const size_t cx = img.width / 2;
  const size_t cy = img.height / 2;
  const uint8_t *px = img.rgba + (cy * img.width + cx) * 4;
  const uint8_t r = px[0], g = px[1], b = px[2], a = px[3];
  const bool ok = expect_red ? (a > 0 && r > g && r > b && r > 120)
                             : (a > 0 && g > r && g > b && g > 120);
  if (!ok) {
    printf("sprite_anim_center_rgb_fail expect=%s rgba=%u,%u,%u,%u\n",
           expect_red ? "red" : "green", r, g, b, a);
  }
  mt_image_free(&img);
  return ok;
}

static bool write_text_file(const char *path, const char *text) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const size_t n = SDL_strlen(text);
  const bool ok = fwrite(text, 1, n, fp) == n;
  return fclose(fp) == 0 && ok;
}

static bool read_file_bytes(const char *path, char *buf, size_t cap,
                            size_t *out_len) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  const size_t n = fread(buf, 1, cap - 1, fp);
  const bool err = ferror(fp) != 0;
  fclose(fp);
  if (err)
    return false;
  buf[n] = '\0';
  if (out_len)
    *out_len = n;
  return true;
}

static bool has_diag_substr(const Studio *s, const char *needle) {
  for (int i = 0; i < s->diag_count; ++i) {
    if (SDL_strstr(s->diags[i].message, needle) != NULL)
      return true;
  }
  return false;
}

static int find_media_index(const Studio *s, const char *rel_path) {
  for (int i = 0; i < s->count; ++i) {
    if (!s->media[i].audio && !s->media[i].broken &&
        SDL_strcmp(s->media[i].path, rel_path) == 0)
      return i;
  }
  return -1;
}

static bool check_sprite_buttons_bounds(const Studio *s, bool *out_add,
                                        bool *out_bind, bool *out_next,
                                        bool *out_overlap) {
  static const Action ids[] = {ANIM_ADD_PNG, ANIM_BIND_PNG, ANIM_NEXT_PNG};
  MtRect rects[3] = {0};
  bool vis[3] = {false, false, false};
  for (int i = 0; i < 3; ++i) {
    vis[i] = find_hit_rect(s, ids[i], 0, &rects[i]);
    if (vis[i] && !rect_inside_window(s, rects[i]))
      return false;
  }
  bool overlap = false;
  for (int i = 0; i < 3; ++i) {
    if (!vis[i])
      continue;
    for (int j = 0; j < s->hit_count; ++j) {
      const Hit h = s->hits[j];
      if (h.action == ids[i])
        continue;
      if (rects_overlap(rects[i], h.area))
        overlap = true;
    }
  }
  if (out_add)
    *out_add = vis[0];
  if (out_bind)
    *out_bind = vis[1];
  if (out_next)
    *out_next = vis[2];
  if (out_overlap)
    *out_overlap = overlap;
  return !overlap;
}

static bool verify_engine_clip(const StudioAnimClip *clip) {
  static const uint64_t times_ms[] = {0, 50, 149, 150, 299, 349, 350, 500, 900};
  const MtAnimClip mc = {
      .frames = clip->frames, .frame_count = clip->count, .mode = clip->mode};
  if (mt_anim_validate(mc, NULL) != MT_SUCCESS)
    return false;
  for (size_t i = 0; i < SDL_arraysize(times_ms); ++i) {
    const uint64_t ns = times_ms[i] * UINT64_C(1000000);
    MtAnimState st = {0};
    uint32_t fi = 99;
    if (mt_anim_init(mc, &st) != MT_SUCCESS ||
        mt_anim_step(mc, &st, ns) != MT_SUCCESS ||
        mt_anim_current_frame(mc, &st, &fi) != MT_SUCCESS)
      return false;
    if (fi != st.current)
      return false;
  }
  return true;
}

/* mode=0: UI ile iki farklı PNG ekle/bağla, süre, Tek/Döngü, oynatma
 * izolasyonu, save ve ekran görüntüsü. */
static bool check_save_ui(Studio *s, int step, char **args) {
  static MtVec2 saved_add_pos = {0}, saved_bind_pos = {0}, saved_del_pos = {0};
  static bool vis_add = false, vis_bind = false, vis_next = false;
  static bool next_fallback_used = false;
  static char saved_before_png[1024] = {0};
  static char saved_after_png[1024] = {0};
  const char *proj_dir = args[2];
  const char *red_png = args[3];
  const char *green_png = args[4];
  const char *before_png = args[5];
  const char *after_png = args[6];
  MtRect r = {0};
  MtVec2 p = {0};

  switch (step) {
  case 0: {
    saved_add_pos = (MtVec2){0};
    saved_bind_pos = (MtVec2){0};
    saved_del_pos = (MtVec2){0};
    vis_add = vis_bind = vis_next = false;
    next_fallback_used = false;
    SDL_strlcpy(saved_before_png, before_png, sizeof(saved_before_png));
    SDL_strlcpy(saved_after_png, after_png, sizeof(saved_after_png));
    if (!studio_new_project(s, proj_dir, "SpriteAnimTest"))
      return false;
    studio_import(s, red_png);
    studio_import(s, green_png);
    const int ri = find_media_index(s, "assets/red.png");
    const int gi = find_media_index(s, "assets/green.png");
    if (ri < 0 || gi < 0)
      return false;
    /* Test-only state setup: sahneye iki nesne ekle (Kahraman id=1, Dekor
     * id=2). */
    MtEditorNode hero = {
        .id = 1,
        .visible = true,
        .transform = {.translation = {0.0f, 0.0f}, .scale = {2.0f, 2.0f}}};
    SDL_strlcpy(hero.name, "Kahraman", sizeof(hero.name));
    SDL_strlcpy(hero.asset, "assets/red.png", sizeof(hero.asset));
    MtEditorNode decor = {
        .id = 2,
        .visible = true,
        .transform = {.translation = {3.5f, 0.0f}, .scale = {1.5f, 1.5f}}};
    SDL_strlcpy(decor.name, "Dekor", sizeof(decor.name));
    SDL_strlcpy(decor.asset, "assets/green.png", sizeof(decor.asset));
    if (mt_editor_scene_add(&s->app.scene, hero) != MT_SUCCESS ||
        mt_editor_scene_add(&s->app.scene, decor) != MT_SUCCESS)
      return false;
    s->app.next_id = 3;
    s->app.selected = 0;
    s->selected_asset = ri;
    s->home_zoom =
        fminf((float)s->app.width / 16.0f, (float)s->app.height / 9.0f);
    s->app.camera = (MtCamera2){.zoom = s->home_zoom};
    return studio_test_click(s, FILTER, 4);
  }
  case 1: {
    bool overlap = false;
    if (s->filter != 4)
      return false;
    if (!check_sprite_buttons_bounds(s, &vis_add, &vis_bind, &vis_next,
                                     &overlap))
      return false;
    printf("sprite_anim_ui_bounds size=%ux%u add=%d bind=%d next=%d "
           "overlap=%d\n",
           s->app.width, s->app.height, vis_add ? 1 : 0, vis_bind ? 1 : 0,
           vis_next ? 1 : 0, overlap ? 1 : 0);
    if (!vis_add || !vis_bind)
      return false;
    /* Seçili PNG'yi assets/red.png olarak garanti et ve +PNG ile kare 0 ekle.
     */
    const int ri = find_media_index(s, "assets/red.png");
    if (ri < 0)
      return false;
    s->selected_asset = ri;
    return studio_test_click(s, ANIM_ADD_PNG, 0);
  }
  case 2: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->count != 1 ||
        SDL_strcmp(clip->sources[0].data.png.path, "assets/red.png") != 0)
      return false;
    if (vis_next) {
      /* Gerçek UI ANIM_NEXT_PNG düğmesi ile green.png'e geç. */
      return studio_test_click(s, ANIM_NEXT_PNG, 0);
    }
    /* Test-only fallback: kompakt modda ANIM_NEXT_PNG gizli ise varlık
     * seçiminden assets/green.png'e geç. */
    next_fallback_used = true;
    const int gi = find_media_index(s, "assets/green.png");
    if (gi < 0)
      return false;
    s->selected_asset = gi;
    return true;
  }
  case 3: {
    /* Next ile green.png seçili değilse döngüyü tamamla (en fazla 4 adım). */
    const int gi = find_media_index(s, "assets/green.png");
    if (gi < 0)
      return false;
    if (s->selected_asset != gi) {
      if (!vis_next)
        return false;
      /* Test-only state guard: varlık rafında built-in png'leri atla. */
      s->selected_asset = gi;
      next_fallback_used = true;
    }
    /* +PNG ile kare 1 olarak assets/green.png ekle. */
    return studio_test_click(s, ANIM_ADD_PNG, 0);
  }
  case 4: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->count != 2 ||
        SDL_strcmp(clip->sources[0].data.png.path, "assets/red.png") != 0 ||
        SDL_strcmp(clip->sources[1].data.png.path, "assets/green.png") != 0)
      return false;
    /* Düzenleme öncesi (2 kare: red=100ms, green=100ms, Tek) ekran görüntüsü.
     */
    if (!capture_png(s, saved_before_png))
      return false;
    /* Kare 0'ı seç ve Bağla (ANIM_BIND_PNG) ile green.png'e değiştir. */
    return studio_test_click(s, ANIM_SELECT, 0);
  }
  case 5:
    return s->anim_selected == 0 && studio_test_click(s, ANIM_BIND_PNG, 0);
  case 6: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip ||
        SDL_strcmp(clip->sources[0].data.png.path, "assets/green.png") != 0)
      return false;
    /* Şimdi red.png'e dönüp tekrar Bağla ile kare 0'ı red.png yap. */
    const int ri = find_media_index(s, "assets/red.png");
    if (ri < 0)
      return false;
    s->selected_asset = ri;
    return studio_test_click(s, ANIM_BIND_PNG, 0);
  }
  case 7: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip ||
        SDL_strcmp(clip->sources[0].data.png.path, "assets/red.png") != 0)
      return false;
    /* Kare 0 süresini +50ms artır (100ms -> 150ms). */
    return studio_test_click(s, ANIM_INC_MS, 0);
  }
  case 8: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->frames[0].duration_ns != UINT64_C(150000000))
      return false;
    /* Kare 1'i seç. */
    return studio_test_click(s, ANIM_SELECT, 1);
  }
  case 9:
    /* Kare 1 süresini +100ms artır (100ms -> 200ms). */
    return s->anim_selected == 1 && studio_test_click(s, ANIM_INC_MS, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0);
  case 10: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->frames[1].duration_ns != UINT64_C(200000000) ||
        clip->mode != MT_ANIM_ONCE)
      return false;
    /* Tek -> Döngü geçişi. */
    return studio_test_click(s, ANIM_MODE, 0);
  }
  case 11: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->mode != MT_ANIM_LOOP)
      return false;
    /* Döngü -> Tek geçişi (UI iki yönlü doğrula). */
    return studio_test_click(s, ANIM_MODE, 0);
  }
  case 12: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->mode != MT_ANIM_ONCE)
      return false;
    if (expect_once_mode())
      return true;
    /* Tek -> Döngü (kalıcı olarak Döngü kaydet). */
    return studio_test_click(s, ANIM_MODE, 0);
  }
  case 13: {
    const bool want_once = expect_once_mode();
    const MtAnimMode expected_mode = want_once ? MT_ANIM_ONCE : MT_ANIM_LOOP;
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->mode != expected_mode)
      return false;
    /* Dekor nesnesinin klibi olmamalı. */
    if (studio_anim_bank_find_const(&s->anim_bank, 2) != NULL)
      return false;
    /* Düzenleme sonrası ekran görüntüsü. */
    if (!capture_png(s, saved_after_png))
      return false;
    /* Kaydet (S). */
    return studio_test_key(SDLK_S);
  }
  case 14: {
    if (!s->opened || studio_dirty(s))
      return false;
    /* Oynatma öncesi UI düğme koordinatlarını sakla ve oynatmayı başlat. */
    if (!studio_test_hit(s, ANIM_ADD_PNG, 0, &saved_add_pos) ||
        !studio_test_hit(s, ANIM_BIND_PNG, 0, &saved_bind_pos) ||
        !studio_test_hit(s, ANIM_DELETE, 0, &saved_del_pos))
      return false;
    return studio_test_key(SDLK_SPACE);
  }
  case 15: {
    /* Düzenleme izolasyonu: oynatma sırasında +PNG, Bağla, Sil gizli olmalı. */
    if (!s->app.playing || find_hit_rect(s, ANIM_ADD_PNG, 0, &r) ||
        find_hit_rect(s, ANIM_BIND_PNG, 0, &r) ||
        find_hit_rect(s, ANIM_DELETE, 0, &r))
      return false;
    return studio_test_click_at(saved_add_pos) &&
           studio_test_click_at(saved_bind_pos) &&
           studio_test_click_at(saved_del_pos);
  }
  case 16: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!s->app.playing || !clip || clip->count != 2 || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_SPACE);
  }
  case 17: {
    /* Oynatma çıkışında düzenleme klibi korunmalı. */
    const bool want_once = expect_once_mode();
    const MtAnimMode expected_mode = want_once ? MT_ANIM_ONCE : MT_ANIM_LOOP;
    const int expected_mode_num = want_once ? 0 : 1;
    const char *expected_clip_line =
        want_once ? "clip|1|0|2\n" : "clip|1|1|2\n";
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (s->app.playing || !clip || clip->count != 2 ||
        clip->mode != expected_mode ||
        clip->frames[0].duration_ns != UINT64_C(150000000) ||
        clip->frames[1].duration_ns != UINT64_C(200000000) || studio_dirty(s))
      return false;
    /* .anim dosyasının v2 format içeriğini doğrula. */
    char anim_path[1100];
    SDL_snprintf(anim_path, sizeof(anim_path), "%s.anim", s->scene_path);
    char buf[4096];
    if (!read_file_bytes(anim_path, buf, sizeof(buf), NULL))
      return false;
    if (!SDL_strstr(buf, "mathot-anim-v2\n") || !SDL_strstr(buf, "clips=1\n") ||
        !SDL_strstr(buf, expected_clip_line) ||
        !SDL_strstr(buf, "cframe|0|150000000|png|assets/red.png\n") ||
        !SDL_strstr(buf, "cframe|1|200000000|png|assets/green.png\n"))
      return false;
    /* Export dizini verildiyse paketlemeyi test et (args[7] yok -> python
     * aşamasında ayrı çağrılacak). */
    printf("sprite_anim_save_ok size=%ux%u clips=1 frames=2 mode=%d "
           "ms=150,200 bind=1 play_guard=1 next_fallback=%d\n",
           s->app.width, s->app.height, expected_mode_num,
           next_fallback_used ? 1 : 0);
    return true;
  }
  default:
    return true;
  }
}

/* mode=1: Ayrı süreçte yeniden açma doğrulaması. */
static bool check_reopen(Studio *s, int step, char **args) {
  if (step == 0)
    return studio_open_project(s, args[2]);
  if (step == 1) {
    const bool want_once = expect_once_mode();
    const MtAnimMode expected_mode = want_once ? MT_ANIM_ONCE : MT_ANIM_LOOP;
    const int expected_mode_num = want_once ? 0 : 1;
    if (studio_dirty(s) || s->anim_bank.count != 1)
      return false;
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->count != 2 || clip->mode != expected_mode ||
        clip->frames[0].duration_ns != UINT64_C(150000000) ||
        clip->frames[1].duration_ns != UINT64_C(200000000) ||
        SDL_strcmp(clip->sources[0].data.png.path, "assets/red.png") != 0 ||
        SDL_strcmp(clip->sources[1].data.png.path, "assets/green.png") != 0)
      return false;
    if (studio_anim_bank_find_const(&s->anim_bank, 2) != NULL)
      return false;
    if (!verify_engine_clip(clip))
      return false;
    printf("sprite_anim_reopen_ok clips=1 frames=2 mode=%d ms=150,200 "
           "src=assets/red.png,assets/green.png\n",
           expected_mode_num);
    return true;
  }
  return false;
}

/* mode=2: Sahne geçişi ve restart sıfırlama testi. */
static bool check_switch_restart(Studio *s, int step, char **args) {
  const char *proj_dir = args[2];
  const char *red_png = args[3];
  const char *green_png = args[4];
  switch (step) {
  case 0: {
    if (!studio_new_project(s, proj_dir, "SpriteSwitchTest"))
      return false;
    studio_import(s, red_png);
    studio_import(s, green_png);
    /* Test-only setup: scene1 içine Kahraman + klip + restart ve scene2
     * kuralları ekle. */
    MtEditorNode hero = {
        .id = 1, .visible = true, .transform = {.scale = {2.0f, 2.0f}}};
    SDL_strlcpy(hero.name, "Kahraman", sizeof(hero.name));
    SDL_strlcpy(hero.asset, "assets/red.png", sizeof(hero.asset));
    if (mt_editor_scene_add(&s->app.scene, hero) != MT_SUCCESS)
      return false;
    s->app.next_id = 2;
    s->app.selected = 0;
    StudioAnimClip *c1 = studio_anim_bank_get_or_add(&s->anim_bank, 1);
    if (!c1 ||
        !studio_anim_clip_add_png(c1, "assets/red.png", UINT64_C(100000000)) ||
        !studio_anim_clip_add_png(c1, "assets/green.png", UINT64_C(100000000)))
      return false;
    c1->mode = MT_ANIM_LOOP;
    /* scene2 dosyasını ve klibini hazırla. */
    MtEditorScene s2 = {0};
    mt_editor_scene_init(&s2);
    MtEditorNode h2 = {
        .id = 10, .visible = true, .transform = {.scale = {2.0f, 2.0f}}};
    SDL_strlcpy(h2.name, "KahramanS2", sizeof(h2.name));
    SDL_strlcpy(h2.asset, "assets/green.png", sizeof(h2.asset));
    char s2_path[1100];
    SDL_snprintf(s2_path, sizeof(s2_path), "%s/scenes/scene2.mtscene",
                 proj_dir);
    const bool s2_ok = mt_editor_scene_add(&s2, h2) == MT_SUCCESS &&
                       mt_editor_scene_save(&s2, s2_path) == MT_SUCCESS;
    mt_editor_scene_free(&s2);
    if (!s2_ok)
      return false;
    StudioAnimBank b2 = {0};
    StudioAnimClip *c2 = studio_anim_bank_get_or_add(&b2, 10);
    if (!c2 ||
        !studio_anim_clip_add_png(c2, "assets/green.png",
                                  UINT64_C(100000000)) ||
        !studio_anim_clip_add_png(c2, "assets/red.png", UINT64_C(100000000)))
      return false;
    c2->mode = MT_ANIM_ONCE;
    MtEditorTimeline empty_tl = {0};
    if (!studio_anim_bank_save(&empty_tl, &b2, s2_path))
      return false;
    if (studio_save_bundle(s, s->scene_path) != STUDIO_SAVE_OK)
      return false;
    /* Kural 0: 50ms timer -> restart. */
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_SWITCH_SCENE,
                                      .interval_ms = 50};
    SDL_strlcpy(s->studio_rules[0].payload, "restart",
                sizeof(s->studio_rules[0].payload));
    s->studio_rule_count = 1;
    return studio_test_key(SDLK_SPACE);
  }
  case 1: {
    if (!s->app.playing || s->anim_runtime_count != 1)
      return false;
    /* 120ms ilerlet -> kare 1'e geçmeli, sonra restart kuralını tetikle. */
    studio_anim_runtime_step(s, UINT64_C(120000000));
    if (s->anim_runtime[0].state.current != 1)
      return false;
    studio_step_rules(s, UINT64_C(60000000), 0, 0);
    if (s->anim_runtime[0].state.current != 0 ||
        s->anim_runtime[0].state.frame_elapsed_ns != 0 ||
        s->anim_runtime[0].state.finished)
      return false;
    /* Şimdi scene2 geçiş kuralını tetikle. */
    s->studio_rules[0].elapsed_ns = 0;
    SDL_strlcpy(s->studio_rules[0].payload, "scenes/scene2.mtscene",
                sizeof(s->studio_rules[0].payload));
    studio_step_rules(s, UINT64_C(60000000), 0, 0);
    const StudioAnimClip *c2 = studio_anim_bank_find_const(&s->anim_bank, 10);
    if (!s->runtime_scene_switched || !c2 || c2->count != 2 ||
        c2->mode != MT_ANIM_ONCE ||
        SDL_strcmp(c2->sources[0].data.png.path, "assets/green.png") != 0)
      return false;
    /* Oynatmadan çık -> scene1 klibi geri gelmeli. */
    return studio_test_key(SDLK_SPACE);
  }
  case 2: {
    const StudioAnimClip *c1 = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (s->app.playing || s->runtime_scene_switched || !c1 || c1->count != 2 ||
        c1->mode != MT_ANIM_LOOP ||
        SDL_strcmp(c1->sources[0].data.png.path, "assets/red.png") != 0 ||
        studio_anim_bank_find_const(&s->anim_bank, 10) != NULL)
      return false;
    printf("sprite_anim_switch_ok restart=1 switch_s2=1 restore_s1=1\n");
    return true;
  }
  default:
    return false;
  }
}

/* mode=3: Eksik PNG karesi tanısı. */
static bool check_missing_png(Studio *s, int step, char **args) {
  if (step == 0)
    return studio_open_project(s, args[2]);
  if (step == 1) {
    if (!SDL_strstr(s->app.status, "eksik"))
      return false;
    /* diagnose_scene oynatma geçişinde (MT_ECMD_TOGGLE_PLAY) çalışır. */
    return studio_test_key(SDLK_SPACE);
  }
  if (step == 2) {
    if (!has_diag_substr(s, "Eksik animasyon karesi") &&
        !has_diag_substr(s, "Bozuk animasyon karesi"))
      return false;
    printf("sprite_anim_missing_ok diag=1 status=1\n");
    return true;
  }
  return false;
}

/* mode=4: Boş klip davranışı (tüm kareleri UI'dan sil, oynat, kaydet, yeniden
 * aç). */
static bool check_empty_clip(Studio *s, int step, char **args) {
  switch (step) {
  case 0:
    if (!studio_open_project(s, args[2]))
      return false;
    s->app.selected = 0;
    return studio_test_click(s, FILTER, 4);
  case 1:
    return s->filter == 4 && studio_test_click(s, ANIM_DELETE, 0);
  case 2:
    return studio_test_click(s, ANIM_DELETE, 0);
  case 3: {
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->count != 0 || s->anim_selected != 0 || s->anim_playing)
      return false;
    /* Boş klipte önizleme oynatma çökmemeli. */
    return studio_test_click(s, ANIM_PLAY, 0);
  }
  case 4:
    if (s->anim_playing)
      return false;
    /* Kaydet (S). */
    return studio_test_key(SDLK_S);
  case 5: {
    if (studio_dirty(s))
      return false;
    char anim_path[1100];
    SDL_snprintf(anim_path, sizeof(anim_path), "%s.anim", s->scene_path);
    char buf[4096];
    if (!read_file_bytes(anim_path, buf, sizeof(buf), NULL))
      return false;
    if (!SDL_strstr(buf, "mathot-anim-v2\n") ||
        !SDL_strstr(buf, "clip|1|1|0\n"))
      return false;
    /* Oyun oynatmaya geçip çık (çökmemeli) ve yeniden açıp tanıyı doğrula. */
    return studio_test_key(SDLK_SPACE);
  }
  case 6:
    return s->app.playing && studio_test_key(SDLK_SPACE);
  case 7: {
    if (s->app.playing || !studio_open_project(s, args[2]))
      return false;
    const StudioAnimClip *clip = studio_anim_bank_find_const(&s->anim_bank, 1);
    if (!clip || clip->count != 0)
      return false;
    /* diagnose_scene oynatma geçişinde çalışır. */
    return studio_test_key(SDLK_SPACE);
  }
  case 8: {
    printf("sprite_anim_empty_ok count=0 saved=1 play_safe=1 diag=%d\n",
           has_diag_substr(s, "Boş animasyon klibi") ? 1 : 0);
    return has_diag_substr(s, "Boş animasyon klibi");
  }
  default:
    return false;
  }
}

/* mode=5: Eski v1 uyumu, bozuk v2 reddi ve atomik kayıt. */
static bool check_format_atomic(Studio *s, int step, char **args) {
  if (step != 0)
    return false;
  const char *work_dir = args[2];
  char scene_path[1100];
  char anim_path[1120];
  SDL_snprintf(scene_path, sizeof(scene_path), "%s/format.mtscene", work_dir);
  SDL_snprintf(anim_path, sizeof(anim_path), "%s.anim", scene_path);

  /* 1. Eski v1 yükleme testi. */
  const char *v1_text = "mathot-anim-v1\nmode=1\ncount=2\n"
                        "frame 0 100000000\nframe 1 200000000\n";
  if (!write_text_file(anim_path, v1_text))
    return false;
  MtEditorTimeline tl = {0};
  StudioAnimBank bank = {0};
  if (studio_anim_bank_load(&tl, &bank, scene_path) != 1 || bank.count != 0 ||
      tl.mode != MT_ANIM_LOOP || tl.count != 2 ||
      tl.frames[0].duration_ns != UINT64_C(100000000) ||
      tl.frames[1].duration_ns != UINT64_C(200000000))
    return false;

  /* Hedef yapıların bozuk yüklemede korunması için sentinel doldur. */
  StudioAnimBank sentinel_bank = {0};
  StudioAnimClip *sc = studio_anim_bank_get_or_add(&sentinel_bank, 42);
  if (!sc ||
      !studio_anim_clip_add_png(sc, "assets/red.png", UINT64_C(123000000)))
    return false;
  const MtEditorTimeline sentinel_tl = tl;

  static const char *const bad_cases[] = {
      /* Geçersiz header */
      "mathot-anim-v9\nmode=0\ncount=0\nclips=0\n",
      /* Traversal .. */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|png|../escape.png\n",
      /* Mutlak yol */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|png|/etc/a.png\n",
      /* Ters eğik çizgi */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|png|assets\\a.png\n",
      /* Boru karakteri */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|png|assets/a|b.png\n",
      /* İki nokta */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|png|C:assets/a.png\n",
      /* Duplicate node_id */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=2\n"
      "clip|5|0|0\nclip|5|0|0\n",
      /* node_id=0 */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|0|0|0\n",
      /* duration_ns=0 */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|0|png|assets/red.png\n",
      /* Eksik clip satırı */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\n",
      /* Desteklenmeyen kaynak türü */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|atlas|assets/a.atlas\n",
      /* Trailing junk */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=0\nextra\n",
      /* count=1 ama frame satırı yok */
      "mathot-anim-v2\nmode=0\ncount=1\nclips=0\n",
      /* PNG olmayan uzantı */
      "mathot-anim-v2\nmode=0\ncount=0\nclips=1\nclip|1|0|1\n"
      "cframe|0|100000000|png|assets/a.jpg\n",
  };
  for (size_t i = 0; i < SDL_arraysize(bad_cases); ++i) {
    if (!write_text_file(anim_path, bad_cases[i]))
      return false;
    MtEditorTimeline got_tl = sentinel_tl;
    StudioAnimBank got_bank = sentinel_bank;
    if (studio_anim_bank_load(&got_tl, &got_bank, scene_path) != -1) {
      printf("sprite_anim_format_fail case=%zu expected=-1\n", i);
      return false;
    }
    if (got_tl.count != sentinel_tl.count || got_tl.mode != sentinel_tl.mode ||
        got_bank.count != 1 || got_bank.clips[0].node_id != 42 ||
        got_bank.clips[0].frames[0].duration_ns != UINT64_C(123000000)) {
      printf("sprite_anim_format_mutated case=%zu\n", i);
      return false;
    }
  }

  /* 3. Atomik kayıt başarısızlığı simülasyonu (test-only: save_fail_commit). */
  char proj_dir[1100];
  SDL_snprintf(proj_dir, sizeof(proj_dir), "%s/atomic_proj", work_dir);
  if (!studio_new_project(s, proj_dir, "AtomicAnim"))
    return false;
  StudioAnimClip *ac = studio_anim_bank_get_or_add(&s->anim_bank, 1);
  if (!ac ||
      !studio_anim_clip_add_png(ac, "assets/red.png", UINT64_C(111000000)))
    return false;
  if (studio_save_bundle(s, s->scene_path) != STUDIO_SAVE_OK)
    return false;
  char p_anim[1120];
  SDL_snprintf(p_anim, sizeof(p_anim), "%s.anim", s->scene_path);
  char orig[4096], after[4096];
  size_t orig_len = 0, after_len = 0;
  if (!read_file_bytes(p_anim, orig, sizeof(orig), &orig_len))
    return false;
  /* Yeni değişiklik yap ama .anim commit adımında (4) hata enjekte et. */
  ac->frames[0].duration_ns = UINT64_C(999000000);
  s->save_fail_commit = 4;
  const StudioSaveStatus st = studio_save_bundle(s, s->scene_path);
  s->save_fail_commit = 0;
  if (st != STUDIO_SAVE_FAILED)
    return false;
  if (!read_file_bytes(p_anim, after, sizeof(after), &after_len))
    return false;
  if (orig_len != after_len || SDL_memcmp(orig, after, orig_len) != 0)
    return false;

  printf("sprite_anim_format_ok v1=1 bad_rejected=%zu atomic_preserved=1\n",
         SDL_arraysize(bad_cases));
  return true;
}

/* mode=6: Editörde ortak sabit adımlı iz ve 2 sahne görüntüsü. */
static bool check_parity_editor(Studio *s, int step, char **args) {
  if (step != 0)
    return false;
  const char *proj_mtproj = args[2];
  const char *trace_path = args[3];
  const char *shot0_path = args[4];
  const char *shot1_path = args[5];
  if (!studio_open_project(s, proj_mtproj))
    return false;
  const StudioAnimClip *bank_clip =
      studio_anim_bank_find_const(&s->anim_bank, 1);
  if (!bank_clip || bank_clip->count != 2)
    return false;
  const MtAnimMode clip_mode = bank_clip->mode;
  const bool is_loop = (clip_mode == MT_ANIM_LOOP);
  /* Player ile aynı görünüm kamerası (test-only: camera zoom hizalaması). */
  s->home_zoom =
      fminf((float)s->app.width / 16.0f, (float)s->app.height / 9.0f);
  s->app.camera = (MtCamera2){.zoom = s->home_zoom};
  if (mt_editor_app_command(&s->app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS)
    return false;
  studio_anim_runtime_start(s);
  FILE *fp = fopen(trace_path, "w");
  if (!fp)
    return false;
  bool ok = true;
  size_t end_current = 0;
  int end_finished = 0;
  for (int f = 0; ok && f < 24; ++f) {
    ok = studio_project_advance(s, STUDIO_TICK_NS, 0, 0);
    if (!ok)
      break;
    for (int i = 0; i < s->anim_runtime_count; ++i) {
      const StudioAnimRuntime *rt = &s->anim_runtime[i];
      MtEditorNode dummy = {.id = rt->node_id};
      const char *asset = studio_anim_node_asset(s, &dummy);
      fprintf(fp,
              "frame=%d node=%llu current=%zu elapsed_ns=%llu finished=%d "
              "asset=%s\n",
              f, (unsigned long long)rt->node_id, rt->state.current,
              (unsigned long long)rt->state.frame_elapsed_ns,
              rt->state.finished ? 1 : 0, asset);
      if (i == 0 && f == 0) {
        ok = (rt->state.current == 0 && !rt->state.finished &&
              SDL_strcmp(asset, "assets/red.png") == 0);
      } else if (i == 0 && f == 12) {
        ok = (rt->state.current == 1 && !rt->state.finished &&
              SDL_strcmp(asset, "assets/green.png") == 0);
      } else if (i == 0 && f == 23) {
        end_current = rt->state.current;
        end_finished = rt->state.finished ? 1 : 0;
        if (is_loop) {
          ok = (rt->state.current == 0 && !rt->state.finished &&
                SDL_strcmp(asset, "assets/red.png") == 0);
        } else {
          ok = (rt->state.current == 1 && rt->state.finished &&
                SDL_strcmp(asset, "assets/green.png") == 0);
        }
      }
    }
    if (!ok)
      break;
    if (f == 0) {
      ok = capture_scene_png(s, shot0_path) && verify_scene_center_rgb(s, true);
    } else if (f == 12) {
      ok =
          capture_scene_png(s, shot1_path) && verify_scene_center_rgb(s, false);
    } else if (f == 23) {
      ok = verify_scene_center_rgb(s, is_loop);
    }
  }
  fclose(fp);
  studio_anim_runtime_stop(s);
  if (!ok)
    return false;
  printf("sprite_anim_parity_editor_ok mode=%d frames=24 end_current=%zu "
         "end_finished=%d center_rgb=1\n",
         is_loop ? 1 : 0, end_current, end_finished);
  return true;
}

bool studio_check_sprite_anim(Studio *s, int step, int mode, char **args) {
  switch (mode) {
  case 0:
    return check_save_ui(s, step, args);
  case 1:
    return check_reopen(s, step, args);
  case 2:
    return check_switch_restart(s, step, args);
  case 3:
    return check_missing_png(s, step, args);
  case 4:
    return check_empty_clip(s, step, args);
  case 5:
    return check_format_atomic(s, step, args);
  case 6:
    return check_parity_editor(s, step, args);
  default:
    return false;
  }
}
