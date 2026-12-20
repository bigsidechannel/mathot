#include "studio.h"
#include <stdio.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static bool push_button(MtVec2 point, Uint8 key, bool down) {
  SDL_Event e = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                         : SDL_EVENT_MOUSE_BUTTON_UP,
                            .button = key,
                            .down = down,
                            .x = point.x,
                            .y = point.y}};
  return SDL_PushEvent(&e);
}

static bool push_click(MtVec2 point) {
  return push_button(point, SDL_BUTTON_LEFT, true) &&
         push_button(point, SDL_BUTTON_LEFT, false);
}

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool push_close(void) {
  SDL_Event e = {.window = {.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED}};
  return SDL_PushEvent(&e);
}

static bool push_drop(const char *path) {
  SDL_Event e = {.drop = {.type = SDL_EVENT_DROP_FILE, .data = path}};
  return SDL_PushEvent(&e);
}

static bool find_hit(const Studio *s, Action action, MtVec2 *out) {
  const float d = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->hits[i];
    if (h.action == action) {
      *out = (MtVec2){(h.area.x + h.area.width / 2) / d,
                      (h.area.y + h.area.height / 2) / d};
      return true;
    }
  }
  return false;
}

/* args: [0]=projA_dir [1]=projB_dir */
bool studio_check_guard(Studio *s, int step, char **args) {
  static char scenes_a[1280];
  static char blocked[1100];
  static char mtproj_a[1280];
  static char mtproj_b[1280];
  MtVec2 p = {0};

  switch (step) {
  case 0:
    SDL_snprintf(scenes_a, sizeof(scenes_a), "%s/scenes", args[0]);
    SDL_snprintf(mtproj_a, sizeof(mtproj_a), "%s/project.mtproj", args[0]);
    SDL_snprintf(mtproj_b, sizeof(mtproj_b), "%s/project.mtproj", args[1]);
    return studio_new_project(s, args[1], "Proje B") &&
           studio_new_project(s, args[0], "Proje A") && !studio_dirty(s);
  case 1:
    /* Düzenle -> dirty=true */
    return s->app.scene.count == 0 && !studio_dirty(s) && push_key(SDLK_N);
  case 2:
    /* Geri al -> son kayıt durumuna dön -> dirty=false */
    return s->app.scene.count == 1 && studio_dirty(s) && push_key(SDLK_Z);
  case 3:
    /* Temizken L basınca gereksiz uyarı oluşmaz. */
    return s->app.scene.count == 0 && !studio_dirty(s) && push_key(SDLK_L);
  case 4:
    /* Uyarı açılmadı; şimdi tekrar düzenle (dirty=true). */
    return s->pending == PENDING_NONE && !studio_dirty(s) && push_key(SDLK_N);
  case 5:
    /* Pencere kapatma -> onay kartı açılır. */
    return s->app.scene.count == 1 && studio_dirty(s) && push_close();
  case 6:
    /* İptal düğmesine tıkla -> kapanmaz, düzenleme açık kalır. */
    return s->pending == PENDING_QUIT && find_hit(s, PROMPT_CANCEL, &p) &&
           push_click(p);
  case 7:
    /* Esc -> onay kartı açılır. */
    return s->pending == PENDING_NONE && !s->quit_now &&
           s->app.scene.count == 1 && push_key(SDLK_ESCAPE);
  case 8:
    /* Onay kartında Esc -> iptal edilir. */
    return s->pending == PENDING_QUIT && push_key(SDLK_ESCAPE);
  case 9:
    /* L (yükle) -> onay kartı açılır. */
    return s->pending == PENDING_NONE && !s->quit_now && push_key(SDLK_L);
  case 10:
    /* Vazgeç -> diskten boş sahne yüklenir. */
    return s->pending == PENDING_LOAD && find_hit(s, PROMPT_DISCARD, &p) &&
           push_click(p);
  case 11:
    /* Düzenle + Proje B bırak -> onay kartı açılır. */
    return s->pending == PENDING_NONE && s->app.scene.count == 0 &&
           !studio_dirty(s) && push_key(SDLK_N) && push_drop(mtproj_b);
  case 12:
    /* Kaydet -> Proje A diske kaydedilir ve Proje B açılır. */
    return s->pending == PENDING_OPEN_PROJECT && find_hit(s, PROMPT_SAVE, &p) &&
           push_click(p);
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
    return push_key(SDLK_N) && push_close();
  case 15:
    /* Yazma hatasında Kaydet -> pencere kapanmaz, düzenleme açık kalır. */
    return s->pending == PENDING_QUIT && s->app.scene.count == 2 &&
           find_hit(s, PROMPT_SAVE, &p) && push_click(p);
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
    return find_hit(s, RULE_ADD_TIMER_SCENE, &p) && push_click(p) &&
           push_close();
  case 18:
    return s->pending == PENDING_QUIT && s->studio_rule_count == 1 &&
           find_hit(s, PROMPT_CANCEL, &p) && push_click(p);
  case 19:
    return studio_dirty(s) && s->pending == PENDING_NONE && push_drop(mtproj_b);
  case 20:
    return s->pending == PENDING_OPEN_PROJECT && find_hit(s, PROMPT_SAVE, &p) &&
           push_click(p);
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
    return find_hit(s, RULE_CLEAR, &p) && push_click(p) && push_drop(mtproj_b);
  case 24:
    /* Önceki .rules dosyasına dokunmadan yalnız geçici yazmayı engelle. */
    SDL_snprintf(blocked, sizeof(blocked), "%s.rules.tmp", s->scene_path);
    return s->pending == PENDING_OPEN_PROJECT && SDL_CreateDirectory(blocked) &&
           find_hit(s, PROMPT_SAVE, &p) && push_click(p);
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
           find_hit(s, PROMPT_DISCARD, &p) && push_click(p);
  case 27:
    if (SDL_strcmp(s->project.name, "Proje B") != 0 || studio_dirty(s))
      return false;
    puts("guard_ok rules=protected");
    return true;
  default:
    return false;
  }
}
