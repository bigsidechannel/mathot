#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool send_mod_key(SDL_Keycode code, SDL_Keymod mod) {
  SDL_Event ev = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .mod = mod}};
  return SDL_PushEvent(&ev);
}

bool studio_check_multi_ops(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 2 ||
          SDL_strcmp(s->app.scene.nodes[0].name, "Kilitli") != 0 ||
          s->app.scene.nodes[0].parent_id != 0 ||
          fabsf(s->app.scene.nodes[0].transform.translation.x - 2.0f) > 0.01f ||
          SDL_strcmp(s->app.scene.nodes[1].name, "Gizli") != 0 ||
          s->app.scene.nodes[1].visible)
        return false;
      puts("multi_ops_reopen_ok count=2");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0: {
    if (!studio_new_project(s, args[0], "CokluIslem"))
      return false;
    s->app.grid_snap = false;
    MtEditorNode nodes[4] = {
        {.id = 1,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 2,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {1.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 3,
         .parent_id = 1,
         .visible = true,
         .transform = {.translation = {2.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 4,
         .parent_id = 0,
         .visible = false,
         .transform = {.translation = {3.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
    };
    const char *names[4] = {"A", "B", "Kilitli", "Gizli"};
    for (int i = 0; i < 4; ++i) {
      SDL_strlcpy(nodes[i].name, names[i], sizeof(nodes[i].name));
      SDL_strlcpy(nodes[i].asset, "sprites/player.png", sizeof(nodes[i].asset));
      if (mt_editor_scene_add(&s->app.scene, nodes[i]) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 5;
    s->app.selected = 0;
    studio_set_locked(s, 3, true);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS)
      return false;
    return send_mod_key(SDLK_A, SDL_KMOD_CTRL);
  }
  case 1:
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2) || studio_is_selected(s, 3) ||
        studio_is_selected(s, 4))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 2:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.25f) > 0.01f ||
        fabsf(s->app.scene.nodes[2].transform.translation.x - 2.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[3].transform.translation.x - 3.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.25f) > 0.01f)
      return false;
    SDL_SetModState(SDL_KMOD_SHIFT);
    return studio_test_click(s, SELECT, 1);
  case 5:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->multi_sel_count != 1 || !studio_is_selected(s, 1) ||
        studio_is_selected(s, 2))
      return false;
    SDL_SetModState(SDL_KMOD_SHIFT);
    return studio_test_click(s, SELECT, 1);
  case 6:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2))
      return false;
    return studio_test_key(SDLK_H);
  case 7:
    if (s->app.scene.nodes[0].visible || s->app.scene.nodes[1].visible ||
        !s->app.scene.nodes[2].visible)
      return false;
    return studio_test_key(SDLK_Z);
  case 8:
    if (!s->app.scene.nodes[0].visible || !s->app.scene.nodes[1].visible)
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 9:
    if (!studio_is_locked(s, 1) || !studio_is_locked(s, 2) ||
        s->multi_sel_count != 0)
      return false;
    studio_set_locked(s, 1, false);
    studio_set_locked(s, 2, false);
    return send_mod_key(SDLK_A, SDL_KMOD_CTRL);
  case 10:
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2))
      return false;
    return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_DELETE);
  case 11:
    if (!s->app.playing || s->app.scene.count != 4)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 12:
    if (s->app.playing || s->app.scene.count != 4 || s->multi_sel_count != 2)
      return false;
    return studio_test_key(SDLK_DELETE);
  case 13:
    if (s->app.scene.count != 2 || s->app.scene.nodes[0].id != 3 ||
        s->app.scene.nodes[0].parent_id != 0 || s->app.scene.nodes[1].id != 4)
      return false;
    return studio_test_key(SDLK_Z);
  case 14:
    if (s->app.scene.count != 4 || s->app.scene.nodes[2].parent_id != 1 ||
        fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Y) && studio_test_key(SDLK_S);
  case 15:
    if (studio_dirty(s) || s->app.scene.count != 2 ||
        s->app.scene.nodes[0].id != 3 || s->app.scene.nodes[0].parent_id != 0)
      return false;
    puts("multi_ops_ok sel=2 move=1 hide=2 lock=2 play_guard=1 del=2 undo=1 "
         "redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_marquee_align(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 4)
        return false;
      const MtEditorNode *n = s->app.scene.nodes;
      if (fabsf(n[0].transform.translation.x - n[1].transform.translation.x) >
              0.02f ||
          fabsf(n[0].transform.translation.y - n[1].transform.translation.y) >
              0.02f ||
          fabsf(n[2].transform.translation.x - 2.5f) > 0.02f)
        return false;
      puts("marquee_align_reopen_ok aligned=1 locked_intact=1");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0: {
    if (!studio_new_project(s, args[0], "KutuHizala"))
      return false;
    s->app.grid_snap = false;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = 100.0f;
    MtEditorNode nodes[4] = {
        {.id = 1,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {-1.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 2,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {0.5f, 1.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 3,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {2.5f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 4,
         .parent_id = 0,
         .visible = false,
         .transform = {.translation = {0.0f, 0.5f}, .scale = {1.0f, 1.0f}}},
    };
    const char *names[4] = {"A", "B", "Kilitli", "Gizli"};
    for (int i = 0; i < 4; ++i) {
      SDL_strlcpy(nodes[i].name, names[i], sizeof(nodes[i].name));
      SDL_strlcpy(nodes[i].asset, "sprites/player.png", sizeof(nodes[i].asset));
      if (mt_editor_scene_add(&s->app.scene, nodes[i]) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 5;
    s->app.selected = SIZE_MAX;
    studio_set_locked(s, 3, true);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS)
      return false;
    MtVec2 p0 = {0}, p1 = {0};
    if (!studio_test_world_point(s, (MtVec2){-2.0f, 2.0f}, &p0) ||
        !studio_test_world_point(s, (MtVec2){3.0f, -1.0f}, &p1))
      return false;
    return studio_test_drag(p0, p1, SDL_BUTTON_LEFT);
  }
  case 1: {
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2) || studio_is_selected(s, 3) ||
        studio_is_selected(s, 4))
      return false;
    MtVec2 a0 = {0}, a1 = {0};
    if (!studio_test_world_point(s, (MtVec2){-1.0f, 0.0f}, &a0) ||
        !studio_test_world_point(s, (MtVec2){-0.5f, 0.0f}, &a1))
      return false;
    return studio_test_drag(a0, a1, SDL_BUTTON_LEFT);
  }
  case 2:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[2].transform.translation.x - 2.5f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 1.0f) > 0.02f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 0.5f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_R, SDL_KMOD_ALT);
  case 5:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 1.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[2].transform.translation.x - 2.5f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 6:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_H, SDL_KMOD_ALT);
  case 7:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 0.25f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Z);
  case 8:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_B, SDL_KMOD_ALT);
  case 9:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 0.0f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Z);
  case 10:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_V, SDL_KMOD_ALT);
  case 11:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 0.5f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Z);
  case 12:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_ALT);
  case 13:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x -
              s->app.scene.nodes[1].transform.translation.x) > 0.02f)
      return false;
    return send_mod_key(SDLK_T, SDL_KMOD_ALT);
  case 14:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y -
              s->app.scene.nodes[1].transform.translation.y) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 15:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 1.0f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Y);
  case 16:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y -
              s->app.scene.nodes[1].transform.translation.y) > 0.02f)
      return false;
    return studio_test_key(SDLK_S);
  case 17:
    if (studio_dirty(s))
      return false;
    puts("marquee_align_ok box=2 drag=2 align_l=1 align_t=1 align_r=1 "
         "align_b=1 align_h=1 align_v=1 undo=1 redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_lock_node(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 1 || studio_dirty(s) ||
          !studio_is_locked(s, s->app.scene.nodes[0].id))
        return false;
      s->app.selected = 0;
      return studio_test_key(SDLK_DELETE) &&
             send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT) &&
             send_mod_key(SDLK_R, SDL_KMOD_CTRL);
    }
    if (step == 1) {
      if (s->app.scene.count != 1 ||
          !studio_is_locked(s, s->app.scene.nodes[0].id) ||
          fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) >
              0.01f ||
          fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f)
        return false;
      puts("lock_node_reopen_ok locked=1 guard=1");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0:
    if (!studio_new_project(s, args[0], "Kilit"))
      return false;
    s->app.grid_snap = false;
    return studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1)
      return false;
    return studio_test_key(SDLK_S);
  case 2:
    if (studio_dirty(s))
      return false;
    return studio_test_click(s, LOCK_NODE, 0);
  case 3:
    if (!studio_is_locked(s, s->app.scene.nodes[0].id) || !studio_dirty(s))
      return false;
    return studio_test_key(SDLK_DELETE) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT) &&
           send_mod_key(SDLK_R, SDL_KMOD_CTRL) && studio_test_key(SDLK_0);
  case 4:
    if (s->app.scene.count != 1 ||
        fabsf(s->app.scene.nodes[0].transform.translation.x) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f)
      return false;
    return studio_test_key(SDLK_SPACE) && send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 5:
    if (!s->app.playing || !studio_is_locked(s, s->app.scene.nodes[0].id))
      return false;
    return studio_test_key(SDLK_SPACE);
  case 6:
    if (s->app.playing || !studio_is_locked(s, s->app.scene.nodes[0].id))
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 7:
    if (studio_is_locked(s, s->app.scene.nodes[0].id) || studio_dirty(s))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 8:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f)
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 9: {
    if (!studio_is_locked(s, s->app.scene.nodes[0].id) || !studio_dirty(s))
      return false;
    char ldir[1100];
    SDL_snprintf(ldir, sizeof(ldir), "%s.layers", s->scene_path);
    if (!SDL_CreateDirectory(ldir))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 10: {
    if (!studio_dirty(s))
      return false;
    char ldir[1100];
    SDL_snprintf(ldir, sizeof(ldir), "%s.layers", s->scene_path);
    if (!SDL_RemovePath(ldir))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 11:
    if (studio_dirty(s) || !studio_is_locked(s, s->app.scene.nodes[0].id))
      return false;
    puts("lock_node_ok locked=1 guard_del=1 guard_move=1 guard_rot=1 "
         "play_guard=1 unlocked_move=1 dirty=1 atomic=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_perf_hud(Studio *s, int step) {
  switch (step) {
  case 0:
    if (s->show_perf_hud || s->perf_hud_drawn)
      return false;
    return studio_test_key(SDLK_F1);
  case 1:
    if (!s->show_perf_hud || !s->perf_hud_drawn || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_SPACE);
  case 2:
    if (!s->app.playing || !s->show_perf_hud || !s->perf_hud_drawn)
      return false;
    return studio_test_key(SDLK_F1);
  case 3:
    if (!s->app.playing || s->show_perf_hud || s->perf_hud_drawn)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 4:
    if (s->app.playing || s->show_perf_hud || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_F1);
  case 5:
    if (!s->show_perf_hud || !s->perf_hud_drawn || studio_dirty(s))
      return false;
    puts("perf_hud_ok toggle=1 play=1 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_rule_trace_ui(Studio *s, int step) {
  static float off_x = 0.0f;
  static int64_t off_score = 0;
  static uint64_t hash_before = 0;
  static uint64_t step_before = 0;
  switch (step) {
  case 0:
    if (s->rule_trace_enabled || s->rule_trace_drawn || s->app.scene.count < 1)
      return false;
    s->studio_rule_count = 2;
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                      .effect = SR_ACT_MOVE,
                                      .source_id = s->app.scene.nodes[0].id,
                                      .speed = 4.0f};
    s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_ADD_SCORE,
                                      .interval_ms = 50};
    hash_before = studio_edit_hash(s);
    return studio_test_key(SDLK_F4);
  case 1:
    if (!s->rule_trace_enabled || !s->rule_trace_drawn ||
        studio_edit_hash(s) != hash_before)
      return false;
    return studio_test_key(SDLK_F4);
  case 2:
    if (s->rule_trace_enabled || s->rule_trace_drawn)
      return false;
    return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_P);
  case 3:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PAUSED)
      return false;
    for (int k = 0; k < 4; ++k) {
      if (!studio_project_step(s, STUDIO_TICK_NS, 1, 0))
        return false;
    }
    off_x = s->app.preview.runtime.nodes[0].transform.translation.x;
    off_score = s->app.preview_score;
    if (off_score != 10 || s->rule_trace_total != 0)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 4:
    if (s->app.playing)
      return false;
    return studio_test_key(SDLK_F4) && studio_test_key(SDLK_SPACE) &&
           studio_test_key(SDLK_P);
  case 5: {
    if (!s->app.playing || !s->rule_trace_enabled || !s->rule_trace_drawn)
      return false;
    for (int k = 0; k < 4; ++k) {
      if (!studio_project_step(s, STUDIO_TICK_NS, 1, 0))
        return false;
    }
    const float on_x = s->app.preview.runtime.nodes[0].transform.translation.x;
    if (fabsf(on_x - off_x) > 1e-6f || s->app.preview_score != off_score)
      return false;
    bool has_move = false, has_score = false;
    for (int i = 0; i < s->rule_trace_count; ++i) {
      if (SDL_strstr(s->rule_trace[i].text, "#1 x:"))
        has_move = true;
      if (SDL_strstr(s->rule_trace[i].text, "#2 score:0->10"))
        has_score = true;
    }
    if (!has_move || !has_score)
      return false;
    step_before = s->rule_trace_step;
    return studio_test_key(SDLK_PERIOD);
  }
  case 6:
    if (s->rule_trace_step != step_before + 1)
      return false;
    return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_F4);
  case 7:
    if (s->app.playing || s->rule_trace_enabled || s->rule_trace_drawn ||
        studio_edit_hash(s) != hash_before)
      return false;
    puts("rule_trace_ui_ok parity=1 move=1 score=1 step=1 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_prefab_ui(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    switch (step) {
    case 0:
      if (s->app.scene.count != 3 || s->prefab_ref_count != 2 ||
          fabsf(s->app.scene.nodes[1].transform.scale.x - 1.8f) > 0.02f ||
          fabsf(s->app.scene.nodes[1].transform.scale.y - 1.2f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f ||
          (s->prefab_refs[1].override_mask & PREFAB_OVR_SCALE) == 0)
        return false;
      s->app.selected = 0;
      s->app.scene.nodes[0].transform.scale = (MtVec2){2.4f, 1.6f};
      return studio_test_click(s, PREFAB_SAVE, 0);
    case 1:
      return studio_test_click(s, PREFAB_SYNC, 0);
    case 2:
      if (fabsf(s->app.scene.nodes[1].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[1].transform.scale.y - 1.6f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_key(SDLK_Z);
    case 3:
      if (fabsf(s->app.scene.nodes[1].transform.scale.x - 1.8f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_key(SDLK_Y);
    case 4:
      if (fabsf(s->app.scene.nodes[1].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      s->app.selected = 2;
      return true;
    case 5:
      return studio_test_click(s, PREFAB_RESET, 0);
    case 6:
      if (fabsf(s->app.scene.nodes[2].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.y - 1.6f) > 0.02f ||
          s->prefab_refs[1].override_mask != 0)
        return false;
      return studio_test_key(SDLK_Z);
    case 7:
      if (fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_click(s, PREFAB_DETACH, 0);
    case 8:
      if (s->prefab_ref_count != 1 || !studio_dirty(s))
        return false;
      return studio_test_click(s, PREFAB_SYNC, 0) && studio_test_key(SDLK_S);
    case 9:
      if (studio_dirty(s) ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_click(s, SCENE_NEXT, 0);
    case 10:
      if (s->app.scene.count != 1 || s->prefab_ref_count != 1 ||
          fabsf(s->app.scene.nodes[0].transform.scale.x - 1.8f) > 0.02f)
        return false;
      return studio_test_click(s, PREFAB_SYNC, 0);
    case 11: {
      if (fabsf(s->app.scene.nodes[0].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[0].transform.scale.y - 1.6f) > 0.02f)
        return false;
      char full[1200];
      if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                       s->prefab_refs[0].prefab_path) >= (int)sizeof(full) ||
          !SDL_RemovePath(full))
        return false;
      s->app.selected = SIZE_MAX;
      return studio_test_click(s, PREFAB_SYNC, 0);
    }
    case 12:
      if (s->filter != 3 || s->edit->diag_count <= 0 ||
          s->edit->diags[s->edit->diag_count - 1].node_id !=
              s->app.scene.nodes[0].id ||
          SDL_strstr(s->edit->diags[s->edit->diag_count - 1].message,
                     "Broken prefab:") == NULL)
        return false;
      return studio_test_click(s, DIAG_JUMP, s->edit->diag_count - 1);
    case 13:
      if (s->app.selected != 0)
        return false;
      puts("prefab_ui_reopen_ok count=3 refs=1 synced=2.40 kept=1.00 undo=1 "
           "redo=1 reset=2.40 detach=1 s2_sync=2.40 broken_jump=1");
      fflush(stdout);
      return true;
    default:
      return false;
    }
  }
  switch (step) {
  case 0:
    if (!studio_new_project(s, args[0], "PrefabUI"))
      return false;
    return studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1)
      return false;
    s->app.scene.nodes[0].transform.scale = (MtVec2){1.8f, 1.2f};
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
    return studio_test_click(s, PREFAB_SAVE, 0);
  case 2:
    if (!s->edit->last_prefab_path[0])
      return false;
    return studio_test_click(s, PREFAB_PLACE, 0);
  case 3:
    if (s->app.scene.count != 2 || s->prefab_ref_count != 1)
      return false;
    return studio_test_click(s, PREFAB_PLACE, 0);
  case 4:
    if (s->app.scene.count != 3 || s->prefab_ref_count != 2 ||
        fabsf(s->app.scene.nodes[1].transform.scale.x - 1.8f) > 0.02f ||
        fabsf(s->app.scene.nodes[2].transform.scale.x - 1.8f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 5:
    if (s->app.scene.count != 2)
      return false;
    return studio_test_key(SDLK_Y);
  case 6:
    if (s->app.scene.count != 3)
      return false;
    s->app.selected = 2;
    return studio_test_key(SDLK_0);
  case 7:
    if (fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f ||
        (s->prefab_refs[1].override_mask & PREFAB_OVR_SCALE) == 0)
      return false;
    return studio_test_key(SDLK_SPACE) &&
           send_mod_key(SDLK_P, SDL_KMOD_CTRL | SDL_KMOD_SHIFT) &&
           send_mod_key(SDLK_U, SDL_KMOD_CTRL | SDL_KMOD_SHIFT);
  case 8:
    if (!s->app.playing || s->app.scene.count != 3)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 9: {
    if (s->app.playing)
      return false;
    /* .prefabs yazımını dizinle engelle -> atomik geri alma doğrulanır */
    char block[1120];
    if (SDL_snprintf(block, sizeof(block), "%s.prefabs", s->scene_path) >=
            (int)sizeof(block) ||
        !SDL_CreateDirectory(block))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 10: {
    if (!studio_dirty(s))
      return false;
    MtEditorScene disk = {0};
    mt_editor_scene_init(&disk);
    const bool intact =
        mt_editor_scene_load(s->scene_path, &disk) == MT_SUCCESS &&
        disk.count == 0;
    mt_editor_scene_free(&disk);
    if (!intact)
      return false;
    char block[1120];
    if (SDL_snprintf(block, sizeof(block), "%s.prefabs", s->scene_path) >=
            (int)sizeof(block) ||
        !SDL_RemovePath(block))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 11:
    if (studio_dirty(s) || s->app.scene.count != 3 || s->prefab_ref_count != 2)
      return false;
    return studio_test_click(s, SCENE_NEW, 0);
  case 12:
    if (s->app.scene.count != 0 || s->prefab_ref_count != 0 ||
        !s->edit->last_prefab_path[0])
      return false;
    return studio_test_click(s, PREFAB_PLACE, 0);
  case 13:
    if (s->app.scene.count != 1 || s->prefab_ref_count != 1 ||
        fabsf(s->app.scene.nodes[0].transform.scale.x - 1.8f) > 0.02f)
      return false;
    return studio_test_key(SDLK_S);
  case 14:
    if (studio_dirty(s) || s->app.scene.count != 1 || s->prefab_ref_count != 1)
      return false;
    puts("prefab_ui_ok saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 "
         "redo=1 atomic=1 s2=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_overlap_pick(Studio *s, int step) {
  MtVec2 pt = {0};
  switch (step) {
  case 0: {
    mt_editor_scene_free(&s->app.scene);
    mt_editor_scene_init(&s->app.scene);
    const char *names[4] = {"KatA", "KatB", "KatC", "Gizli"};
    for (int i = 0; i < 4; ++i) {
      MtEditorNode n = {.id = (uint64_t)(i + 1),
                        .visible = i < 3,
                        .transform = {.scale = {1.5f, 1.5f}}};
      SDL_strlcpy(n.name, names[i], sizeof(n.name));
      SDL_strlcpy(n.asset, "builtin:robot", sizeof(n.asset));
      if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 5;
    s->app.selected = SIZE_MAX;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = 100.0f;
    s->overlap_cursor = 0;
    studio_sel_clear(s);
    s->edit->saved_hash = studio_edit_hash(s);
    return true;
  }
  case 1:
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 2:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 0 || s->app.dragging || studio_dirty(s))
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 3:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 1 || s->app.dragging || studio_dirty(s))
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 4:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 2 || s->app.dragging || studio_dirty(s))
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 5:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 0 || s->app.dragging || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_SPACE);
  case 6:
    if (!s->app.playing)
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 7:
    SDL_SetModState(SDL_KMOD_NONE);
    if (!s->app.playing || s->app.selected != 0)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 8:
    if (s->app.playing || s->app.selected != 0)
      return false;
    if (!studio_test_world_point(s, (MtVec2){3.5f, 2.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 9:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != SIZE_MAX || s->multi_sel_count != 0 ||
        studio_dirty(s))
      return false;
    puts("overlap_pick_ok cycle=1,2,3,1 hidden_skip=1 play_guard=1 "
         "empty_clear=1 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_grid_step(Studio *s, int step) {
  switch (step) {
  case 0:
    if (fabsf(s->app.grid_size - 0.5f) > 0.01f)
      return false;
    mt_editor_scene_free(&s->app.scene);
    mt_editor_scene_init(&s->app.scene);
    s->app.next_id = 1;
    s->app.selected = SIZE_MAX;
    s->app.grid_snap = true;
    studio_sel_clear(s);
    if (mt_editor_scene_add(
            &s->app.scene,
            (MtEditorNode){.id = 1,
                           .visible = true,
                           .name = "Kutu",
                           .asset = "builtin:robot",
                           .transform = {.scale = {1.0f, 1.0f}}}) != MT_SUCCESS)
      return false;
    s->app.selected = 0;
    studio_sel_toggle(s, 1);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;
    s->edit->saved_hash = studio_edit_hash(s);
    return studio_test_key(SDLK_RIGHTBRACKET);
  case 1:
    if (fabsf(s->app.grid_size - 1.0f) > 0.01f || studio_dirty(s))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 2:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 1.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x) > 0.01f ||
        studio_dirty(s))
      return false;
    return studio_test_key(SDLK_RIGHTBRACKET) &&
           studio_test_key(SDLK_RIGHTBRACKET);
  case 4:
    if (fabsf(s->app.grid_size - 2.0f) > 0.01f || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET);
  case 5:
    if (fabsf(s->app.grid_size - 0.25f) > 0.01f || studio_dirty(s))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 6:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 7:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x) > 0.01f ||
        studio_dirty(s))
      return false;
    return true;
  case 8:
    puts("grid_step_ok sizes=0.50,1.00,2.00,0.25 nudge_1=1.00 "
         "nudge_025=0.25 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}
