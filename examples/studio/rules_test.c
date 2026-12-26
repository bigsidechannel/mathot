#include "studio.h"
#include <math.h>
#include <stdio.h>

bool studio_check_rules(Studio *s, int step, const char *wav_path) {
  switch (step) {
  case 0: {
    size_t len = 0;
    void *wav = SDL_LoadFile(wav_path, &len);
    const bool copied = wav != NULL && SDL_SaveFile("tone2.wav", wav, len);
    SDL_free(wav);
    if (!copied)
      return false;
    studio_import(s, wav_path);
    studio_import(s, "tone2.wav");
    return studio_find(s, "assets/tone.wav") != NULL &&
           studio_find(s, "assets/tone2.wav") != NULL &&
           studio_test_click(s, FILTER, 6);
  }
  case 1:
    return s->filter == 6 && s->app.selected == 6 &&
           studio_test_click(s, RULE_ADD_MOVE, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_AUDIO, 0) &&
           studio_test_click(s, RULE_ADD_TIMER_SCENE, 0);
  case 2:
    /* Alt sınırdan bir kez daha eksilt ve satır 1'in sesini tone2.wav yap. */
    return s->studio_rule_count == 3 &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 2) &&
           studio_test_click(s, RULE_DECREASE, 2) &&
           studio_test_click(s, RULE_NEXT_AUDIO, 1);
  case 3:
    if (s->studio_rules[0].speed != 1.0f ||
        s->studio_rules[2].interval_ms != 100 ||
        SDL_strcmp(s->studio_rules[1].payload, "assets/tone2.wav") != 0)
      return false;
    for (int i = 0; i < 5; ++i)
      if (!studio_test_click(s, RULE_INCREASE, 0) ||
          !studio_test_click(s, RULE_INCREASE, 2))
        return false;
    /* Temas hedefini düğmeyle Sandık (id=5) yap (başlangıç id=6 -> 5 adım). */
    for (int i = 0; i < 5; ++i)
      if (!studio_test_click(s, RULE_NEXT_TARGET, 1))
        return false;
    return true;
  case 4:
    if (s->studio_rules[0].speed != 6.0f ||
        s->studio_rules[2].interval_ms != 600 ||
        s->studio_rules[1].target_id != 5 ||
        SDL_strcmp(s->studio_rules[1].payload, "assets/tone2.wav") != 0)
      return false;
    return studio_test_key(SDLK_SPACE) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_INCREASE, 2);
  case 5: {
    if (!s->app.playing || s->diag_count != 0 ||
        s->studio_rules[0].speed != 6.0f ||
        s->studio_rules[2].interval_ms != 600 ||
        studio_test_hit(s, RULE_DECREASE, 0, NULL) ||
        studio_test_hit(s, RULE_INCREASE, 2, NULL) ||
        studio_test_hit(s, RULE_NEXT_TARGET, 1, NULL) ||
        studio_test_hit(s, RULE_NEXT_AUDIO, 1, NULL) ||
        studio_test_hit(s, RULE_DELETE, 0, NULL))
      return false;
    mt_editor_preview_pause(&s->app.preview);
    const float x0 = s->app.preview.runtime.nodes[6].transform.translation.x;
    /* 50 adım sola git -> hareket, Sandık'a temasla tone2.wav sesi ve 600 ms'de
     * sahne geçişi tetiklenmeli. */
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
    return studio_test_key(SDLK_SPACE);
  }
  case 6:
    /* Durduruldu: satır 0'ı tek başına sil; kalan 2 satır korunmalı. */
    return !s->app.playing && s->studio_rule_count == 3 &&
           studio_test_click(s, RULE_DELETE, 0);
  case 7:
    if (s->studio_rule_count != 2 || !studio_dirty(s) ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[0].target_id != 5 ||
        SDL_strcmp(s->studio_rules[0].payload, "assets/tone2.wav") != 0 ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].interval_ms != 600)
      return false;
    /* Satır 1'i (zamanlayıcı) yukarı taşı. */
    return studio_test_click(s, RULE_MOVE_UP, 1);
  case 8:
    if (s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].trigger != SR_TRIG_COLLIDE)
      return false;
    /* Satır 0'ı (zamanlayıcı) aşağı taşı -> eski sıraya dönmeli. */
    return studio_test_click(s, RULE_MOVE_DOWN, 0);
  case 9:
    if (s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER)
      return false;
    /* Aşağı taşımayı geri al -> zamanlayıcı tekrar 0. satırda. */
    return studio_test_click(s, RULE_UNDO, 0);
  case 10:
    if (s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].trigger != SR_TRIG_COLLIDE)
      return false;
    /* Yukarı taşımayı geri al -> eski sıraya dönmeli. */
    return studio_test_click(s, RULE_UNDO, 0);
  case 11:
    if (s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER)
      return false;
    /* Silmeyi geri al -> 3 kural geri gelmeli. */
    return studio_test_click(s, RULE_UNDO, 0);
  case 12:
    if (s->studio_rule_count != 3 ||
        s->studio_rules[0].trigger != SR_TRIG_INPUT ||
        s->studio_rules[0].speed != 6.0f)
      return false;
    /* Tekrar satır 0'ı sil ve satır 1'i yukarı taşıyıp diske kaydet. */
    return studio_test_click(s, RULE_DELETE, 0);
  case 13:
    return s->studio_rule_count == 2 && studio_test_click(s, RULE_MOVE_UP, 1) &&
           studio_test_key(SDLK_S);
  case 14: {
    /* Kayıt sonrası diskten doğrudan oku ve sıralı 2 kuralı doğrula. */
    StudioRule saved[STUDIO_RULES_MAX] = {0};
    int count = 0;
    if (studio_dirty(s) ||
        studio_rules_load(saved, STUDIO_RULES_MAX, s->app.save_path, &count) !=
            1 ||
        count != 2 || saved[0].trigger != SR_TRIG_TIMER ||
        saved[0].interval_ms != 600 || saved[1].trigger != SR_TRIG_COLLIDE ||
        saved[1].target_id != 5 ||
        SDL_strcmp(saved[1].payload, "assets/tone2.wav") != 0)
      return false;
    /* Şimdi hatalı kuralları ekle: kopuk bağlantı, geçersiz tür, 0 ms döngü. */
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
    return studio_test_key(SDLK_SPACE);
  }
  case 15: {
    /* 3 hatanın hepsi Tanı günlüğüne düştü ve editör donmadan yanıt veriyor. */
    if (!s->app.playing || s->diag_count != 3 || s->filter != 3)
      return false;
    bool has_broken = false, has_invalid = false, has_loop = false;
    for (int i = 0; i < s->diag_count; ++i) {
      if (SDL_strstr(s->diags[i].message, "Broken"))
        has_broken = true;
      if (SDL_strstr(s->diags[i].message, "Invalid"))
        has_invalid = true;
      if (SDL_strstr(s->diags[i].message, "loop"))
        has_loop = true;
    }
    if (!has_broken || !has_invalid || !has_loop)
      return false;
    for (int k = 0; k < 10; ++k)
      studio_step_rules(s, UINT64_C(16666667), 1, 0);
    return studio_test_key(SDLK_SPACE);
  }
  case 16:
    return !s->app.playing && studio_test_click(s, BOTTOM_TAB, 0);
  case 17:
    return !s->show_log && studio_test_click(s, FILTER, 6);
  case 18:
    return s->filter == 6 && s->non_color_error_drawn &&
           s->studio_rules[0].source_id == 9999 &&
           studio_test_click(s, RULE_NEXT_SOURCE, 0);
  case 19:
    if (s->studio_rules[0].source_id == 9999 ||
        s->studio_rules[0].source_id == 0)
      return false;
    return studio_test_click(s, RULE_UNDO, 0);
  case 20:
    if (s->studio_rules[0].source_id != 9999)
      return false;
    return studio_test_click(s, RULE_CLEAR, 0);
  case 21:
    if (s->studio_rule_count != 0)
      return false;
    puts("rules_ok speed=6 timer_ms=600 target=5 audio=tone2.wav del=1 "
         "move_up=1 move_down=1 undo=1 diag_errors=3");
    return true;
  default:
    return false;
  }
}
