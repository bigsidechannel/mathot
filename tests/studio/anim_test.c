#include "studio.h"
#include <stdio.h>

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

static bool find_hit_rect(const Studio *s, Action action, int index,
                          MtRect *out) {
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    if (h.action == action && h.index == index) {
      *out = h.area;
      return true;
    }
  }
  return false;
}

static bool find_hit(const Studio *s, Action action, int index, MtVec2 *out) {
  MtRect area = {0};
  if (!find_hit_rect(s, action, index, &area))
    return false;
  const float d = SDL_GetWindowPixelDensity(s->window);
  *out =
      (MtVec2){(area.x + area.width / 2) / d, (area.y + area.height / 2) / d};
  return true;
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

static bool check_anim_delete_bounds(const Studio *s) {
  MtRect del = {0};
  if (!find_hit_rect(s, ANIM_DELETE, 0, &del) || !rect_inside_window(s, del))
    return false;
  static const Action others[] = {ANIM_ADD,    ANIM_MOVE_LEFT, ANIM_MOVE_RIGHT,
                                  ANIM_DEC_MS, ANIM_INC_MS,    ANIM_MODE,
                                  ANIM_PLAY};
  for (size_t i = 0; i < SDL_arraysize(others); ++i) {
    MtRect other = {0};
    if (!find_hit_rect(s, others[i], 0, &other) ||
        !rect_inside_window(s, other) || rects_overlap(del, other))
      return false;
  }
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    if (h.action == ANIM_DELETE)
      continue;
    if (rects_overlap(del, h.area))
      return false;
  }
  return true;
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

static bool verify_against_engine(const MtEditorTimeline *tl, MtAnimMode mode) {
  static const uint64_t times_ms[] = {0,   100, 149, 150, 349,
                                      350, 449, 450, 900};
  MtEditorTimeline copy = *tl;
  copy.mode = mode;
  MtAnimClip ed_clip = {0};
  if (mt_editor_timeline_clip(&copy, &ed_clip) != MT_SUCCESS)
    return false;
  const MtAnimClip engine_clip = {
      .frames = copy.frames, .frame_count = copy.count, .mode = mode};
  for (size_t i = 0; i < SDL_arraysize(times_ms); ++i) {
    const uint64_t ns = times_ms[i] * UINT64_C(1000000);
    MtAnimState es = {0}, ms = {0};
    uint32_t ef = 99, mf = 98;
    if (mt_anim_init(ed_clip, &es) != MT_SUCCESS ||
        mt_anim_init(engine_clip, &ms) != MT_SUCCESS ||
        mt_anim_step(ed_clip, &es, ns) != MT_SUCCESS ||
        mt_anim_step(engine_clip, &ms, ns) != MT_SUCCESS ||
        mt_anim_current_frame(ed_clip, &es, &ef) != MT_SUCCESS ||
        mt_anim_current_frame(engine_clip, &ms, &mf) != MT_SUCCESS)
      return false;
    if (ef != mf || es.finished != ms.finished || es.current != ms.current)
      return false;
  }
  return true;
}

bool studio_check_anim(Studio *s, int step, bool reload, const char *before_png,
                       const char *after_png) {
  static MtVec2 saved_del_pos = {0};
  MtVec2 p = {0};
  MtRect r = {0};
  if (reload) {
    if (step == 0)
      return push_key(SDLK_L);
    if (step == 1) {
      const MtEditorTimeline *tl = &s->timeline;
      if (studio_dirty(s) || tl->count != 3 || tl->mode != MT_ANIM_LOOP ||
          tl->frames[0].frame_index != 0 ||
          tl->frames[0].duration_ns != UINT64_C(150000000) ||
          tl->frames[1].frame_index != 2 ||
          tl->frames[1].duration_ns != UINT64_C(200000000) ||
          tl->frames[2].frame_index != 1 ||
          tl->frames[2].duration_ns != UINT64_C(100000000))
        return false;
      if (!verify_against_engine(tl, MT_ANIM_ONCE) ||
          !verify_against_engine(tl, MT_ANIM_LOOP))
        return false;
      printf("anim_reload_ok frames=3 order=0,2,1 ms=150,200,100 samples=18\n");
      return true;
    }
    return false;
  }

  switch (step) {
  case 0:
    saved_del_pos = (MtVec2){0};
    return find_hit(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_ANIMATION, &p) &&
           push_click(p);
  case 1:
    /* Boş çizelgede Sil gizli olmalı; 2 kare ekle (0, 1) */
    return s->filter == 4 && s->timeline.count == 0 &&
           !find_hit_rect(s, ANIM_DELETE, 0, &r) &&
           find_hit(s, ANIM_ADD, 0, &p) && push_click(p) && push_click(p);
  case 2:
    /* İlk kareyi (index 0) seç */
    return s->timeline.count == 2 && s->anim_selected == 1 &&
           check_anim_delete_bounds(s) && find_hit(s, ANIM_SELECT, 0, &p) &&
           push_click(p);
  case 3:
    /* İlk kareyi sil -> kalan tek kare frame_index=1 olmalı */
    return s->anim_selected == 0 && check_anim_delete_bounds(s) &&
           find_hit(s, ANIM_DELETE, 0, &p) && push_click(p);
  case 4:
    /* Kalan tek karede anim_playing başlat */
    return s->timeline.count == 1 && s->timeline.frames[0].frame_index == 1 &&
           s->anim_selected == 0 && !s->anim_playing &&
           find_hit(s, ANIM_PLAY, 0, &p) && push_click(p);
  case 5:
    /* Son kareyi sil -> count=0, anim_selected=0, anim_playing=false */
    return s->timeline.count == 1 && s->anim_playing &&
           check_anim_delete_bounds(s) && find_hit(s, ANIM_DELETE, 0, &p) &&
           push_click(p);
  case 6:
    /* Boş durum ve Sil gizliliği doğrulanır; 4 kare ekle (0, 1, 2, 3) */
    return s->timeline.count == 0 && s->anim_selected == 0 &&
           !s->anim_playing && !find_hit_rect(s, ANIM_DELETE, 0, &r) &&
           find_hit(s, ANIM_ADD, 0, &p) && push_click(p) && push_click(p) &&
           push_click(p) && push_click(p);
  case 7:
    /* Temiz kayıt durumu oluşturmak için S ile kaydet */
    return s->timeline.count == 4 && s->anim_selected == 3 &&
           check_anim_delete_bounds(s) && push_key(SDLK_S);
  case 8:
    /* Kaydedilmiş temiz durumda Sil koordinatını sakla ve oynatmayı başlat */
    return s->opened && !studio_dirty(s) && s->timeline.count == 4 &&
           s->anim_selected == 3 && check_anim_delete_bounds(s) &&
           find_hit(s, ANIM_DELETE, 0, &saved_del_pos) && push_key(SDLK_SPACE);
  case 9:
    /* Oynatma kipinde Sil gizli; eski Sil koordinatına tıkla */
    return s->app.playing && !find_hit_rect(s, ANIM_DELETE, 0, &r) &&
           push_click(saved_del_pos);
  case 10:
    /* Oynatmada tıklama engeli: kare sayısı ve temiz durum değişmemeli */
    return s->app.playing && s->timeline.count == 4 && s->anim_selected == 3 &&
           !studio_dirty(s) && push_key(SDLK_SPACE);
  case 11:
    /* Oynatma durunca anim_playing başlat (temiz durum korunur) */
    return !s->app.playing && s->timeline.count == 4 && s->anim_selected == 3 &&
           !studio_dirty(s) && find_hit(s, ANIM_PLAY, 0, &p) && push_click(p);
  case 12:
    /* Temiz kaydedilmiş + anim_playing=true iken silme öncesi PNG al ve Sil */
    return s->anim_playing && !studio_dirty(s) && s->timeline.count == 4 &&
           s->anim_selected == 3 && check_anim_delete_bounds(s) &&
           capture_png(s, before_png) && find_hit(s, ANIM_DELETE, 0, &p) &&
           push_click(p);
  case 13:
    /* Temizden dirty geçişi, anim_playing=false, seçim 2; sonrası PNG al */
    return s->timeline.count == 3 && s->anim_selected == 2 &&
           !s->anim_playing && studio_dirty(s) &&
           s->timeline.frames[0].frame_index == 0 &&
           s->timeline.frames[1].frame_index == 1 &&
           s->timeline.frames[2].frame_index == 2 &&
           check_anim_delete_bounds(s) && capture_png(s, after_png) &&
           find_hit(s, ANIM_SELECT, 0, &p) && push_click(p);
  case 14:
    return s->anim_selected == 0 && find_hit(s, ANIM_INC_MS, 0, &p) &&
           push_click(p);
  case 15:
    /* Kare 2 seç, +100 ms (-> 200 ms) ve sola taşı (-> sıra 0, 2, 1) */
    return s->timeline.frames[0].duration_ns == UINT64_C(150000000) &&
           find_hit(s, ANIM_SELECT, 2, &p) && push_click(p);
  case 16: {
    MtVec2 ml = {0};
    return s->anim_selected == 2 && find_hit(s, ANIM_INC_MS, 0, &p) &&
           find_hit(s, ANIM_MOVE_LEFT, 0, &ml) && push_click(p) &&
           push_click(p) && push_click(ml);
  }
  case 17:
    /* Tek seferlik önizleme başlat */
    return s->timeline.frames[1].frame_index == 2 &&
           s->timeline.frames[1].duration_ns == UINT64_C(200000000) &&
           find_hit(s, ANIM_PLAY, 0, &p) && push_click(p);
  case 18:
    /* Döngü kipine geç */
    return s->anim_playing && find_hit(s, ANIM_MODE, 0, &p) && push_click(p);
  case 19:
    /* Döngü kipinde önizleme başlat */
    return s->timeline.mode == MT_ANIM_LOOP && !s->anim_playing &&
           find_hit(s, ANIM_PLAY, 0, &p) && push_click(p);
  case 20:
    /* Kaydet (S) */
    return s->anim_playing && push_key(SDLK_S);
  case 21:
    if (!s->opened || studio_dirty(s))
      return false;
    printf("anim_save_ok frames=3 del=1 play_guard=1 mode=%d\n",
           (int)s->timeline.mode);
    printf("anim_save_detail size=%ux%u frames=3 del=1 empty_reset=1 "
           "clean_dirty=1 play_guard=1 mode=%d\n",
           s->app.width, s->app.height, (int)s->timeline.mode);
    return true;
  default:
    return false;
  }
}
