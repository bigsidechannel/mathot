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

static bool find_hit(const Studio *s, Action action, int index, MtVec2 *out) {
  const float d = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->hits[i];
    if (h.action == action && h.index == index) {
      *out = (MtVec2){(h.area.x + h.area.width / 2) / d,
                      (h.area.y + h.area.height / 2) / d};
      return true;
    }
  }
  return false;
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

bool studio_check_anim(Studio *s, int step, bool reload) {
  MtVec2 p = {0};
  if (reload) {
    if (step == 0)
      return push_key(SDLK_L);
    if (step == 1) {
      const MtEditorTimeline *tl = &s->timeline;
      if (tl->count != 3 || tl->mode != MT_ANIM_LOOP ||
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
    return find_hit(s, FILTER, 4, &p) && push_click(p);
  case 1:
    /* 3 kare ekle */
    return s->filter == 4 && find_hit(s, ANIM_ADD, 0, &p) && push_click(p) &&
           push_click(p) && push_click(p);
  case 2:
    /* Kare 0 seç ve +50 ms (-> 150 ms) */
    return s->timeline.count == 3 && find_hit(s, ANIM_SELECT, 0, &p) &&
           push_click(p);
  case 3:
    return s->anim_selected == 0 && find_hit(s, ANIM_INC_MS, 0, &p) &&
           push_click(p);
  case 4:
    /* Kare 2 seç, +100 ms (-> 200 ms) ve sola taşı (-> sıra 0, 2, 1) */
    return s->timeline.frames[0].duration_ns == UINT64_C(150000000) &&
           find_hit(s, ANIM_SELECT, 2, &p) && push_click(p);
  case 5: {
    MtVec2 ml = {0};
    return s->anim_selected == 2 && find_hit(s, ANIM_INC_MS, 0, &p) &&
           find_hit(s, ANIM_MOVE_LEFT, 0, &ml) && push_click(p) &&
           push_click(p) && push_click(ml);
  }
  case 6:
    /* Tek seferlik önizleme başlat */
    return s->timeline.frames[1].frame_index == 2 &&
           s->timeline.frames[1].duration_ns == UINT64_C(200000000) &&
           find_hit(s, ANIM_PLAY, 0, &p) && push_click(p);
  case 7:
    /* Döngü kipine geç ve önizleme başlat */
    return s->anim_playing && find_hit(s, ANIM_MODE, 0, &p) && push_click(p);
  case 8:
    return s->timeline.mode == MT_ANIM_LOOP && find_hit(s, ANIM_PLAY, 0, &p) &&
           push_click(p);
  case 9:
    /* Kaydet (S) */
    return s->anim_playing && push_key(SDLK_S);
  case 10:
    printf("anim_save_ok frames=3 mode=%d\n", (int)s->timeline.mode);
    return s->opened;
  default:
    return false;
  }
}
