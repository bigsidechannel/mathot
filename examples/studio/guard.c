#include "studio.h"
#include <stdio.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static bool push_close(void) {
  SDL_Event e = {.window = {.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED}};
  return SDL_PushEvent(&e);
}

static bool push_drop(const char *path) {
  SDL_Event e = {.drop = {.type = SDL_EVENT_DROP_FILE, .data = path}};
  return SDL_PushEvent(&e);
}

/* Aynı hücreye iki görsel katman ve bir engel kaydedilir. */
enum { cell = 4 * MT_EDITOR_TILE_COLS + 8 };
static const MtVec2 center = {0.5f, -0.5f};

static bool click_cell(const Studio *s) {
  MtVec2 point;
  return studio_test_world_point(s, center, &point) &&
         studio_test_click_at(point);
}

static bool settings_saved(const Studio *s) {
  return !studio_dirty(s) && s->timeline.count == 2 &&
         s->timeline.frames[0].frame_index == 1 &&
         s->timeline.frames[0].duration_ns == UINT64_C(150000000) &&
         s->timeline.mode == MT_ANIM_LOOP && s->fx.particle_life_ms == 600 &&
         s->fx.audio_volume == 0.7f && s->fx.hud_h == MT_ALIGN_CENTER &&
         s->fx.hud_v == MT_ALIGN_CENTER;
}

/* Bozuk dosyaya geçiş etkin projenin seçimini ve içeriğini değiştirmemeli. */
static bool reject_settings(Studio *s, const char *other, const char *path,
                            const char *data) {
  return SDL_SaveFile(path, data, SDL_strlen(data)) &&
         !studio_open_project(s, other) &&
         SDL_strcmp(s->project.name, "Proje B") == 0 && settings_saved(s) &&
         SDL_RemovePath(path);
}

static bool guard_settings(Studio *s, int step, const char *a, const char *b) {
  static char blocked[1100], anim[1100], fx[1100];
  switch (step) {
  case 0:
    /* A projesini animasyon ve efekt dosyaları olmayan eski sahne olarak
     * kullan. */
    SDL_snprintf(anim, sizeof(anim), "%s.anim", s->scene_path);
    SDL_snprintf(fx, sizeof(fx), "%s.fx", s->scene_path);
    return SDL_strcmp(s->project.name, "Proje A") == 0 && !studio_dirty(s) &&
           SDL_RemovePath(anim) && SDL_RemovePath(fx) && push_drop(b);
  case 1:
    return !studio_dirty(s) && studio_test_click(s, FILTER, 4);
  case 2:
    return studio_test_click(s, ANIM_ADD, 0) &&
           studio_test_click(s, ANIM_ADD, 0) && push_close();
  case 3:
    SDL_snprintf(blocked, sizeof(blocked), "%s.anim.tmp", s->scene_path);
    return s->pending == PENDING_QUIT && SDL_CreateDirectory(blocked) &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 4: {
    MtEditorTimeline saved = {0};
    return SDL_RemovePath(blocked) && s->pending == PENDING_NONE &&
           !s->quit_now && studio_dirty(s) && s->timeline.count == 2 &&
           SDL_strstr(s->app.status, "kaydedilemedi") &&
           studio_anim_load(&saved, s->scene_path) == 1 && !saved.count &&
           studio_test_key(SDLK_S);
  }
  case 5:
    return !studio_dirty(s) && studio_test_click(s, ANIM_SELECT, 0) &&
           studio_test_click(s, ANIM_PLAY, 0);
  case 6:
    return s->anim_playing && !studio_dirty(s) &&
           studio_test_click(s, ANIM_MOVE_RIGHT, 0);
  case 7:
    return studio_dirty(s) && s->timeline.frames[0].frame_index == 1 &&
           studio_test_key(SDLK_S) && studio_test_click(s, ANIM_SELECT, 0) &&
           studio_test_click(s, ANIM_INC_MS, 0);
  case 8:
    return studio_dirty(s) && studio_test_key(SDLK_S) &&
           studio_test_click(s, ANIM_MODE, 0) && studio_test_key(SDLK_ESCAPE);
  case 9:
    return s->pending == PENDING_QUIT &&
           studio_test_click(s, PROMPT_CANCEL, 0) && studio_test_key(SDLK_S);
  case 10:
    return !s->quit_now && !studio_dirty(s) && studio_test_click(s, FILTER, 5);
  case 11:
    return !studio_dirty(s) && studio_test_click(s, FX_BURST, 0) &&
           studio_test_click(s, FX_LIFE_INC, 0) &&
           studio_test_click(s, FX_LIFE_DEC, 0);
  case 12:
    return !studio_dirty(s) && studio_test_click(s, FX_LIFE_INC, 0) &&
           push_drop(a);
  case 13:
    SDL_snprintf(blocked, sizeof(blocked), "%s.fx.tmp", s->scene_path);
    return s->pending == PENDING_OPEN_PROJECT && SDL_CreateDirectory(blocked) &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 14: {
    SceneEffects saved = {0};
    return SDL_RemovePath(blocked) && s->pending == PENDING_NONE &&
           SDL_strcmp(s->project.name, "Proje B") == 0 && studio_dirty(s) &&
           SDL_strstr(s->app.status, "kaydedilemedi") &&
           s->fx.particle_life_ms == 600 &&
           studio_fx_load(&saved, s->scene_path) == 1 &&
           saved.particle_life_ms == 500 && studio_test_key(SDLK_S);
  }
  case 15:
    return !studio_dirty(s) && studio_test_click(s, FX_VOL_DEC, 0);
  case 16:
    return studio_dirty(s) && studio_test_key(SDLK_S) &&
           studio_test_click(s, FX_HUD_H, 0);
  case 17:
    return studio_dirty(s) && studio_test_key(SDLK_S) &&
           studio_test_click(s, FX_HUD_V, 0) && studio_test_key(SDLK_L);
  case 18:
    return s->pending == PENDING_LOAD && studio_test_click(s, PROMPT_SAVE, 0);
  case 19:
    return settings_saved(s) && !s->anim_playing &&
           reject_settings(s, a, anim, "mathot-anim-v99\n") &&
           reject_settings(s, a, anim,
                           "mathot-anim-v1\nmode=0\ncount=1\nframe 0 -1\n") &&
           reject_settings(s, a, anim,
                           "mathot-anim-v1\nmode=0\ncount=1\nframe 0 "
                           "18446744073709551616\n") &&
           reject_settings(s, a, fx, "mathot-fx-v1\nlife_ms=900\n") &&
           studio_test_click(s, FILTER, 5);
  case 20:
    return studio_test_click(s, FX_VOL_INC, 0) && push_drop(a);
  case 21:
    return s->pending == PENDING_OPEN_PROJECT &&
           studio_test_click(s, PROMPT_DISCARD, 0);
  case 22:
    return SDL_strcmp(s->project.name, "Proje A") == 0 && !studio_dirty(s) &&
           !s->timeline.count && s->timeline.mode == MT_ANIM_ONCE &&
           !s->anim_playing && !s->anim_selected &&
           s->fx.particle_life_ms == 500 && s->fx.audio_volume == 0.8f &&
           s->fx.hud_h == MT_ALIGN_START && s->fx.hud_v == MT_ALIGN_START;
  default:
    return false;
  }
}

