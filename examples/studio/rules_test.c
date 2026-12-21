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

bool studio_test_click(const Studio *s, Action action, int index) {
  MtVec2 point = {0};
  return find_hit(s, action, index, &point) && push_click(point);
}

bool studio_check_rules(Studio *s, int step, const char *wav_path) {
  MtVec2 p = {0};
  switch (step) {
  case 0:
    studio_import(s, wav_path);
    return studio_find(s, "assets/tone.wav") != NULL &&
           studio_test_click(s, FILTER, 6);
  case 1:
    return s->filter == 6 && s->app.selected == 6 &&
           studio_test_click(s, RULE_ADD_MOVE, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_AUDIO, 0) &&
           studio_test_click(s, RULE_ADD_TIMER_SCENE, 0);
  case 2:
    /* Alt sınırdan bir kez daha eksilt. */
    return s->studio_rule_count == 3 &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 2) &&
           studio_test_click(s, RULE_DECREASE, 2);
  case 3:
    if (s->studio_rules[0].speed != 1.0f ||
        s->studio_rules[2].interval_ms != 100)
      return false;
    for (int i = 0; i < 5; ++i)
      if (!studio_test_click(s, RULE_INCREASE, 0) ||
          !studio_test_click(s, RULE_INCREASE, 2))
        return false;
    return true;
  case 4:
    if (s->studio_rules[0].speed != 6.0f ||
        s->studio_rules[2].interval_ms != 600)
      return false;
    /* Temas hedefini Sandık (id=5) yap. */
    s->studio_rules[1].target_id = 5;
    return push_key(SDLK_SPACE) && studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_INCREASE, 2);
  case 5: {
    if (!s->app.playing || s->diag_count != 0 ||
        s->studio_rules[0].speed != 6.0f ||
        s->studio_rules[2].interval_ms != 600 ||
        find_hit(s, RULE_DECREASE, 0, &p) || find_hit(s, RULE_INCREASE, 2, &p))
      return false;
    mt_editor_preview_pause(&s->app.preview);
    const float x0 = s->app.preview.runtime.nodes[6].transform.translation.x;
    /* 50 adım sola git -> hareket, Sandık'a temasla ses ve 600 ms'de sahne
     * geçişi tetiklenmeli. */
    bool moved = false;
    for (int k = 0; k < 50; ++k) {
      studio_step_rules(s, UINT64_C(16666667), -1, 0);
      if (s->app.preview.runtime.nodes[6].transform.translation.x < x0 - 0.1f)
        moved = true;
    }
    if (!moved || s->rule_audio_fires < 1 || s->rule_scene_switches < 1 ||
        SDL_strcmp(s->switched_scene, "restart") != 0)
      return false;
    printf("rules_play audio_fires=%d scene_switches=%d\n", s->rule_audio_fires,
           s->rule_scene_switches);
    return push_key(SDLK_SPACE);
  }
  case 6:
    /* Şimdi hatalı kuralları ekle: kopuk bağlantı, geçersiz tür, 0 ms döngü. */
    if (s->app.playing)
      return false;
    s->studio_rule_count = 0;
    s->studio_rules[s->studio_rule_count++] =
        (StudioRule){.trigger = SR_TRIG_INPUT,
                     .effect = SR_ACT_MOVE,
                     .source_id = 9999,
                     .speed = 2.0f};
    s->studio_rules[s->studio_rule_count++] =
        (StudioRule){.trigger = 99, .effect = 88, .source_id = 7};
    s->studio_rules[s->studio_rule_count++] =
        (StudioRule){.trigger = SR_TRIG_TIMER,
                     .effect = SR_ACT_SWITCH_SCENE,
                     .source_id = 7,
                     .interval_ms = 0,
                     .payload = "restart"};
    return push_key(SDLK_SPACE);
  case 7: {
    /* 3 hatanın hepsi Tanı günlüğüne düştü ve editör donmadan yanıt veriyor. */
    if (!s->app.playing || s->diag_count != 3 || s->filter != 3)
      return false;
    bool has_broken = false, has_invalid = false, has_loop = false;
    for (int i = 0; i < s->diag_count; ++i) {
      if (SDL_strstr(s->diags[i].message, "Kopuk"))
        has_broken = true;
      if (SDL_strstr(s->diags[i].message, "Geçersiz"))
        has_invalid = true;
      if (SDL_strstr(s->diags[i].message, "döngü"))
        has_loop = true;
    }
    if (!has_broken || !has_invalid || !has_loop)
      return false;
    for (int k = 0; k < 10; ++k)
      studio_step_rules(s, UINT64_C(16666667), 1, 0);
    return push_key(SDLK_SPACE);
  }
  case 8:
    return !s->app.playing && find_hit(s, FILTER, 6, &p) && push_click(p);
  case 9:
    return s->filter == 6 && find_hit(s, RULE_CLEAR, 0, &p) && push_click(p);
  case 10:
    if (s->studio_rule_count != 0)
      return false;
    puts("rules_ok speed=6 timer_ms=600 diag_errors=3");
    return true;
  default:
    return false;
  }
}
