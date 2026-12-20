#include "studio.h"
#include <math.h>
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

bool studio_check_fx(Studio *s, int step, bool reload) {
  MtVec2 p = {0};
  if (reload) {
    if (step == 0)
      return push_key(SDLK_L);
    if (step == 1) {
      if (s->fx.particle_life_ms != 800 ||
          fabsf(s->fx.audio_volume - 0.4f) > 1e-3f ||
          s->fx.hud_h != MT_ALIGN_END || s->fx.hud_v != MT_ALIGN_END)
        return false;
      /* Önizlemeyi başlat -> HUD konumu #34 ile hesaplanacak. */
      return push_key(SDLK_SPACE);
    }
    if (step == 2) {
      if (!s->app.playing)
        return false;
      /* #34 mt_ui_anchor_rect eşleşmesini doğrula. */
      MtRect expected = {0};
      if (mt_ui_anchor_rect(s->layout.viewport, (MtVec2){112, 28}, MT_ALIGN_END,
                            MT_ALIGN_END, (MtVec2){12, 12},
                            &expected) != MT_SUCCESS)
        return false;
      if (fabsf(s->last_hud_rect.x - expected.x) > 1e-4f ||
          fabsf(s->last_hud_rect.y - expected.y) > 1e-4f)
        return false;
      /* #33 parçacık yaşam döngüsünü bağımsız havuzla karşılaştır. */
      MtParticlePool2 *ref = NULL;
      if (mt_particles2_create((MtParticleConfig){.capacity = 64, .seed = 42},
                               &ref) != MT_SUCCESS)
        return false;
      mt_particles2_clear(s->particles);
      const uint64_t life =
          (uint64_t)s->fx.particle_life_ms * UINT64_C(1000000);
      const MtEmitter2 em = {.origin = {0, 0},
                             .velocity_min = {-1, 1},
                             .velocity_max = {1, 2},
                             .acceleration = {0, -2},
                             .lifetime_min_ns = life,
                             .lifetime_max_ns = life,
                             .size = 0.2f};
      bool ok =
          mt_particles2_burst(s->particles, em, 8, NULL) == MT_SUCCESS &&
          mt_particles2_burst(ref, em, 8, NULL) == MT_SUCCESS &&
          mt_particles2_step(s->particles, NULL, UINT64_C(400000000)) ==
              MT_SUCCESS &&
          mt_particles2_step(ref, NULL, UINT64_C(400000000)) == MT_SUCCESS;
      MtParticleStats st_ed = mt_particles2_stats(s->particles);
      MtParticleStats st_ref = mt_particles2_stats(ref);
      ok = ok && st_ed.alive == 8 && st_ed.alive == st_ref.alive;
      ok = ok &&
           mt_particles2_step(s->particles, NULL, UINT64_C(500000000)) ==
               MT_SUCCESS &&
           mt_particles2_step(ref, NULL, UINT64_C(500000000)) == MT_SUCCESS;
      st_ed = mt_particles2_stats(s->particles);
      st_ref = mt_particles2_stats(ref);
      ok = ok && st_ed.alive == 0 && st_ed.expired == 8 &&
           st_ed.expired == st_ref.expired;
      mt_particles2_destroy(ref);
      if (!ok)
        return false;
      return push_key(SDLK_SPACE);
    }
    printf("fx_reload_ok life=%u vol=%.2f hud=(%d,%d) hud_px=(%.1f,%.1f)\n",
           s->fx.particle_life_ms, (double)s->fx.audio_volume, (int)s->fx.hud_h,
           (int)s->fx.hud_v, (double)s->last_hud_rect.x,
           (double)s->last_hud_rect.y);
    return step == 3 && !s->app.playing;
  }

  switch (step) {
  case 0:
    return find_hit(s, FILTER, 5, &p) && push_click(p);
  case 1:
    /* Ömür: 500 -> 800 ms */
    return s->filter == 5 && find_hit(s, FX_LIFE_INC, 0, &p) && push_click(p) &&
           push_click(p) && push_click(p);
  case 2:
    /* Ses: 0.80 -> 0.40 */
    return s->fx.particle_life_ms == 800 && find_hit(s, FX_VOL_DEC, 0, &p) &&
           push_click(p) && push_click(p) && push_click(p) && push_click(p);
  case 3:
    /* HUD Yatay: Sol -> Orta -> Sağ (MT_ALIGN_END) */
    return fabsf(s->fx.audio_volume - 0.4f) < 1e-3f &&
           find_hit(s, FX_HUD_H, 0, &p) && push_click(p) && push_click(p);
  case 4:
    /* HUD Dikey: Üst -> Orta -> Alt (MT_ALIGN_END) */
    return s->fx.hud_h == MT_ALIGN_END && find_hit(s, FX_HUD_V, 0, &p) &&
           push_click(p) && push_click(p);
  case 5:
    /* Parçacık patlatma testi */
    return s->fx.hud_v == MT_ALIGN_END && find_hit(s, FX_BURST, 0, &p) &&
           push_click(p);
  case 6:
    /* Kaydet (S) */
    return push_key(SDLK_S);
  case 7:
    printf("fx_save_ok life=%u vol=%.2f hud=(%d,%d)\n", s->fx.particle_life_ms,
           (double)s->fx.audio_volume, (int)s->fx.hud_h, (int)s->fx.hud_v);
    return s->opened;
  default:
    return false;
  }
}