bool studio_check_guard_reopen(const Studio *s) {
  if (studio_dirty(s) || !s->tiles.bg[cell] || !s->tiles.fg[cell] ||
      !s->tiles.col[cell] || s->app.tiles[cell] != 2 ||
      !studio_collides_solid(&s->app, center, (MtVec2){1, 1}))
    return false;
  if (!settings_saved(s))
    return false;
  puts("guard_settings_ok frames=2 life=600 volume=0.700");
  puts("guard_tiles_ok bg=1 fg=1 col=1");
  return true;
}

/* İki ayrı proje arasında dosya bırakarak geçiş yap. */
bool studio_check_guard(Studio *s, int step, char **args) {
  static char scenes_a[1280];
  static char blocked[1100];
  static char mtproj_a[1280];
  static char mtproj_b[1280];

  switch (step) {
  case 0:
    SDL_snprintf(scenes_a, sizeof(scenes_a), "%s/scenes", args[0]);
    SDL_snprintf(mtproj_a, sizeof(mtproj_a), "%s/project.mtproj", args[0]);
    SDL_snprintf(mtproj_b, sizeof(mtproj_b), "%s/project.mtproj", args[1]);
    return studio_new_project(s, args[1], "Proje B") &&
           studio_new_project(s, args[0], "Proje A") && !studio_dirty(s);
  case 1:
    /* Düzenle -> dirty=true */
    return s->app.scene.count == 0 && !studio_dirty(s) &&
           studio_test_key(SDLK_N);
  case 2:
    /* Geri al -> son kayıt durumuna dön -> dirty=false */
    return s->app.scene.count == 1 && studio_dirty(s) &&
           studio_test_key(SDLK_Z);
  case 3:
    /* Temizken L basınca gereksiz uyarı oluşmaz. */
    return s->app.scene.count == 0 && !studio_dirty(s) &&
           studio_test_key(SDLK_L);
  case 4:
    /* Uyarı açılmadı; şimdi tekrar düzenle (dirty=true). */
    return s->pending == PENDING_NONE && !studio_dirty(s) &&
           studio_test_key(SDLK_N);
  case 5:
    /* Pencere kapatma -> onay kartı açılır. */
    return s->app.scene.count == 1 && studio_dirty(s) && push_close();
  case 6:
    /* İptal düğmesine tıkla -> kapanmaz, düzenleme açık kalır. */
    return s->pending == PENDING_QUIT && studio_test_click(s, PROMPT_CANCEL, 0);
  case 7:
    /* Esc -> onay kartı açılır. */
    return s->pending == PENDING_NONE && !s->quit_now &&
           s->app.scene.count == 1 && studio_test_key(SDLK_ESCAPE);
  case 8:
    /* Onay kartında Esc -> iptal edilir. */
    return s->pending == PENDING_QUIT && studio_test_key(SDLK_ESCAPE);
  case 9:
    /* L (yükle) -> onay kartı açılır. */
    return s->pending == PENDING_NONE && !s->quit_now &&
           studio_test_key(SDLK_L);
  case 10:
    /* Vazgeç -> diskten boş sahne yüklenir. */
    return s->pending == PENDING_LOAD &&
           studio_test_click(s, PROMPT_DISCARD, 0);
  case 11:
    /* Düzenle + Proje B bırak -> onay kartı açılır. */
    return s->pending == PENDING_NONE && s->app.scene.count == 0 &&
           !studio_dirty(s) && studio_test_key(SDLK_N) && push_drop(mtproj_b);
  case 12:
    /* Kaydet -> Proje A diske kaydedilir ve Proje B açılır. */
    return s->pending == PENDING_OPEN_PROJECT &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 13:
    /* Proje B açık ve temiz; Proje A'yı aç ve 1 nesnenin korunduğunu gör. */
    return s->pending == PENDING_NONE &&
           SDL_strcmp(s->project.name, "Proje B") == 0 &&
           s->app.scene.count == 0 && !studio_dirty(s) && push_drop(mtproj_a);
  case 14:
    /* Proje A'da 1 nesne var. Yeni nesne ekle ve yazma hatası oluştur. */
    if (SDL_strcmp(s->project.name, "Proje A") != 0 || s->app.scene.count != 1)
      return false;
#ifdef _WIN32
    /* Windows'ta dosyanın altına yazma girişimiyle hatayı tetikle. */
    SDL_strlcat(s->scene_path, "/invalid", sizeof(s->scene_path));
#else
    if (chmod(scenes_a, 0555) != 0)
      return false;
#endif
    return studio_test_key(SDLK_N) && push_close();
  case 15:
    /* Yazma hatasında Kaydet -> pencere kapanmaz, düzenleme açık kalır. */
    return s->pending == PENDING_QUIT && s->app.scene.count == 2 &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 16:
#ifndef _WIN32
    (void)chmod(scenes_a, 0755);
#endif
    if (s->quit_now || s->pending != PENDING_NONE || s->app.scene.count != 2 ||
        !studio_dirty(s) || !SDL_strstr(s->app.status, "kaydedilemedi"))
      return false;
    /* Başarısız nesne düzenlemesini at. Yalnız kuralları değiştir. */
    if (!studio_open_project(s, mtproj_a))
      return false;
    s->filter = 6;
    return !studio_dirty(s);
  case 17:
    return studio_test_click(s, RULE_ADD_TIMER_SCENE, 0) && push_close();
  case 18:
    return s->pending == PENDING_QUIT && s->studio_rule_count == 1 &&
           studio_test_click(s, PROMPT_CANCEL, 0);
  case 19:
    return studio_dirty(s) && s->pending == PENDING_NONE && push_drop(mtproj_b);
  case 20:
    return s->pending == PENDING_OPEN_PROJECT &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 21:
    return !studio_dirty(s) && SDL_strcmp(s->project.name, "Proje B") == 0 &&
           push_drop(mtproj_a);
  case 22:
    if (studio_dirty(s) || s->studio_rule_count != 1)
      return false;
    /* Geçici oynatma alanlarını ve aynı sayıda kural düzenlemeyi ayır. */
    s->studio_rules[0].elapsed_ns = 42;
    s->studio_rules[0].contact_latch = true;
    if (studio_dirty(s))
      return false;
    ++s->studio_rules[0].interval_ms;
    if (!studio_dirty(s))
      return false;
    --s->studio_rules[0].interval_ms;
    s->filter = 6;
    return !studio_dirty(s);
  case 23:
    return studio_test_click(s, RULE_CLEAR, 0) && push_drop(mtproj_b);
  case 24:
    /* Önceki .rules dosyasına dokunmadan yalnız geçici yazmayı engelle. */
    SDL_snprintf(blocked, sizeof(blocked), "%s.rules.tmp", s->scene_path);
    return s->pending == PENDING_OPEN_PROJECT && SDL_CreateDirectory(blocked) &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 25: {
    StudioRule saved[STUDIO_RULES_MAX] = {0};
    int count = 0;
    return SDL_RemovePath(blocked) && s->pending == PENDING_NONE &&
           SDL_strcmp(s->project.name, "Proje A") == 0 &&
           s->studio_rule_count == 0 && studio_dirty(s) &&
           SDL_strstr(s->app.status, "kaydedilemedi") &&
           studio_rules_load(saved, STUDIO_RULES_MAX, s->scene_path, &count) ==
               1 &&
           count == 1 && saved[0].trigger == SR_TRIG_TIMER &&
           push_drop(mtproj_b);
  }
  case 26:
    return s->pending == PENDING_OPEN_PROJECT &&
           studio_test_click(s, PROMPT_DISCARD, 0);
  case 27:
    return SDL_strcmp(s->project.name, "Proje B") == 0 && !studio_dirty(s) &&
           studio_test_key(SDLK_2);
  case 28:
    return click_cell(s) && studio_test_key(SDLK_ESCAPE);
  case 29:
    return s->pending == PENDING_QUIT && studio_dirty(s) && s->tiles.bg[cell] &&
           studio_test_key(SDLK_ESCAPE) && studio_test_key(SDLK_Z);
  case 30:
    return s->pending == PENDING_NONE && !studio_dirty(s) &&
           !s->tiles.bg[cell] && studio_test_key(SDLK_Y) &&
           studio_test_key(SDLK_S);
  case 31:
    return !studio_dirty(s) && s->tiles.bg[cell] && click_cell(s);
  case 32:
    /* Aynı renk yeni bir geçmiş adımı üretmemeli. */
    return !studio_dirty(s) && s->tile_hist_count == 2 &&
           studio_test_click(s, TILE_LAYER, 0) && click_cell(s) &&
           push_drop(mtproj_a);
  case 33:
    /* Ön plan değişse de birleşik hücre değeri 1 kalır. */
    return s->pending == PENDING_OPEN_PROJECT && s->tiles.fg[cell] &&
           s->app.tiles[cell] == 1 && studio_test_click(s, PROMPT_SAVE, 0);
  case 34:
    return SDL_strcmp(s->project.name, "Proje A") == 0 && !studio_dirty(s) &&
           push_drop(mtproj_b);
  case 35:
    return s->tiles.bg[cell] && s->tiles.fg[cell] && !s->tiles.col[cell] &&
           !studio_dirty(s) && studio_test_key(SDLK_3) && click_cell(s) &&
           push_close();
  case 36:
    return s->pending == PENDING_QUIT && s->tiles.col[cell] &&
           studio_test_click(s, PROMPT_CANCEL, 0);
  case 37:
    return !s->quit_now && s->pending == PENDING_NONE && studio_dirty(s) &&
           push_close();
  case 38:
    SDL_snprintf(blocked, sizeof(blocked), "%s.tiles.tmp", s->scene_path);
    return s->pending == PENDING_QUIT && SDL_CreateDirectory(blocked) &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 39: {
    TileSnap saved = {0};
    return SDL_RemovePath(blocked) && !s->quit_now &&
           s->pending == PENDING_NONE && s->tiles.col[cell] &&
           studio_dirty(s) && SDL_strstr(s->app.status, "kaydedilemedi") &&
           studio_tiles_load(&saved, s->scene_path) == 1 && saved.bg[cell] &&
           saved.fg[cell] && !saved.col[cell] && studio_test_key(SDLK_S);
  }
  case 40:
    return !studio_dirty(s) && s->tiles.col[cell] &&
           studio_test_click(s, TILE_ERASE, 0) && click_cell(s) &&
           push_drop(mtproj_a);
  case 41:
    return s->pending == PENDING_OPEN_PROJECT && !s->tiles.col[cell] &&
           studio_test_click(s, PROMPT_DISCARD, 0);
  default:
    if (!guard_settings(s, step - STUDIO_GUARD_SCENE_STEPS, mtproj_a, mtproj_b))
      return false;
    if (step == STUDIO_GUARD_STEPS - 1)
      puts("guard_ok rules=protected");
    return true;
  }
}
