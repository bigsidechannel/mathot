#include "editor_internal.h"
#include "rule_authoring.h"
#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool is_rule_hit_action(Action a) {
  switch (a) {
  case RULE_ADD_MOVE:
  case RULE_ADD_COLLIDE_AUDIO:
  case RULE_ADD_COLLIDE_SCORE:
  case RULE_ADD_COLLIDE_COLLECT:
  case RULE_ADD_TIMER_SCENE:
  case RULE_CLEAR:
  case RULE_UNDO:
  case RULE_TRACE_TOGGLE:
  case RULE_DECREASE:
  case RULE_INCREASE:
  case RULE_NEXT_SOURCE:
  case RULE_NEXT_TARGET:
  case RULE_NEXT_AUDIO:
  case RULE_NEXT_SCENE:
  case RULE_DELETE:
  case RULE_MOVE_UP:
  case RULE_MOVE_DOWN:
  case RULE_ADD_SCRIPT:
  case RULE_TO_SCRIPT:
  case RULE_ADD_UNIFIED:
  case RULE_SELECT:
  case RULE_EDITOR_CLOSE:
  case RULE_EDIT_TRIGGER:
  case RULE_EDIT_COND_MODE:
  case RULE_EDIT_COND_VAR:
  case RULE_EDIT_COND_OP:
  case RULE_EDIT_COND_VAL:
  case RULE_EDIT_EFFECT:
  case RULE_EDIT_PAYLOAD:
  case RULE_FIX_TARGET:
    return true;
  default:
    return false;
  }
}

static bool rules_tab_ui_ok(const Studio *s) {
  if (s->ui_clipped_count != 0 || s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  MtRect rule_rects[64];
  int rn = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    const MtRect r = s->edit->hits[i].area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f)
      return false;
    if (!is_rule_hit_action(s->edit->hits[i].action))
      continue;
    for (int j = 0; j < rn; ++j)
      if (rects_overlap(r, rule_rects[j]))
        return false;
    if (rn < 64)
      rule_rects[rn++] = r;
  }
  return true;
}

