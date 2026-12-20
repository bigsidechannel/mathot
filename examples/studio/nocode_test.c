#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool run_playthrough(Studio *s, const char *tag) {
  MtEditorApp *a = &s->app;
  if (!a->playing || s->diag_count != 0 || a->preview.runtime.count != 2)
    return false;
  mt_editor_preview_pause(&a->preview);
  for (int k = 0; k < s->studio_rule_count; ++k) {
    s->studio_rules[k].elapsed_ns = 0;
    s->studio_rules[k].contact_latch = false;
  }
  const float x0 = a->preview.runtime.nodes[0].transform.translation.x;
  float max_x = x0;
  /* 60 sabit adım (1.0 s) sağa git:
   * - Oyuncu (-2.5) sağa hareket eder,
   * - Hedefe (0.0) ulaşınca WAV çalar + 10 puan alır,
   * - 800 ms sonunda 'restart' kuralıyla başlangıç konumuna (-2.5) döner! */
  for (int k = 0; k < 60; ++k) {
    if (!studio_project_step(s, UINT64_C(16666667), 1, 0))
      return false;
    const float cur_x = a->preview.runtime.nodes[0].transform.translation.x;
    if (cur_x > max_x)
      max_x = cur_x;
  }
  const float final_x = a->preview.runtime.nodes[0].transform.translation.x;
  if (!(max_x > -0.6f) || s->rule_audio_fires != 1 || a->preview_score != 10 ||
      s->rule_scene_switches != 1 || !(final_x < max_x - 0.5f))
    return false;
  printf("%s max_x=%.3f final_x=%.3f audio=%d score=%lld restarts=%d\n", tag,
         (double)max_x, (double)final_x, s->rule_audio_fires,
         (long long)a->preview_score, s->rule_scene_switches);
  return true;
}

/* build args: [0]=proj_dir [1]=red.png [2]=green.png [3]=tone.wav
 * play  args: [0]=proj_dir/project.mtproj */
bool studio_check_nocode(Studio *s, int step, char **args, bool play_only) {
  MtEditorApp *a = &s->app;
  if (play_only) {
    if (step == 0) {
      if (!studio_open_project(s, args[0]) || a->scene.count != 2 ||
          s->studio_rule_count != 4 || !studio_find(s, "assets/red.png") ||
          !studio_find(s, "assets/green.png") ||
          !studio_find(s, "assets/tone.wav"))
        return false;
      return push_key(SDLK_SPACE);
    }
    if (step == 1)
      return run_playthrough(s, "nocode_play") && push_key(SDLK_SPACE);
    return step == 2 && !a->playing;
  }

  if (step == 0) {
    if (!studio_new_project(s, args[0], "Kodsuz Örnek") || a->scene.count != 0)
      return false;
    studio_import(s, args[1]);
    studio_import(s, args[2]);
    studio_import(s, args[3]);
    if (!studio_find(s, "assets/red.png") ||
        !studio_find(s, "assets/green.png") ||
        !studio_find(s, "assets/tone.wav"))
      return false;
    MtEditorNode player = {
        .id = 1,
        .visible = true,
        .transform = {.scale = {1.0f, 1.0f}, .translation = {-2.5f, -0.5f}}};
    SDL_strlcpy(player.name, "Oyuncu", sizeof(player.name));
    SDL_strlcpy(player.asset, "assets/red.png", sizeof(player.asset));
    MtEditorNode goal = {
        .id = 2,
        .visible = true,
        .transform = {.scale = {1.0f, 1.0f}, .translation = {0.0f, -0.5f}}};
    SDL_strlcpy(goal.name, "Hedef", sizeof(goal.name));
    SDL_strlcpy(goal.asset, "assets/green.png", sizeof(goal.asset));
    if (mt_editor_scene_add(&a->scene, player) != MT_SUCCESS ||
        mt_editor_scene_add(&a->scene, goal) != MT_SUCCESS)
      return false;
    a->next_id = 3;
    a->selected = 0;
    /* Hedefin arkasında katı engel karosu (x=[1,2]) */
    s->tiles.col[4 * MT_EDITOR_TILE_COLS + 9] = 1;
    studio_tiles_sync(s);
    /* 4 kodsuz kural: hareket, temasla ses, temasla puan, 800ms yeniden başlat
     */
    s->studio_rule_count = 0;
    s->studio_rules[s->studio_rule_count++] =
        (StudioRule){.trigger = SR_TRIG_INPUT,
                     .effect = SR_ACT_MOVE,
                     .source_id = 1,
                     .speed = 4.0f};
    StudioRule r_aud = {.trigger = SR_TRIG_COLLIDE,
                        .effect = SR_ACT_PLAY_AUDIO,
                        .source_id = 1,
                        .target_id = 2};
    SDL_strlcpy(r_aud.payload, "assets/tone.wav", sizeof(r_aud.payload));
    s->studio_rules[s->studio_rule_count++] = r_aud;
    StudioRule r_rst = {.trigger = SR_TRIG_TIMER,
                        .effect = SR_ACT_SWITCH_SCENE,
                        .source_id = 1,
                        .interval_ms = 800};
    SDL_strlcpy(r_rst.payload, "restart", sizeof(r_rst.payload));
    s->studio_rules[s->studio_rule_count++] = r_rst;
    return studio_test_click(s, FILTER, 6);
  }
  if (step == 1)
    return s->filter == 6 && studio_test_click(s, RULE_ADD_COLLIDE_SCORE, 0);
  if (step == 2) {
    const StudioRule *score = &s->studio_rules[3];
    return s->studio_rule_count == 4 && score->trigger == SR_TRIG_COLLIDE &&
           score->effect == SR_ACT_ADD_SCORE && score->source_id == 1 &&
           score->target_id == 2 && a->rule_count == 0 && push_key(SDLK_S);
  }
  if (step == 3)
    return s->opened && !studio_dirty(s) && push_key(SDLK_SPACE);
  if (step == 4)
    return run_playthrough(s, "nocode_build") && push_key(SDLK_SPACE);
  return step == 5 && !a->playing;
}