static bool capture_rules_png(Studio *s, const char *path) {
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

bool studio_check_rules(Studio *s, int step, const char *wav_path, bool compact,
                        const char *shot_png) {
  static uint64_t score_prev_src = 0;
  static uint64_t score_prev_tgt = 0;

  switch (step) {
  case 0: {
    score_prev_src = 0;
    score_prev_tgt = 0;
    size_t len = 0;
    void *wav = SDL_LoadFile(wav_path, &len);
    const bool copied = wav != NULL && SDL_SaveFile("tone2.wav", wav, len);
    SDL_free(wav);
    if (!copied || s->studio_rule_count != 3)
      return false;
    s->studio_rule_count = 0;
    s->edit->rule_hist_count = 0;
    s->edit->saved_hash = studio_edit_hash(s);
    studio_import(s, wav_path);
    studio_import(s, "tone2.wav");
    return studio_find(s, "assets/tone.wav") != NULL &&
           studio_find(s, "assets/tone2.wav") != NULL &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES);
  }
  case 1:
    return s->filter == 6 && s->app.selected == 6 && rules_tab_ui_ok(s) &&
           studio_test_click(s, RULE_ADD_MOVE, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_AUDIO, 0) &&
           studio_test_click(s, RULE_ADD_TIMER_SCENE, 0);
  case 2:
    /* Alt sınırdan bir kez daha eksilt ve satır 1'in sesini tone2.wav yap. */
    return s->studio_rule_count == 3 && rules_tab_ui_ok(s) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_DECREASE, 2) &&
           studio_test_click(s, RULE_DECREASE, 2) &&
           studio_test_click(s, RULE_NEXT_AUDIO, 1);
  case 3:
    if (!rules_tab_ui_ok(s) || s->studio_rules[0].speed != 1.0f ||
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
    if (!rules_tab_ui_ok(s) || s->studio_rules[0].speed != 6.0f ||
        s->studio_rules[2].interval_ms != 600 ||
        s->studio_rules[1].target_id != 5 ||
        SDL_strcmp(s->studio_rules[1].payload, "assets/tone2.wav") != 0)
      return false;
    return studio_test_key(SDLK_SPACE) &&
           studio_test_click(s, RULE_DECREASE, 0) &&
           studio_test_click(s, RULE_INCREASE, 2);
  case 5: {
    if (!s->app.playing || s->edit->diag_count != 0 ||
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
    return !s->app.playing && s->studio_rule_count == 3 && rules_tab_ui_ok(s) &&
           studio_test_click(s, RULE_DELETE, 0);
  case 7:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 2 || !studio_dirty(s) ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[0].target_id != 5 ||
        SDL_strcmp(s->studio_rules[0].payload, "assets/tone2.wav") != 0 ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].interval_ms != 600)
      return false;
    /* Satır 1'i (zamanlayıcı) yukarı taşı. */
    return studio_test_click(s, RULE_MOVE_UP, 1);
  case 8:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].trigger != SR_TRIG_COLLIDE)
      return false;
    /* Satır 0'ı (zamanlayıcı) aşağı taşı -> eski sıraya dönmeli. */
    return studio_test_click(s, RULE_MOVE_DOWN, 0);
  case 9:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER)
      return false;
    /* Aşağı taşımayı geri al -> zamanlayıcı tekrar 0. satırda. */
    return studio_test_click(s, RULE_UNDO, 0);
  case 10:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].trigger != SR_TRIG_COLLIDE)
      return false;
    /* Yukarı taşımayı geri al -> eski sıraya dönmeli. */
    return studio_test_click(s, RULE_UNDO, 0);
  case 11:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 2 ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER)
      return false;
    /* Silmeyi geri al -> 3 kural geri gelmeli. */
    return studio_test_click(s, RULE_UNDO, 0);
  case 12:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 3 ||
        s->studio_rules[0].trigger != SR_TRIG_INPUT ||
        s->studio_rules[0].speed != 6.0f)
      return false;
    /* Tekrar satır 0'ı sil ve satır 1'i yukarı taşıyıp diske kaydet. */
    return studio_test_click(s, RULE_DELETE, 0);
  case 13:
    return s->studio_rule_count == 2 && rules_tab_ui_ok(s) &&
           studio_test_click(s, RULE_MOVE_UP, 1) && studio_test_key(SDLK_S);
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
    if (!s->app.playing || s->edit->diag_count != 3 || s->filter != 3)
      return false;
    bool has_broken = false, has_invalid = false, has_loop = false;
    for (int i = 0; i < s->edit->diag_count; ++i) {
      if (SDL_strstr(s->edit->diags[i].message, "Broken"))
        has_broken = true;
      if (SDL_strstr(s->edit->diags[i].message, "Invalid"))
        has_invalid = true;
      if (SDL_strstr(s->edit->diags[i].message, "loop"))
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
    return !s->show_log &&
           studio_test_click(s, BOTTOM_TAB, STUDIO_BOTTOM_TAB_RULES);
  case 18:
    return s->filter == 6 && rules_tab_ui_ok(s) && s->non_color_error_drawn &&
           s->studio_rules[0].source_id == 9999 &&
           studio_test_click(s, RULE_NEXT_SOURCE, 0);
  case 19:
    if (!rules_tab_ui_ok(s) || s->studio_rules[0].source_id == 9999 ||
        s->studio_rules[0].source_id == 0)
      return false;
    return studio_test_click(s, RULE_UNDO, 0);
  case 20:
    if (!rules_tab_ui_ok(s) || s->studio_rules[0].source_id != 9999)
      return false;
    return studio_test_click(s, RULE_CLEAR, 0);
  case 21:
    /* Tüm 4 kural türünü (+10 Score dahil) aynı anda gerçek UI ile ekle. */
    if (s->studio_rule_count != 0 || !rules_tab_ui_ok(s))
      return false;
    return studio_test_click(s, RULE_ADD_MOVE, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_AUDIO, 0) &&
           studio_test_click(s, RULE_ADD_COLLIDE_SCORE, 0) &&
           studio_test_click(s, RULE_ADD_TIMER_SCENE, 0);
  case 22: {
    /* 4 satır aynı anda görünür: Input/Move, Collide/Audio, Collide/+10 Score,
     * Timer/Scene. Kırpma 0, çakışma 0 ve tüm satır düğmeleri erişilebilir. */
    if (s->show_log || s->filter != 6 || s->studio_rule_count != 4 ||
        !rules_tab_ui_ok(s)) {
      fprintf(stderr,
              "rules step 22: compact=%d show_log=%d filter=%d count=%d "
              "clipped=%d\n",
              compact ? 1 : 0, s->show_log ? 1 : 0, s->filter,
              s->studio_rule_count, s->ui_clipped_count);
      return false;
    }
    const bool hits_present =
        studio_test_hit(s, RULE_NEXT_SOURCE, 0, NULL) &&
        studio_test_hit(s, RULE_DECREASE, 0, NULL) &&
        studio_test_hit(s, RULE_INCREASE, 0, NULL) &&
        studio_test_hit(s, RULE_MOVE_DOWN, 0, NULL) &&
        studio_test_hit(s, RULE_DELETE, 0, NULL) &&
        studio_test_hit(s, RULE_NEXT_SOURCE, 1, NULL) &&
        studio_test_hit(s, RULE_NEXT_TARGET, 1, NULL) &&
        studio_test_hit(s, RULE_NEXT_AUDIO, 1, NULL) &&
        studio_test_hit(s, RULE_MOVE_UP, 1, NULL) &&
        studio_test_hit(s, RULE_MOVE_DOWN, 1, NULL) &&
        studio_test_hit(s, RULE_DELETE, 1, NULL) &&
        studio_test_hit(s, RULE_NEXT_SOURCE, 2, NULL) &&
        studio_test_hit(s, RULE_NEXT_TARGET, 2, NULL) &&
        studio_test_hit(s, RULE_MOVE_UP, 2, NULL) &&
        studio_test_hit(s, RULE_MOVE_DOWN, 2, NULL) &&
        studio_test_hit(s, RULE_DELETE, 2, NULL) &&
        studio_test_hit(s, RULE_NEXT_SCENE, 3, NULL) &&
        studio_test_hit(s, RULE_DECREASE, 3, NULL) &&
        studio_test_hit(s, RULE_INCREASE, 3, NULL) &&
        studio_test_hit(s, RULE_MOVE_UP, 3, NULL) &&
        studio_test_hit(s, RULE_DELETE, 3, NULL) &&
        studio_test_hit(s, RULE_ADD_COLLIDE_COLLECT, 0, NULL);
    if (!hits_present)
      return false;
    if (!capture_rules_png(s, shot_png))
      return false;
    score_prev_src = s->studio_rules[2].source_id;
    score_prev_tgt = s->studio_rules[2].target_id;
    return studio_test_click(s, RULE_NEXT_TARGET, 2) &&
           studio_test_click(s, RULE_NEXT_SOURCE, 2);
  }
  case 23:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 4 ||
        s->studio_rules[2].effect != SR_ACT_ADD_SCORE ||
        s->studio_rules[2].source_id == score_prev_src ||
        s->studio_rules[2].target_id == score_prev_tgt)
      return false;
    return studio_test_click(s, RULE_MOVE_UP, 2);
  case 24:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 4 ||
        s->studio_rules[1].effect != SR_ACT_ADD_SCORE)
      return false;
    return studio_test_click(s, RULE_CLEAR, 0);
  case 25:
    if (s->studio_rule_count != 0 || !rules_tab_ui_ok(s))
      return false;
    return studio_test_click(s, RULE_ADD_COLLIDE_COLLECT, 0);
  case 26:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 1 ||
        s->studio_rules[0].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[0].effect != SR_ACT_COLLECT ||
        !studio_test_hit(s, RULE_NEXT_SOURCE, 0, NULL) ||
        !studio_test_hit(s, RULE_NEXT_TARGET, 0, NULL) ||
        !studio_test_hit(s, RULE_DELETE, 0, NULL))
      return false;
    /* Verify Inspector MT_ECMD_ADD_RULE and Drawer +If share the unified v3
     * MtRuleEntry store and round-trip cleanly without touching app.rules. */
    editor_command(s, MT_ECMD_ADD_RULE);
    if (s->app.rule_count != 0U || s->studio_rule_count != 2 ||
        s->studio_rules[1].trigger != SR_TRIG_TIMER ||
        s->studio_rules[1].effect != SR_ACT_ADD_SCORE ||
        s->studio_rules[1].interval_ms != 250U || !s->edit->rule_editor_open ||
        s->edit->selected_rule != 1)
      return false;
    editor_add_contact_rule(s, SR_ACT_IF_VAR_SCENE);
    if (s->studio_rule_count != 3 ||
        s->studio_rules[2].trigger != SR_TRIG_COLLIDE ||
        s->studio_rules[2].effect != SR_ACT_SWITCH_SCENE ||
        s->studio_rules[2].condition.kind != MT_RULE_COND_VAR ||
        s->studio_rules[2].condition.op != MT_RULE_CMP_GE ||
        s->studio_rules[2].condition.int_value != 1 ||
        SDL_strcmp(s->studio_rules[2].condition.var_name, "keys") != 0 ||
        SDL_strcmp(s->studio_rules[2].payload, "restart") != 0)
      return false;
    {
      const char *v3_sc = "mathot_d154_rules_v3_tmp.mtscene";
      const char *v3_rf = "mathot_d154_rules_v3_tmp.mtscene.rules";
      StudioRule reloaded[STUDIO_RULES_MAX] = {0};
      int rcnt = 0;
      const bool saved =
          studio_rules_save(s->studio_rules, s->studio_rule_count, v3_sc) &&
          studio_rules_load(reloaded, STUDIO_RULES_MAX, v3_sc, &rcnt) == 1 &&
          rcnt == 3 && reloaded[2].condition.kind == MT_RULE_COND_VAR &&
          reloaded[2].condition.int_value == 1 &&
          SDL_strcmp(reloaded[2].condition.var_name, "keys") == 0;
      remove(v3_rf);
      if (!saved)
        return false;
    }
    return studio_test_click(s, RULE_CLEAR, 0);
  case 27:
    if (s->studio_rule_count != 0 || !rules_tab_ui_ok(s) ||
        s->edit->rule_editor_open)
      return false;
    /* D17.7: Single Add Rule flow opens unified Event/Condition/Action bar. */
    return studio_test_click(s, RULE_ADD_UNIFIED, 0);
  case 28:
    if (!rules_tab_ui_ok(s) || s->studio_rule_count != 1 ||
        !s->edit->rule_editor_drawn || s->edit->selected_rule != 0 ||
        !studio_test_hit(s, RULE_EDIT_TRIGGER, 0, NULL) ||
        !studio_test_hit(s, RULE_EDIT_COND_MODE, 0, NULL) ||
        !studio_test_hit(s, RULE_EDIT_EFFECT, 0, NULL) ||
        !studio_test_hit(s, RULE_EDITOR_CLOSE, 0, NULL))
      return false;
    /* Timer -> Var Changed (automatically enables variable condition). */
    return studio_test_click(s, RULE_EDIT_TRIGGER, 0);
  case 29:
    if (!rules_tab_ui_ok(s) ||
        s->studio_rules[0].trigger != SR_TRIG_VAR_CHANGED ||
        s->studio_rules[0].condition.kind != MT_RULE_COND_VAR ||
        !studio_test_hit(s, RULE_EDIT_COND_VAR, 0, NULL) ||
        !studio_test_hit(s, RULE_EDIT_COND_OP, 0, NULL) ||
        !studio_test_hit(s, RULE_EDIT_COND_VAL, 0, NULL))
      return false;
    /* Edit condition op/value and effect via inline editor buttons. */
    return studio_test_click(s, RULE_EDIT_COND_OP, 0) &&
           studio_test_click(s, RULE_EDIT_COND_VAL, 0) &&
           studio_test_click(s, RULE_EDIT_EFFECT, 0);
  case 30: {
    if (!rules_tab_ui_ok(s) || s->studio_rules[0].effect == SR_ACT_ADD_SCORE)
      return false;
    /* Inject a deleted variable target and verify non-color visual+text error
     * marking on the next frame without corrupting serialization. */
    editor_rule_hist_push(s);
    s->studio_rules[0].condition.var_id = 9999U;
    SDL_strlcpy(s->studio_rules[0].condition.var_name, "ghost_var",
                sizeof(s->studio_rules[0].condition.var_name));
    editor_record(s);
    const char *bad_sc = "mathot_d177_bad_target_tmp.mtscene";
    const char *bad_rf = "mathot_d177_bad_target_tmp.mtscene.rules";
    StudioRule saved[STUDIO_RULES_MAX] = {0};
    int rcnt = 0;
    const bool save_ok =
        studio_rules_save(s->studio_rules, s->studio_rule_count, bad_sc) &&
        studio_rules_load(saved, STUDIO_RULES_MAX, bad_sc, &rcnt) == 1 &&
        rcnt == 1 && saved[0].condition.var_id == 9999U;
    remove(bad_rf);
    return save_ok;
  }
  case 31:
    if (!rules_tab_ui_ok(s) || !s->non_color_error_drawn ||
        s->edit->rule_invalid_count < 1 ||
        !studio_test_hit(s, RULE_FIX_TARGET, 0, NULL))
      return false;
    return studio_test_click(s, RULE_FIX_TARGET, 0);
  case 32: {
    if (!rules_tab_ui_ok(s) || s->edit->rule_invalid_count != 0 ||
        s->studio_rules[0].condition.var_id == 9999U)
      return false;
    /* Single-step Ctrl+Z undoes Fix, Ctrl+Y redoes Fix, then Delete -> Ctrl+Z
     * -> Ctrl+Y round-trips cleanly. */
    const uint64_t fixed_var_id = s->studio_rules[0].condition.var_id;
    if (!editor_key(s, SDLK_Z, SDL_KMOD_CTRL) ||
        s->studio_rules[0].condition.var_id != 9999U)
      return false;
    if (!editor_key(s, SDLK_Y, SDL_KMOD_CTRL) ||
        s->studio_rules[0].condition.var_id != fixed_var_id)
      return false;
    editor_delete_rule(s, 0);
    if (s->studio_rule_count != 0)
      return false;
    if (!editor_key(s, SDLK_Z, SDL_KMOD_CTRL) || s->studio_rule_count != 1 ||
        s->studio_rules[0].condition.var_id != fixed_var_id)
      return false;
    if (!editor_key(s, SDLK_Y, SDL_KMOD_CTRL) || s->studio_rule_count != 0)
      return false;
    return true;
  }
  case 33:
    if (s->studio_rule_count != 0 || !rules_tab_ui_ok(s))
      return false;
    puts("rules_ok speed=6 timer_ms=600 target=5 audio=tone2.wav del=1 "
         "move_up=1 move_down=1 undo=1 diag_errors=3");
    printf("rules_ui_ok compact=%d size=%ux%u all_types=4 score_row=1 "
           "overlap=0 clipped=%d\n",
           compact ? 1 : 0, s->app.width, s->app.height, s->ui_clipped_count);
    printf("rules_authoring_d177_ok compact=%d unified_editor=1 "
           "invalid_diag=1 save_preserved=1 fix_target=1 undo_redo=1 "
           "clipped=%d\n",
           compact ? 1 : 0, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}
