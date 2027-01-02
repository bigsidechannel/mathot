#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "drawer_layout.h"
#include "editor_internal.h"
#include "inspector_scope.h"
#include "outliner.h"
#include "rule_authoring.h"
#include "vars_hud_panel.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

#define CHECK_SCALE(expr)                                                      \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "Studio scale failure at %d: %s\n", __LINE__, #expr);    \
      return false;                                                            \
    }                                                                          \
  } while (0)

static bool check_live_systems_integration(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init(&s->app, 960, 600) == MT_SUCCESS;
  if (ok) {
    MtEditorNode hero = {
        .id = 42,
        .visible = true,
        .transform = {.translation = {3.0f, 1.5f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(hero.name, "Hero", sizeof(hero.name));
    SDL_strlcpy(hero.asset, "assets/hero.png", sizeof(hero.asset));
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS;
    s->app.selected =
        s->app.scene.count > 0 ? s->app.scene.count - 1 : SIZE_MAX;
  }
  if (ok) {
    const uint32_t nid = (uint32_t)s->app.scene.nodes[s->app.selected].id;
    editor_activate(s, (Hit){.action = SYS_OPEN_PANEL});
    editor_activate(
        s, (Hit){.action = PARTICLE_ADD_PRESET, .index = STUDIO_PARTICLE_FIRE});
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 0});
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 1});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 0});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 2});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 3});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 4});
    editor_activate(s, (Hit){.action = SYS_FSM_ACTION, .index = 0});
    editor_activate(s,
                    (Hit){.action = SYS_AUDIO_MUTE, .index = STUDIO_BUS_SFX});
    editor_activate(s, (Hit){.action = SYS_DEBUG_TOGGLE, .index = 0});
    editor_activate(s, (Hit){.action = SYS_DEBUG_TOGGLE, .index = 1});
    (void)studio_timers_start(&s->timer_bank, "collide", 0.02f, false);
    studio_debug_record_frame(&s->live_debugger, 6.2f, 12, 0);
    studio_debug_record_frame(&s->live_debugger, 8.4f, 14, 0);

    ok = s->filter == 5 && s->fx_subtab == 3 &&
         s->particle_bank.emitter_count == 1 && s->game_ui.count == 2 &&
         s->camera2d.follow_node_id == nid && s->camera2d.parallax_count == 1 &&
         s->live_debugger.show_nav_grid &&
         s->live_debugger.show_camera_bounds &&
         studio_audio_mixer_bus_gain(&s->audio_mixer, STUDIO_BUS_SFX) == 0.0f &&
         studio_runtime_start_play(s);
    for (int f = 0; ok && f < 5; ++f)
      ok = studio_project_advance(s, STUDIO_TICK_NS, 0, 0);
    studio_game_ui_solve_layout(&s->game_ui, 960.0f, 600.0f);
    const char *st = studio_fsm_state(&s->fsm_bank, nid);
    const StudioProfStats pst = studio_debug_compute_stats(&s->live_debugger);
    ok = ok && s->particle_bank.active_count > 0 &&
         s->game_ui.items[0].computed.width > 100.0f && st &&
         SDL_strcmp(st, "hit") == 0 && pst.sample_count == 2 &&
         pst.p50_ms > 5.0f;
  }
  if (ok)
    puts("STUDIO_LIVE_INTEGRATION_OK panels=1 particles=1 hud=2 cam_follow=1 "
         "audio_mute=1 fsm_timer=1 debug=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static bool check_undo_and_play_restore(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init(&s->app, 960, 660) == MT_SUCCESS;
  if (ok) {
    MtEditorNode hero = {
        .id = 42, .visible = true, .transform = {.scale = {1, 1}}};
    SDL_strlcpy(hero.name, "Hero", sizeof hero.name);
    SDL_strlcpy(hero.asset, "sprites/player.png", sizeof hero.asset);
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS;
    s->app.selected =
        s->app.scene.count > 0 ? s->app.scene.count - 1 : SIZE_MAX;
    s->app.next_id = 43;
    studio_sys_hist_reset(s);
    ok = ok &&
         mt_editor_history_push(s->app.history, &s->app.scene, 0) == MT_SUCCESS;
  }
  /* 1. Buyuk/kucuk harf ve '_' duyarsiz girdi eylem eslesmesi */
  ok = ok && studio_input_map_find(&s->input_map, "move_left") >= 0 &&
       studio_input_map_find(&s->input_map, "MoveLeft") ==
           studio_input_map_find(&s->input_map, "move_left") &&
       studio_input_map_find(&s->input_map, "jump") >= 0;
  /* 2. Sistem Undo/Redo (HUD + Particle + Camera) */
  if (ok) {
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 0});
    editor_activate(s, (Hit){.action = PARTICLE_ADD_PRESET,
                             .index = STUDIO_PARTICLE_SPARKS});
    editor_activate(s, (Hit){.action = SYS_CAM_TOGGLE, .index = 0});
    ok = s->game_ui.count == 1 && s->particle_bank.emitter_count == 1 &&
         s->camera2d.follow_node_id == 42U;
    editor_command(s, MT_ECMD_UNDO);
    ok = ok && s->camera2d.follow_node_id == 0U &&
         s->particle_bank.emitter_count == 1;
    editor_command(s, MT_ECMD_UNDO);
    ok = ok && s->particle_bank.emitter_count == 0 && s->game_ui.count == 1;
    editor_command(s, MT_ECMD_REDO);
    editor_command(s, MT_ECMD_REDO);
    ok = ok && s->particle_bank.emitter_count == 1 &&
         s->camera2d.follow_node_id == 42U;
  }
  /* 3. Play -> canli mutasyon -> Stop tam durum geri yukleme */
  if (ok) {
    s->app.camera.position = (MtVec2){3.5f, -2.0f};
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    ok = s->app.playing;
    if (ok) {
      s->camera2d.pos = (MtVec2){99.0f, 99.0f};
      s->game_ui.items[0].value = 12.0f;
      s->app.camera.position = (MtVec2){50.0f, 50.0f};
      editor_command(s, MT_ECMD_TOGGLE_PLAY);
      ok = !s->app.playing && fabsf(s->app.camera.position.x - 3.5f) < 1e-3f &&
           fabsf(s->game_ui.items[0].value - 80.0f) < 1e-3f &&
           fabsf(s->camera2d.pos.x) < 1e-3f;
    }
  }
  /* 4. Atomik .input/.ui/.audio/.camera/.particles/.fsm yan dosya kaydi */
  if (ok) {
    const char *tmp_sc = "/tmp/mathot_bundle_sys_test.mtscene";
    ok = studio_input_map_rebind_key(&s->input_map, 0, SDL_SCANCODE_Q, false);
    s->audio_mixer.buses[STUDIO_BUS_SFX].muted = true;
    ok = ok && studio_save_bundle(s, tmp_sc) == STUDIO_SAVE_OK;
    StudioInputMap in_re;
    studio_input_map_init(&in_re);
    StudioAudioMixer ax_re;
    studio_audio_mixer_init(&ax_re);
    ok = ok && studio_input_map_load(&in_re, tmp_sc) == 1 &&
         in_re.items[0].key_primary == (uint32_t)SDL_SCANCODE_Q &&
         studio_audio_mixer_load(&ax_re, tmp_sc) == 1 &&
         ax_re.buses[STUDIO_BUS_SFX].muted;
    studio_input_map_free(&in_re);
    studio_audio_mixer_free(&ax_re);
    static const char *const kExts[] = {
        "",         ".tiles",    ".rules",     ".anim",  ".fx",
        ".physics", ".timeline", ".lighting",  ".input", ".ui",
        ".audio",   ".camera",   ".particles", ".fsm"};
    for (size_t i = 0; i < SDL_arraysize(kExts); ++i) {
      char p[256];
      SDL_snprintf(p, sizeof p, "%s%s", tmp_sc, kExts[i]);
      (void)SDL_RemovePath(p);
    }
  }
  if (ok)
    puts("STUDIO_UNDO_RESTORE_OK case_fold=1 sys_undo_redo=1 play_restore=1 "
         "atomic_sidecars=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static bool check_c23_sdk_live_compile_reload(void) {
#ifdef _WIN32
  puts("STUDIO_C23_SDK_OK skipped=windows");
  return true;
#else
  char proj[110], scripts[140], so_path[170], header[170], src_dir[140],
      include_dir[140], starter[170], sdk[170], script_path[512] = {0},
                                                err[256];
  SDL_snprintf(proj, sizeof proj, "/tmp/mathot c23 %llu",
               (unsigned long long)SDL_GetPerformanceCounter());
  if (SDL_GetPathInfo(proj, NULL) || !SDL_CreateDirectory(proj))
    return false;
  SDL_snprintf(scripts, sizeof scripts, "%s/scripts", proj);
  SDL_snprintf(so_path, sizeof so_path, "%s/game_module.so", scripts);
  SDL_snprintf(header, sizeof header, "%s/mathot_sdk2d.h", scripts);
  SDL_snprintf(src_dir, sizeof src_dir, "%s/src", proj);
  SDL_snprintf(include_dir, sizeof include_dir, "%s/include", proj);
  SDL_snprintf(starter, sizeof starter, "%s/game_module.c", src_dir);
  SDL_snprintf(sdk, sizeof sdk, "%s/mathot_sdk2d.h", include_dir);
  bool ok = false;
  const char *base = SDL_GetBasePath();
  if (base) {
    char base_hdr[1024];
    if (SDL_snprintf(base_hdr, sizeof base_hdr, "%seditor-data/mathot_sdk2d.h",
                     base) < (int)sizeof base_hdr)
      ok = studio_c23_init_script(proj, base_hdr, script_path,
                                  sizeof script_path);
  }
  if (!ok)
    ok = studio_c23_init_script(proj, "editor-data/mathot_sdk2d.h", script_path,
                                sizeof script_path);
  if (!ok)
    ok = studio_c23_init_script(proj, "assets/editor/mathot_sdk2d.h",
                                script_path, sizeof script_path);
  if (!ok)
    ok = studio_c23_init_script(proj, "../assets/editor/mathot_sdk2d.h",
                                script_path, sizeof script_path);
  const char *v1_src =
      "#include \"mathot_sdk2d.h\"\n"
      "#include <string.h>\n"
      "static int g_acc = 0;\n"
      "static bool init(void *c) { (void)c; g_acc = 10; return true; }\n"
      "static void step(void *c, float dt) {\n"
      "  (void)dt; MtSdk2D *s = (MtSdk2D *)c;\n"
      "  g_acc += 2;\n"
      "  if (s && s->score_add) s->score_add(s, 2);\n"
      "}\n"
      "static size_t save(void *c, void *b, size_t cap) {\n"
      "  (void)c; if (cap < sizeof(g_acc)) return 0;\n"
      "  memcpy(b, &g_acc, sizeof(g_acc)); return sizeof(g_acc);\n"
      "}\n"
      "static bool rest(void *c, const void *b, size_t len) {\n"
      "  (void)c; if (len != sizeof(g_acc)) return false;\n"
      "  memcpy(&g_acc, b, sizeof(g_acc)); return true;\n"
      "}\n"
      "static const MtHotModuleApi kA = {MT_SDK2D_ABI_V1, init, step, save, "
      "rest};\n"
      "const MtHotModuleApi *mathot_hot_module_api(void) { return &kA; }\n";
  const char *v2_src =
      "#include \"mathot_sdk2d.h\"\n"
      "#include <string.h>\n"
      "static int g_acc = 0;\n"
      "static bool init(void *c) { (void)c; g_acc = 0; return true; }\n"
      "static void step(void *c, float dt) {\n"
      "  (void)dt; MtSdk2D *s = (MtSdk2D *)c;\n"
      "  g_acc += 50;\n"
      "  if (s && s->score_add) s->score_add(s, g_acc);\n"
      "}\n"
      "static size_t save(void *c, void *b, size_t cap) {\n"
      "  (void)c; if (cap < sizeof(g_acc)) return 0;\n"
      "  memcpy(b, &g_acc, sizeof(g_acc)); return sizeof(g_acc);\n"
      "}\n"
      "static bool rest(void *c, const void *b, size_t len) {\n"
      "  (void)c; if (len != sizeof(g_acc)) return false;\n"
      "  memcpy(&g_acc, b, sizeof(g_acc)); return true;\n"
      "}\n"
      "static const MtHotModuleApi kA = {MT_SDK2D_ABI_V1, init, step, save, "
      "rest};\n"
      "const MtHotModuleApi *mathot_hot_module_api(void) { return &kA; }\n";
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  s->has_project = true;
  SDL_strlcpy(s->project_dir, proj, sizeof s->project_dir);
  ok = ok && studio_edit_init(s) &&
       SDL_SaveFile(script_path, v1_src, strlen(v1_src));
  if (ok) {
    ok = studio_c23_compile_so(script_path, scripts, so_path, err, sizeof err);
    if (!ok) {
      printf("STUDIO_C23_SDK_FAIL err=%s\n", err);
    } else {
      studio_sdk2d_bind_host(s);
      ok = studio_hot_module_load_so(&s->hot_module, so_path, &s->sdk2d_host);
      if (ok && s->hot_module.api.on_step)
        s->hot_module.api.on_step(&s->sdk2d_host, 0.016f);
      ok = ok && s->app.preview_score == 2;
      /* Switch to the starter layout. Init must not shadow its source. */
      StudioC23Paths paths;
      ok = ok && SDL_CreateDirectory(src_dir) &&
           SDL_CreateDirectory(include_dir) && SDL_CopyFile(header, sdk) &&
           SDL_SaveFile(starter, v2_src, strlen(v2_src)) &&
           studio_c23_project_paths(proj, &paths) && !paths.starter &&
           SDL_RemovePath(script_path) && studio_c23_init_project_script(s) &&
           !SDL_GetPathInfo(script_path, NULL) &&
           studio_c23_project_paths(proj, &paths) && paths.starter &&
           SDL_strcmp(paths.script, starter) == 0 &&
           SDL_strcmp(paths.include_dir, include_dir) == 0 &&
           studio_c23_build_and_reload_project(s);
      if (ok && s->hot_module.api.on_step)
        s->hot_module.api.on_step(&s->sdk2d_host, 0.016f);
      /* g_acc (12) + 50 = 62, total score = 2 + 62 = 64 */
      ok = ok && s->hot_module.reload_generation == 2U &&
           s->app.preview_score == 64 &&
           !studio_hot_module_needs_reload(&s->hot_module);
      const char *reject_src =
          "#include \"mathot_sdk2d.h\"\n"
          "static bool reject(void *c, const void *b, size_t n) {\n"
          "  (void)c; (void)b; (void)n; return false;\n"
          "}\n"
          "const MtHotModuleApi *mathot_hot_module_api(void) {\n"
          "  static const MtHotModuleApi a = {.abi_version = MT_SDK2D_ABI_V1,\n"
          "      .on_restore_state = reject}; return &a;\n"
          "}\n";
      size_t before_size = 0, after_size = 0;
      void *before = SDL_LoadFile(so_path, &before_size);
      void *handle = s->hot_module.dl_handle;
      ok = ok && before && before_size &&
           SDL_SaveFile(starter, reject_src, strlen(reject_src)) &&
           !studio_c23_build_and_reload_project(s) &&
           SDL_SaveFile(starter, "#error broken\n", 14) &&
           !studio_c23_build_and_reload_project(s) && s->hot_module.loaded &&
           s->hot_module.dl_handle == handle &&
           s->hot_module.reload_generation == 2 && s->hot_module.api.on_step &&
           !studio_hot_module_needs_reload(&s->hot_module);
      void *after = SDL_LoadFile(so_path, &after_size);
      ok = ok && after && before_size == after_size &&
           memcmp(before, after, after_size) == 0;
      SDL_free(before);
      SDL_free(after);
      if (ok)
        s->hot_module.api.on_step(&s->sdk2d_host, 0.016f);
      ok = ok && s->app.preview_score == 176;
    }
  }
  studio_hot_module_unload(&s->hot_module);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  free(s);
  (void)SDL_RemovePath(so_path);
  (void)SDL_RemovePath(script_path);
  (void)SDL_RemovePath(header);
  (void)SDL_RemovePath(starter);
  (void)SDL_RemovePath(sdk);
  (void)SDL_RemovePath(src_dir);
  (void)SDL_RemovePath(include_dir);
  (void)SDL_RemovePath(scripts);
  (void)SDL_RemovePath(proj);
  if (ok)
    puts("STUDIO_C23_SDK_OK compile_v1=1 hot_reload_same_path=1 "
         "state_preserved=64 rollback=176 src_layout=1");
  return ok;
#endif
}

static bool check_pak_unpack_and_security(void) {
  const char *pak = "/tmp/mathot_unpack_test.pak";
  const char *dir = "/tmp/mathot_unpack_dir";
  const char *msg = "hello mathot pak";
  const StudioPakInputEntry good[2] = {
      {.path = "project.mtproj", .data = msg, .size = (uint32_t)strlen(msg)},
      {.path = "scenes/empty.txt", .data = "", .size = 0U}};
  const StudioPakInputEntry evil[1] = {
      {.path = "../escape.txt", .data = msg, .size = (uint32_t)strlen(msg)}};
  bool ok = !studio_pak_write("/tmp/mathot_evil.pak", evil, 1) &&
            studio_pak_write(pak, good, 2) &&
            studio_pak_unpack_to_dir(pak, dir);
  if (ok) {
    size_t sz = 0;
    void *data = SDL_LoadFile("/tmp/mathot_unpack_dir/project.mtproj", &sz);
    ok = data && sz == strlen(msg) && memcmp(data, msg, sz) == 0 &&
         SDL_GetPathInfo("/tmp/mathot_unpack_dir/scenes/empty.txt", NULL);
    SDL_free(data);
  }
  (void)SDL_RemovePath("/tmp/mathot_unpack_dir/scenes/empty.txt");
  (void)SDL_RemovePath("/tmp/mathot_unpack_dir/scenes");
  (void)SDL_RemovePath("/tmp/mathot_unpack_dir/project.mtproj");
  (void)SDL_RemovePath(dir);
  (void)SDL_RemovePath(pak);
  (void)SDL_RemovePath("/tmp/mathot_evil.pak");
  if (ok)
    puts("STUDIO_PAK_SECURITY_OK unpack=1 empty_file=1 traversal_rejected=1");
  return ok;
}

static bool check_collect_rule_sim(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init(&s->app, 960, 660) == MT_SUCCESS;
  if (ok) {
    s->app.scene.count = 0;
    MtEditorNode hero = {
        .id = 1,
        .visible = true,
        .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(hero.name, "Hero", sizeof hero.name);
    MtEditorNode coin = {
        .id = 2,
        .visible = true,
        .transform = {.translation = {1.2f, 0.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(coin.name, "Coin", sizeof coin.name);
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, coin) == MT_SUCCESS;
    s->app.selected = 0;
    s->app.next_id = 3;
  }
  if (ok) {
    StudioCollider *ch = studio_physics_bank_get_or_add(&s->physics_bank, 1,
                                                        (MtVec2){0.8f, 0.8f});
    StudioCollider *cc = studio_physics_bank_get_or_add(&s->physics_bank, 2,
                                                        (MtVec2){0.8f, 0.8f});
    ok = ch != NULL && cc != NULL;
    if (ok) {
      ch->body_type = STUDIO_BODY_DYNAMIC;
      ch->gravity_scale = 0.0f;
      ch->size = (MtVec2){0.8f, 0.8f};
      cc->body_type = STUDIO_BODY_STATIC;
      cc->is_trigger = false;
      cc->size = (MtVec2){0.8f, 0.8f};
    }
  }
  if (ok) {
    /* 1. UI eylemiyle + Collect once, + Hit Score sonra: sira bagimsiz olmali.
     */
    editor_activate(s, (Hit){.action = RULE_ADD_COLLIDE_COLLECT, .index = 0});
    editor_activate(s, (Hit){.action = RULE_ADD_COLLIDE_SCORE, .index = 0});
    editor_activate(s, (Hit){.action = RULE_ADD_MOVE, .index = 0});
    ok = s->studio_rule_count == 3 &&
         s->studio_rules[0].trigger == SR_TRIG_COLLIDE &&
         s->studio_rules[0].effect == SR_ACT_COLLECT &&
         s->studio_rules[0].source_id == 1 &&
         s->studio_rules[0].target_id == 2 &&
         s->studio_rules[1].effect == SR_ACT_ADD_SCORE &&
         s->studio_rules[2].effect == SR_ACT_MOVE;
    if (ok) {
      s->studio_rules[2].speed = 4.0f;
      StudioRule restart = {.trigger = SR_TRIG_TIMER,
                            .effect = SR_ACT_SWITCH_SCENE,
                            .source_id = 1,
                            .interval_ms = 500};
      SDL_strlcpy(restart.payload, "restart", sizeof restart.payload);
      s->studio_rules[s->studio_rule_count++] = restart;
    }
  }
  if (ok) {
    /* 2. .rules kaydi ve yeniden yukleme. */
    const char *tmp_sc = "/tmp/mathot_collect_rule_test.mtscene";
    const char *tmp_rl = "/tmp/mathot_collect_rule_test.mtscene.rules";
    StudioRule loaded[STUDIO_RULES_MAX] = {0};
    int count = 0;
    ok = studio_rules_save(s->studio_rules, s->studio_rule_count, tmp_sc) &&
         studio_rules_load(loaded, STUDIO_RULES_MAX, tmp_sc, &count) == 1 &&
         count == 4 && loaded[0].trigger == SR_TRIG_COLLIDE &&
         loaded[0].effect == SR_ACT_COLLECT && loaded[0].source_id == 1 &&
         loaded[0].target_id == 2 && !loaded[0].consumed;
    (void)SDL_RemovePath(tmp_rl);
  }
  if (ok) {
    /* 3. Play: temas aninda hem puan artar hem Coin kaybolur ve engeli kalkar.
     */
    s->edit->saved_hash = studio_edit_hash(s);
    s->rule_trace_enabled = true;
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    ok = s->app.playing;
    bool collected = false;
    for (int step = 0; ok && step < 20; ++step) {
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 0);
      if (s->studio_rules[0].consumed) {
        collected = true;
        break;
      }
    }
    bool trace_hit = false;
    for (int i = 0; i < s->rule_trace_count; ++i)
      if (SDL_strstr(s->rule_trace[i].text, "collect:Coin"))
        trace_hit = true;
    ok = ok && collected && trace_hit && s->app.preview_score == 10 &&
         !s->app.preview.runtime.nodes[1].visible;
    /* Toplanan kati Coin artik Hero'yu engellememeli ve tekrar puan vermemeli.
     */
    for (int step = 0; ok && step < 20; ++step)
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 0);
    ok = ok && s->app.preview.runtime.nodes[0].transform.translation.x > 1.3f &&
         s->app.preview_score == 10;
    /* 4. Restart zamanlayicisi Coin gorunurlugunu ve toplama durumunu sifirlar.
     */
    for (int step = 0; ok && step < 30 && s->rule_scene_switches == 0; ++step)
      ok = studio_project_step(s, STUDIO_TICK_NS, 0, 0);
    ok = ok && s->rule_scene_switches == 1 &&
         s->app.preview.runtime.nodes[1].visible &&
         !s->studio_rules[0].consumed;
    /* Yeniden toplanabilmeli. */
    for (int step = 0; ok && step < 20 && !s->studio_rules[0].consumed; ++step)
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 0);
    ok = ok && s->studio_rules[0].consumed &&
         !s->app.preview.runtime.nodes[1].visible && s->app.preview_score == 20;
    /* 5. Stop: editör sahnesi temiz ve bozulmamis kalir. */
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
    ok = ok && !s->app.playing && s->app.scene.nodes[1].visible &&
         !s->studio_rules[0].consumed && !studio_dirty(s);
  }
  if (ok)
    puts("STUDIO_COLLECT_RULE_OK score=20 restart=1 clean_stop=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static bool check_atlas_slicer_76(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  const char *pdir = "/tmp/mathot_atlas_slice_76";
  char adir[256], png_path[300], atlas_path[320], err[128] = {0};
  SDL_snprintf(adir, sizeof(adir), "%s/assets", pdir);
  SDL_snprintf(png_path, sizeof(png_path), "%s/sheet.png", adir);
  SDL_snprintf(atlas_path, sizeof(atlas_path), "%s/sheet.atlas.json", adir);
  (void)SDL_RemovePath(atlas_path);
  (void)SDL_RemovePath(png_path);
  ok = ok && SDL_CreateDirectory(pdir) && SDL_CreateDirectory(adir);
  if (ok) {
    SDL_strlcpy(s->project_dir, pdir, sizeof(s->project_dir));
    s->has_project = true;
    SDL_Surface *surf = SDL_CreateSurface(64, 32, SDL_PIXELFORMAT_RGBA32);
    ok = surf && SDL_ClearSurface(surf, 0.2f, 0.6f, 0.9f, 1.0f) &&
         SDL_SavePNG(surf, png_path);
    SDL_DestroySurface(surf);
  }
  /* 1. Ilk 32x32 dilimleme: 2 kare uretilir ve UV normalize olur. */
  ok = ok && studio_atlas_slice_png(s, "assets/sheet.png", 32, 32, 0, 0, err,
                                    sizeof(err));
  ok = ok && s->atlas_count == 1 && !s->atlases[0].broken &&
       s->atlases[0].frame_count == 2 &&
       fabsf(s->atlases[0].frames[1].uv_min.x - 0.5f) < 1e-4f &&
       fabsf(s->atlases[0].frames[1].uv_max.x - 1.0f) < 1e-4f;
  /* 2. Ilk kare kimligini ozel ada tasi, margin/spacing ile yeniden dilimle:
   *    kimlik indekse gore korunmali. */
  if (ok) {
    FILE *fp = fopen(atlas_path, "wb");
    ok = fp &&
         fputs("{\n  \"format\": \"mathot-atlas-v1\",\n"
               "  \"image\": \"sheet.png\",\n"
               "  \"cell_w\": 32, \"cell_h\": 32,\n"
               "  \"margin\": 0, \"spacing\": 0,\n"
               "  \"frames\": [\n"
               "    {\"id\": \"hero_idle\", \"x\": 0, \"y\": 0, \"w\": 32, "
               "\"h\": 32},\n"
               "    {\"id\": \"hero_run\", \"x\": 32, \"y\": 0, \"w\": 32, "
               "\"h\": 32}\n"
               "  ]\n}\n",
               fp) >= 0 &&
         fclose(fp) == 0;
  }
  ok = ok && studio_atlas_slice_png(s, "assets/sheet.png", 12, 12, 2, 2, err,
                                    sizeof(err));
  ok = ok && s->atlases[0].frame_count == 8 &&
       SDL_strcmp(s->atlases[0].frames[0].id, "hero_idle") == 0 &&
       SDL_strcmp(s->atlases[0].frames[1].id, "hero_run") == 0 &&
       SDL_strcmp(s->atlases[0].frames[2].id, "frame_2") == 0;
  /* 3. Gecersiz dilimleme reddedilmeli ve onceki JSON bayt-bayt korunmali. */
  size_t len_before = 0, len_after = 0;
  void *before = SDL_LoadFile(atlas_path, &len_before);
  ok = ok && before != NULL &&
       !studio_atlas_slice_png(s, "assets/sheet.png", 0, 12, 0, 0, err,
                               sizeof(err)) &&
       !studio_atlas_slice_png(s, "assets/sheet.png", 12, 12, 999, 0, err,
                               sizeof(err));
  void *after = SDL_LoadFile(atlas_path, &len_after);
  ok = ok && after != NULL && len_before == len_after &&
       SDL_memcmp(before, after, len_before) == 0;
  SDL_free(before);
  SDL_free(after);
  (void)SDL_RemovePath(atlas_path);
  (void)SDL_RemovePath(png_path);
  (void)SDL_RemovePath(adir);
  (void)SDL_RemovePath(pdir);
  studio_atlases_clear(s);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_ATLAS_SLICE_76_OK frames=8 ids_preserved=1 bad_kept=1 uv=1");
  return ok;
}

static bool check_particles_camera_d14(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);

  /* 1. Parcacik canli onizleme adimi, parametre degisikligi ve .particles
   * kaydi. */
  StudioParticleEmitter em = studio_particle_preset(STUDIO_PARTICLE_FIRE);
  em.looping = true;
  em.enabled = true;
  em.rate = 30.0f;
  em.gravity = (MtVec2){0.0f, -4.0f};
  em.size_start = 0.35f;
  const int ei = studio_particles_add_emitter(&s->particle_bank, em);
  ok = ok && ei == 0;
  s->particle_edit_preview = true;
  for (int f = 0; ok && f < 10; ++f)
    studio_particles_step(&s->particle_bank, 0.05f);
  ok = ok && s->particle_bank.active_count > 0;
  const char *tmp_scene = "/tmp/mathot_d14_test.mtscene";
  char p_file[256];
  SDL_snprintf(p_file, sizeof(p_file), "%s.particles", tmp_scene);
  StudioParticleBank reloaded;
  studio_particles_init(&reloaded, 256);
  ok = ok && studio_particles_save(&s->particle_bank, tmp_scene) &&
       studio_particles_load(&reloaded, tmp_scene) == 1 &&
       reloaded.emitter_count == 1 &&
       fabsf(reloaded.emitters[0].rate - 30.0f) < 1e-3f &&
       fabsf(reloaded.emitters[0].gravity.y - (-4.0f)) < 1e-3f &&
       fabsf(reloaded.emitters[0].size_start - 0.35f) < 1e-3f;
  studio_particles_free(&reloaded);
  (void)SDL_RemovePath(p_file);

  /* 2. #77 Iki en-boy orani (16:9 ve 4:3) takip + olu bolge + paralaks. */
  studio_camera2d_init(&s->camera2d);
  s->camera2d.deadzone = (MtVec2){1.0f, 0.75f};
  s->camera2d.damping = 0.0f;
  StudioParallaxLayer p0 = {
      .scroll_x = 0.25f, .scroll_y = 0.1f, .repeat_x = true};
  StudioParallaxLayer p1 = {
      .scroll_x = 0.50f, .scroll_y = 0.2f, .repeat_x = true};
  ok = ok && studio_camera2d_add_parallax(&s->camera2d, p0) == 0 &&
       studio_camera2d_add_parallax(&s->camera2d, p1) == 1;
  const MtVec2 target = {6.0f, 3.0f};
  studio_camera2d_step(&s->camera2d, target, true, 0.016f);
  const float zoom = 40.0f;
  const float half_w_16_9 = (960.0f * 0.5f) / zoom;
  const float half_h_16_9 = (540.0f * 0.5f) / zoom;
  const float half_w_4_3 = (800.0f * 0.5f) / zoom;
  const float half_h_4_3 = (600.0f * 0.5f) / zoom;
  const float dx = fabsf(target.x - s->camera2d.pos.x);
  const float dy = fabsf(target.y - s->camera2d.pos.y);
  const MtVec2 o0 = studio_camera2d_parallax_offset(&s->camera2d, 0);
  const MtVec2 o1 = studio_camera2d_parallax_offset(&s->camera2d, 1);
  ok = ok && dx < half_w_16_9 && dy < half_h_16_9 && dx < half_w_4_3 &&
       dy < half_h_4_3 && fabsf(o1.x - o0.x * 2.0f) < 1e-4f;

  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_PARTICLES_CAMERA_D14_OK preview=1 saved=1 aspects=16:9+4:3 "
         "parallax=2x");
  return ok;
}

static bool check_tilemap_studio_d21(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  const int hw = MT_EDITOR_TILE_COLS / 2;
  const int hh = MT_EDITOR_TILE_ROWS / 2;
  /* 1. Tas (1), cim (2), su (5) boya ve otomatik carpisma uret. */
  const int idx_stone = hh * MT_EDITOR_TILE_COLS + hw;
  const int idx_grass = hh * MT_EDITOR_TILE_COLS + (hw + 1);
  const int idx_water = hh * MT_EDITOR_TILE_COLS + (hw + 2);
  s->tiles.fg[idx_stone] = 1;
  s->tiles.fg[idx_grass] = 2;
  s->tiles.fg[idx_water] = 5;
  ok = ok && editor_tile_auto_collision(s) && s->tiles.col[idx_stone] == 1 &&
       s->tiles.col[idx_grass] == 1 && s->tiles.col[idx_water] == 0 &&
       s->app.tiles[idx_stone] == 2 && s->app.tiles[idx_water] == 1;
  /* Tekrar cagri no-op olmali. */
  ok = ok && !editor_tile_auto_collision(s);
  /* 2. A* yol bulma uretilen engeli dolasmali. */
  uint8_t blocked[MT_EDITOR_TILE_CELLS];
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    blocked[i] = s->tiles.col[i] ? 1U : 0U;
  StudioGridCell path[64];
  const int plen = studio_nav2d_find_path(
      blocked, MT_EDITOR_TILE_COLS, MT_EDITOR_TILE_ROWS,
      (StudioGridCell){hw - 1, hh}, (StudioGridCell){hw + 2, hh}, path, 64);
  ok = ok && plen > 4;
  /* 3. Buyuk 256x256 haritada gorunur chunk kirpma calismali. */
  const StudioChunkRange big_cr = studio_tilemap_visible_chunks(
      256, 256, 8, 1.0f, (MtRect){40.0f, 40.0f, 16.0f, 12.0f});
  ok = ok && big_cr.visible_chunks > 0 && big_cr.visible_chunks <= 12;
  /* 4. Tek adim Undo tum otomatik carpisma degisikligini geri almali. */
  s->app.tool = MT_ETOOL_TILE_PAINT;
  editor_command(s, MT_ECMD_UNDO);
  ok = ok && s->tiles.col[idx_stone] == 0 && s->tiles.col[idx_grass] == 0;
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_TILEMAP_D21_OK auto_col=1 water_pass=1 nav_detour=1 "
         "chunk_cull=1 undo=1");
  return ok;
}

static bool check_physics_ccd_controllers_d22(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  const uint64_t step_ns = 16666667ULL;

  /* 1. CCD: ince statik duvar (0.2 kalinlik) ve kati karo tunellemesi yok. */
  s->app.playing = true;
  s->app.preview.runtime.nodes =
      calloc(3, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 3;
    s->app.preview.runtime.nodes[0].id = 1;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){-1.5f, 0.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){0.5f, 0.5f};
    s->app.preview.runtime.nodes[1].id = 2;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){0.0f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){0.2f, 4.0f};
    s->app.preview.runtime.nodes[2].id = 3;
    s->app.preview.runtime.nodes[2].transform.translation =
        (MtVec2){-2.0f, 2.5f};
    s->app.preview.runtime.nodes[2].transform.scale = (MtVec2){0.5f, 0.5f};

    StudioCollider *cb = studio_physics_bank_get_or_add(&s->physics_bank, 1,
                                                        (MtVec2){0.5f, 0.5f});
    StudioCollider *cw = studio_physics_bank_get_or_add(&s->physics_bank, 2,
                                                        (MtVec2){0.2f, 4.0f});
    StudioCollider *ct = studio_physics_bank_get_or_add(&s->physics_bank, 3,
                                                        (MtVec2){0.5f, 0.5f});
    ok = ok && cb && cw && ct;
    if (ok) {
      cb->body_type = STUDIO_BODY_DYNAMIC;
      cb->gravity_scale = 0.0f;
      cb->restitution = 0.0f;
      cb->ccd = true;
      cw->body_type = STUDIO_BODY_STATIC;
      cw->size = (MtVec2){0.2f, 4.0f};
      ct->body_type = STUDIO_BODY_DYNAMIC;
      ct->gravity_scale = 0.0f;
      ct->restitution = 0.0f;
      ct->ccd = true;

      /* Dunya (0..1, 2..3) hucresini kati karo (2) yap (ROWS=10 -> y:-5..5). */
      const int col_x = MT_EDITOR_TILE_COLS / 2;
      const int row_y = MT_EDITOR_TILE_ROWS / 2 + 2;
      s->app.tiles[row_y * MT_EDITOR_TILE_COLS + col_x] = 2;

      studio_physics_runtime_start(s);
      s->physics_runtime[0].velocity = (MtVec2){60.0f, 0.0f};
      s->physics_runtime[2].velocity = (MtVec2){60.0f, 0.0f};
      bool wall_hit = false;
      bool tile_hit = false;
      for (int t = 0; t < 10; ++t) {
        studio_physics_runtime_step(s, step_ns);
        if (s->physics_runtime[0].hit_last_step)
          wall_hit = true;
        if (s->physics_runtime[2].hit_last_step)
          tile_hit = true;
      }
      const float wall_x =
          s->app.preview.runtime.nodes[0].transform.translation.x;
      const float tile_x =
          s->app.preview.runtime.nodes[2].transform.translation.x;
      ok = ok && wall_x <= -0.34f && tile_x <= -0.24f && wall_hit && tile_hit;
    }
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  studio_physics_bank_clear(&s->physics_bank);
  SDL_memset(s->app.tiles, 0, sizeof(s->app.tiles));

  /* 2. Platformer: yatay hareket + inis + 0.06s coyote ziplama. */
  studio_input_map_defaults(&s->input_map);
  s->app.preview.runtime.nodes =
      calloc(2, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 2;
    s->app.preview.runtime.nodes[0].id = 10;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){0.0f, 1.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.preview.runtime.nodes[1].id = 11;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){0.0f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){2.0f, 1.0f};
    StudioCollider *cp = studio_physics_bank_get_or_add(&s->physics_bank, 10,
                                                        (MtVec2){1.0f, 1.0f});
    StudioCollider *cf = studio_physics_bank_get_or_add(&s->physics_bank, 11,
                                                        (MtVec2){2.0f, 1.0f});
    cp->body_type = STUDIO_BODY_DYNAMIC;
    cp->char_mode = STUDIO_CHAR_PLATFORMER;
    cp->move_speed = 5.5f;
    cp->ccd = true;
    cf->body_type = STUDIO_BODY_STATIC;
    cf->size = (MtVec2){2.0f, 1.0f};
    studio_physics_runtime_start(s);
    for (int t = 0; t < 15; ++t) {
      studio_input_map_begin_frame(&s->input_map);
      studio_physics_runtime_step(s, step_ns);
    }
    const bool landed = s->physics_runtime[0].grounded;
    /* Zeminden cikart ve 0.06s (4 tick) sonra coyote icinde zipla. */
    s->app.preview.runtime.nodes[0].transform.translation.x = 3.0f;
    for (int t = 0; t < 3; ++t) {
      studio_input_map_begin_frame(&s->input_map);
      studio_physics_runtime_step(s, step_ns);
    }
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_SPACE, true);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, true);
    studio_physics_runtime_step(s, step_ns);
    const bool coyote_jumped = s->physics_runtime[0].velocity.y > 6.0f &&
                               s->physics_runtime[0].velocity.x > 5.0f;
    ok = ok && landed && coyote_jumped;
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  studio_physics_bank_clear(&s->physics_bank);

  /* 3. Top-Down: yercekimsiz normalize capraz hareket ve duvar kaymasi. */
  studio_input_map_defaults(&s->input_map);
  s->app.preview.runtime.nodes =
      calloc(2, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 2;
    s->app.preview.runtime.nodes[0].id = 20;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){-2.0f, 0.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.preview.runtime.nodes[1].id = 21;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){-1.1f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){0.4f, 6.0f};
    StudioCollider *ctd = studio_physics_bank_get_or_add(&s->physics_bank, 20,
                                                         (MtVec2){1.0f, 1.0f});
    StudioCollider *cw = studio_physics_bank_get_or_add(&s->physics_bank, 21,
                                                        (MtVec2){0.4f, 6.0f});
    ctd->body_type = STUDIO_BODY_DYNAMIC;
    ctd->char_mode = STUDIO_CHAR_TOPDOWN;
    ctd->gravity_scale = 0.0f;
    ctd->move_speed = 5.5f;
    ctd->friction = 0.6f;
    ctd->ccd = true;
    cw->body_type = STUDIO_BODY_STATIC;
    cw->size = (MtVec2){0.4f, 6.0f};
    studio_physics_runtime_start(s);
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, true);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_W, true);
    studio_physics_runtime_step(s, step_ns);
    const float diag_y =
        s->app.preview.runtime.nodes[0].transform.translation.y;
    const float slide_vy = s->physics_runtime[0].velocity.y;
    const float expected_diag = 5.5f * 0.70710678f;
    const bool slide_ok =
        s->app.preview.runtime.nodes[0].transform.translation.x <= -1.79f &&
        diag_y > 0.02f && fabsf(slide_vy - expected_diag) < 0.05f;
    /* Tuslari birakinca surtunme hizi azaltmali. */
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_D, false);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_W, false);
    for (int t = 0; t < 10; ++t) {
      studio_physics_runtime_step(s, step_ns);
      studio_input_map_begin_frame(&s->input_map);
    }
    ok = ok && slide_ok && fabsf(s->physics_runtime[0].velocity.y) < 1.0f;
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.playing = false;

  /* 4. .physics 17 alan gidis-donus + eski 14 alan geriye uyumluluk. */
  const char *tmp_scene = "mathot_physics_d22_tmp.mtscene";
  const char *tmp_phys = "mathot_physics_d22_tmp.mtscene.physics";
  ok = ok && studio_physics_bank_save(&s->physics_bank, tmp_scene);
  StudioPhysicsBank loaded = {0};
  ok = ok && studio_physics_bank_load(&loaded, tmp_scene) == 1;
  const StudioCollider *lc = studio_physics_bank_find_const(&loaded, 20);
  ok = ok && lc && lc->char_mode == STUDIO_CHAR_TOPDOWN && lc->ccd &&
       fabsf(lc->move_speed - 5.5f) < 1e-3f;
  studio_physics_bank_free(&loaded);
  FILE *leg = fopen(tmp_phys, "w");
  if (leg) {
    fputs("mathot-physics-v1\ncollider|99|1|1|0|0|0|1|1|0.5|1|0.2|0|1|65535\n",
          leg);
    fclose(leg);
    StudioPhysicsBank leg_bank = {0};
    ok = ok && studio_physics_bank_load(&leg_bank, tmp_scene) == 1;
    const StudioCollider *lg = studio_physics_bank_find_const(&leg_bank, 99);
    ok = ok && lg && lg->char_mode == STUDIO_CHAR_NONE && !lg->ccd &&
         fabsf(lg->move_speed - 5.5f) < 1e-3f;
    studio_physics_bank_free(&leg_bank);
  } else {
    ok = false;
  }
  remove(tmp_phys);

  /* 5. Prefab phys= 16 alan gidis-donus + eski 13 alan geriye uyumluluk. */
  const char *tmp_pf = "mathot_prefab_d22_tmp.mtprefab";
  StudioPrefab pf = {
      .scale = {1.0f, 1.0f},
      .has_physics = true,
      .physics =
          {
              .shape = STUDIO_COLLIDER_BOX,
              .body_type = STUDIO_BODY_DYNAMIC,
              .size = {1.0f, 1.0f},
              .radius = 0.5f,
              .gravity_scale = 1.0f,
              .friction = 0.3f,
              .restitution = 0.1f,
              .layer = 1U,
              .mask = 0xFFFFU,
              .char_mode = STUDIO_CHAR_PLATFORMER,
              .move_speed = 6.25f,
              .ccd = true,
          },
  };
  SDL_strlcpy(pf.name, "Runner", sizeof pf.name);
  SDL_strlcpy(pf.asset, "sprites/box.png", sizeof pf.asset);
  ok = ok && studio_prefab_save(&pf, tmp_pf);
  StudioPrefab pf_in = {0};
  ok = ok && studio_prefab_load(&pf_in, tmp_pf) && pf_in.has_physics &&
       pf_in.physics.char_mode == STUDIO_CHAR_PLATFORMER && pf_in.physics.ccd &&
       fabsf(pf_in.physics.move_speed - 6.25f) < 1e-3f;
  FILE *pf_leg = fopen(tmp_pf, "w");
  if (pf_leg) {
    fputs("mathot-prefab-v1\nname=Leg\nasset=sprites/box.png\nscale=1 1\n"
          "child=-\nphys=1 1 0 0 0 1 1 0.5 1 0.2 0 1 65535\n",
          pf_leg);
    fclose(pf_leg);
    StudioPrefab pf_leg_in = {0};
    ok = ok && studio_prefab_load(&pf_leg_in, tmp_pf) &&
         pf_leg_in.has_physics &&
         pf_leg_in.physics.char_mode == STUDIO_CHAR_NONE &&
         !pf_leg_in.physics.ccd &&
         fabsf(pf_leg_in.physics.move_speed - 5.5f) < 1e-3f;
  } else {
    ok = false;
  }
  remove(tmp_pf);

  studio_physics_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts("STUDIO_PHYSICS_D22_OK ccd_wall=1 ccd_tile=1 platf_coyote=1 "
         "topdown_slide=1 legacy_io=1");
  return ok;
}

static bool check_physics_debug_draw_d23(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s);
  s->app.playing = true;
  s->app.preview.runtime.nodes =
      calloc(3, sizeof *s->app.preview.runtime.nodes);
  ok = ok && s->app.preview.runtime.nodes != NULL;
  if (ok) {
    s->app.preview.runtime.count = s->app.preview.runtime.capacity = 3;
    s->app.preview.runtime.nodes[0].id = 1;
    s->app.preview.runtime.nodes[0].transform.translation =
        (MtVec2){0.0f, 1.0f};
    s->app.preview.runtime.nodes[0].transform.scale = (MtVec2){1.0f, 1.0f};
    s->app.preview.runtime.nodes[1].id = 2;
    s->app.preview.runtime.nodes[1].transform.translation =
        (MtVec2){0.0f, 0.0f};
    s->app.preview.runtime.nodes[1].transform.scale = (MtVec2){4.0f, 1.0f};
    s->app.preview.runtime.nodes[2].id = 3;
    s->app.preview.runtime.nodes[2].transform.translation =
        (MtVec2){0.0f, 1.0f};
    s->app.preview.runtime.nodes[2].transform.scale = (MtVec2){2.0f, 2.0f};

    StudioCollider *c_ball = studio_physics_bank_get_or_add(
        &s->physics_bank, 1, (MtVec2){1.0f, 1.0f});
    StudioCollider *c_floor = studio_physics_bank_get_or_add(
        &s->physics_bank, 2, (MtVec2){4.0f, 1.0f});
    StudioCollider *c_trig = studio_physics_bank_get_or_add(
        &s->physics_bank, 3, (MtVec2){2.0f, 2.0f});
    ok = ok && c_ball && c_floor && c_trig;
    if (ok) {
      c_ball->shape = STUDIO_COLLIDER_CIRCLE;
      c_ball->body_type = STUDIO_BODY_DYNAMIC;
      c_ball->radius = 0.5f;
      c_ball->gravity_scale = 1.0f;
      c_ball->restitution = 0.0f;
      c_floor->body_type = STUDIO_BODY_STATIC;
      c_floor->size = (MtVec2){4.0f, 1.0f};
      c_trig->body_type = STUDIO_BODY_STATIC;
      c_trig->is_trigger = true;
      c_trig->size = (MtVec2){2.0f, 2.0f};

      studio_physics_runtime_start(s);
      bool saw_solid_floor = false;
      bool saw_trigger = false;
      for (int t = 0; t < 10; ++t) {
        studio_physics_runtime_step(s, 16666667ULL);
        for (int ci = 0; ci < s->debug_contact_count; ++ci) {
          const StudioPhysicsContact *ct = &s->debug_contacts[ci];
          if (!ct->is_trigger && ct->normal.y > 0.5f)
            saw_solid_floor = true;
          if (ct->is_trigger)
            saw_trigger = true;
        }
      }
      studio_physics_runtime_stop(s);
      ok = ok && saw_solid_floor && saw_trigger && s->debug_contact_count == 0;
    }
  }
  studio_physics_runtime_stop(s);
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.playing = false;
  studio_physics_runtime_free(s);
  studio_physics_bank_free(&s->physics_bank);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  if (ok)
    puts(
        "STUDIO_PHYSICS_D23_OK solid_contact=1 trigger_contact=1 stop_clear=1");
  return ok;
}

static bool setup_timeline_parity_studio(Studio *s) {
  if (!studio_edit_init(s))
    return false;
  s->app.playing = true;
  s->app.preview.mode = MT_PREVIEW_PLAYING;
  s->app.preview.runtime.nodes =
      calloc(1, sizeof *s->app.preview.runtime.nodes);
  if (!s->app.preview.runtime.nodes)
    return false;
  s->app.preview.runtime.count = s->app.preview.runtime.capacity = 1;
  s->app.preview.runtime.nodes[0].id = 1;
  StudioNodeTimeline *nt =
      studio_timeline_bank_get_or_add(&s->timeline_bank, 1);
  if (!nt)
    return false;
  nt->duration_ms = 1000U;
  nt->loop = true;
  const bool k_ok =
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 0U, 0.0f,
                                    STUDIO_EASE_LINEAR) >= 0 &&
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 1000U,
                                    10.0f, STUDIO_EASE_LINEAR) >= 0 &&
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_ROT], 0U, 0.0f,
                                    STUDIO_EASE_EASE_IN_OUT) >= 0 &&
      studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_ROT], 1000U, 1.5f,
                                    STUDIO_EASE_EASE_IN_OUT) >= 0;
  const bool e_ok =
      studio_anim_events_add(&s->anim_events, 250U, "Hit", "p1") &&
      studio_anim_events_add(&s->anim_events, 750U, "Step", "");
  const bool f_ok =
      studio_fsm_get_or_add(&s->fsm_bank, 1U, "Idle") >= 0 &&
      studio_fsm_add_transition(&s->fsm_bank, 1U, "Idle", "Hit", "Attack") &&
      studio_fsm_add_transition(&s->fsm_bank, 1U, "Attack", "Step", "Run") &&
      studio_fsm_add_transition(&s->fsm_bank, 1U, "Run", "Hit", "Attack");
  if (!(k_ok && e_ok && f_ok))
    return false;
  studio_timeline_runtime_start(s);
  return true;
}

static void free_timeline_parity_studio(Studio *s) {
  studio_timeline_runtime_stop(s);
  studio_timeline_runtime_free(s);
  studio_timeline_bank_free(&s->timeline_bank);
  studio_fsm_free(&s->fsm_bank);
  mt_editor_scene_free(&s->app.preview.runtime);
  s->app.playing = false;
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
}

static bool check_timeline_events_parity_d31(void) {
  Studio *fixed_s = calloc(1, sizeof *fixed_s);
  Studio *paced_s = calloc(1, sizeof *paced_s);
  if (!fixed_s || !paced_s) {
    free(fixed_s);
    free(paced_s);
    return false;
  }
  bool ok = setup_timeline_parity_studio(fixed_s) &&
            setup_timeline_parity_studio(paced_s);

  /* 1. Kayit / geri yukleme + eski event'siz dosya geriye uyumlulugu. */
  const char *tmp_scene = "mathot_timeline_d31_tmp.mtscene";
  const char *tmp_tl = "mathot_timeline_d31_tmp.mtscene.timeline";
  ok = ok && studio_timeline_save_full(&fixed_s->timeline_bank,
                                       &fixed_s->anim_events, tmp_scene);
  StudioTimelineBank loaded_tl = {0};
  StudioAnimEventTrack loaded_ev = {0};
  ok = ok &&
       studio_timeline_load_full(&loaded_tl, &loaded_ev, tmp_scene) == 1 &&
       loaded_tl.count == 1 && loaded_ev.count == 2 &&
       loaded_ev.items[0].time_ms == 250U &&
       SDL_strcmp(loaded_ev.items[0].event_name, "Hit") == 0 &&
       SDL_strcmp(loaded_ev.items[0].payload, "p1") == 0 &&
       loaded_ev.items[1].time_ms == 750U &&
       SDL_strcmp(loaded_ev.items[1].event_name, "Step") == 0 &&
       loaded_ev.items[1].payload[0] == '\0';
  studio_timeline_bank_free(&loaded_tl);

  FILE *leg = fopen(tmp_tl, "w");
  if (leg) {
    fputs("mathot-timeline-v1\nitems=1\nnode|1|1000|1\nkey|0|0|0.0|0\n", leg);
    fclose(leg);
    StudioTimelineBank leg_tl = {0};
    StudioAnimEventTrack leg_ev = {.count = 5};
    ok = ok && studio_timeline_load_full(&leg_tl, &leg_ev, tmp_scene) == 1 &&
         leg_tl.count == 1 && leg_ev.count == 0;
    studio_timeline_bank_free(&leg_tl);
  } else {
    ok = false;
  }
  remove(tmp_tl);

  /* 2. Sabit 78 tick vs degisken kare sureleriyle 52 kare = birebir 78 tick. */
  if (ok) {
    bool saw_attack_1 = false;
    bool saw_run = false;
    bool saw_attack_2 = false;
    for (int t = 0; t < 78; ++t) {
      studio_timeline_runtime_step(fixed_s, STUDIO_TICK_NS);
      const char *st = studio_fsm_state(&fixed_s->fsm_bank, 1U);
      if (st && SDL_strcmp(st, "Attack") == 0 && !saw_run)
        saw_attack_1 = true;
      if (st && SDL_strcmp(st, "Run") == 0 && saw_attack_1)
        saw_run = true;
      if (st && SDL_strcmp(st, "Attack") == 0 && saw_run)
        saw_attack_2 = true;
    }
    for (int f = 0; f < 52; ++f) {
      ok = ok &&
           studio_project_advance(paced_s, studio_test_frame_duration(f), 0, 0);
    }
    const MtEditorNode *fn = &fixed_s->app.preview.runtime.nodes[0];
    const MtEditorNode *pn = &paced_s->app.preview.runtime.nodes[0];
    const char *fs = studio_fsm_state(&fixed_s->fsm_bank, 1U);
    const char *ps = studio_fsm_state(&paced_s->fsm_bank, 1U);
    ok = ok && saw_attack_1 && saw_run && saw_attack_2 && fs && ps &&
         SDL_strcmp(fs, "Attack") == 0 && SDL_strcmp(ps, "Attack") == 0 &&
         fixed_s->tl_playhead_ms == paced_s->tl_playhead_ms &&
         fabsf(fn->transform.translation.x - pn->transform.translation.x) <
             1e-5f &&
         fabsf(fn->transform.radians - pn->transform.radians) < 1e-5f;
  }

  free_timeline_parity_studio(fixed_s);
  free_timeline_parity_studio(paced_s);

  /* 3. t=0 tek tetikleme, shake+burst ayni kare ve bozuk .timeline reddi */
  if (ok) {
    static const char *const kBadFiles[] = {
        "mathot-timeline-v1\nitems=1\nnode|1|1000|1\nkey|0|500|2.5|2extra\n",
        "mathot-timeline-v1\nitems=2\nnode|1|1000|1\nnode|1|500|0\n",
        "mathot-timeline-v1\nitems=1\nnode|1|1000|1\nkey|0|0|1.0|5\n",
    };
    for (size_t bi = 0; ok && bi < sizeof(kBadFiles) / sizeof(kBadFiles[0]);
         ++bi) {
      FILE *bf = fopen(tmp_tl, "w");
      if (!bf) {
        ok = false;
        break;
      }
      fputs(kBadFiles[bi], bf);
      fclose(bf);
      StudioTimelineBank keep = {0};
      StudioNodeTimeline *kn = studio_timeline_bank_get_or_add(&keep, 77U);
      ok = kn != NULL &&
           studio_timeline_load_full(&keep, NULL, tmp_scene) == -1 &&
           keep.count == 1 && keep.items[0].node_id == 77U;
      studio_timeline_bank_free(&keep);
    }
    remove(tmp_tl);
  }
  if (ok) {
    Studio *fx_s = calloc(1, sizeof *fx_s);
    if (!fx_s || !studio_edit_init(fx_s)) {
      free(fx_s);
      ok = false;
    } else {
      MtEditorNode hero = {.id = 10U,
                           .visible = true,
                           .name = "Hero",
                           .transform = {.scale = {1.0f, 1.0f}}};
      ok = mt_editor_scene_add(&fx_s->app.scene, hero) == MT_SUCCESS;
      StudioNodeTimeline *nt =
          studio_timeline_bank_get_or_add(&fx_s->timeline_bank, 10U);
      StudioParticleEmitter em =
          studio_particle_preset(STUDIO_PARTICLE_EXPLOSION);
      em.node_id = 10U;
      ok = ok && nt != NULL &&
           studio_particles_add_emitter(&fx_s->particle_bank, em) == 0;
      if (ok) {
        nt->duration_ms = 500U;
        nt->loop = false;
        ok = studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 0U,
                                           0.0f, STUDIO_EASE_LINEAR) >= 0 &&
             studio_timeline_track_set_key(&nt->tracks[STUDIO_PROP_POS_X], 500U,
                                           5.0f, STUDIO_EASE_LINEAR) >= 0 &&
             studio_anim_events_add(&fx_s->anim_events, 0U, "Start", "") &&
             studio_anim_events_add(&fx_s->anim_events, 100U, "Boom",
                                    "shake=0.80,burst=0:10") &&
             studio_anim_events_add(&fx_s->anim_events, 100U, "Boom",
                                    "shake=0.80,burst=0:10") &&
             studio_runtime_start_play(fx_s);
      }
      for (int f = 1; ok && f <= 10; ++f) {
        ok = studio_project_advance(fx_s, STUDIO_TICK_NS, 0, 0);
        if (f == 1) {
          ok = ok && fx_s->anim_events_fired_total == 1U;
        } else if (f == 5) {
          ok = ok && fx_s->anim_events_fired_total == 1U &&
               fx_s->cam_shake_start_frame == 0U &&
               fx_s->particle_burst_start_frame == 0U &&
               fx_s->particle_bank.active_count == 0;
        } else if (f == 6) {
          ok = ok && fx_s->anim_events_fired_total == 2U &&
               fx_s->cam_shake_start_frame == 6U &&
               fx_s->particle_burst_start_frame == 6U &&
               fx_s->particle_bank.active_count == 10 &&
               hypotf(fx_s->camera2d.shake_offset.x,
                      fx_s->camera2d.shake_offset.y) > 0.0f;
        }
      }
      studio_timeline_runtime_stop(fx_s);
      studio_timeline_runtime_free(fx_s);
      studio_timeline_bank_free(&fx_s->timeline_bank);
      studio_particles_free(&fx_s->particle_bank);
      studio_edit_free(fx_s);
      studio_runtime_shutdown(fx_s);
      SDL_free(fx_s->tree_workspace);
      SDL_free(fx_s->multi_sel);
      SDL_free(fx_s->tree_collapsed);
      SDL_free(fx_s->locked_ids);
      free(fx_s);
    }
  }
  if (ok)
    puts("STUDIO_TIMELINE_D31_OK save_reload=1 legacy_ok=1 ms_parity=1 "
         "events_wrap=1");
  return ok;
}

static bool check_audio_mixer_studio_d32(void) {
  StudioAudioMixer mx;
  studio_audio_mixer_init(&mx);
  mx.buses[STUDIO_BUS_MASTER].volume = 1.0f;
  mx.buses[STUDIO_BUS_MUSIC].volume = 0.8f;
  mx.buses[STUDIO_BUS_SFX].volume = 0.9f;
  mx.buses[STUDIO_BUS_UI].volume = 0.7f;
  mx.duck_music = true;

  bool ok =
      fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) - 0.8f) < 1e-4f;
  /* 1. SFX aktivitesi muzigi 0.35x kismali, zamanla eski seviyesine donmeli. */
  mx.bus_activity[STUDIO_BUS_SFX] = 0.8f;
  ok = ok && fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) -
                   0.8f * 0.35f) < 1e-4f;
  studio_audio_mixer_step(&mx, 0.5f);
  ok = ok && mx.bus_activity[STUDIO_BUS_SFX] < 0.01f &&
       fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_MUSIC) - 0.8f) < 1e-4f;

  /* 2. Solo/Mute + Music loop ve UI cue baglama. */
  mx.buses[STUDIO_BUS_UI].solo = true;
  ok = ok && studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_SFX) == 0.0f &&
       fabsf(studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_UI) - 0.7f) < 1e-4f;
  mx.buses[STUDIO_BUS_UI].solo = false;
  mx.buses[STUDIO_BUS_MASTER].muted = true;
  ok = ok && studio_audio_mixer_bus_gain(&mx, STUDIO_BUS_UI) == 0.0f;
  mx.buses[STUDIO_BUS_MASTER].muted = false;

  StudioAudioCue mc = {.bus = STUDIO_BUS_MUSIC,
                       .volume = 0.85f,
                       .pitch = 1.0f,
                       .spatial_radius = 0.0f,
                       .loop = true};
  SDL_strlcpy(mc.event_name, "Music", sizeof mc.event_name);
  SDL_strlcpy(mc.asset_path, "audio/bgm.wav", sizeof mc.asset_path);
  StudioAudioCue uc = {.bus = STUDIO_BUS_UI,
                       .volume = 0.6f,
                       .pitch = 1.2f,
                       .spatial_radius = 0.0f,
                       .loop = false};
  SDL_strlcpy(uc.event_name, "Click", sizeof uc.event_name);
  SDL_strlcpy(uc.asset_path, "audio/click.wav", sizeof uc.asset_path);
  ok = ok && studio_audio_mixer_set_cue(&mx, mc) >= 0 &&
       studio_audio_mixer_set_cue(&mx, uc) >= 0;

  /* 3. .audio gidis-donus + duck= icermeyen eski v1 dosya uyumlulugu. */
  const char *tmp_scene = "mathot_audio_d32_tmp.mtscene";
  const char *tmp_aud = "mathot_audio_d32_tmp.mtscene.audio";
  ok = ok && studio_audio_mixer_save(&mx, tmp_scene);
  StudioAudioMixer loaded;
  studio_audio_mixer_init(&loaded);
  ok = ok && studio_audio_mixer_load(&loaded, tmp_scene) == 1 &&
       loaded.duck_music && loaded.cue_count == 2;
  const int mci = studio_audio_mixer_find_cue(&loaded, "Music");
  const int uci = studio_audio_mixer_find_cue(&loaded, "Click");
  ok = ok && mci >= 0 && loaded.cues[mci].loop &&
       loaded.cues[mci].bus == STUDIO_BUS_MUSIC && uci >= 0 &&
       !loaded.cues[uci].loop && loaded.cues[uci].bus == STUDIO_BUS_UI &&
       fabsf(loaded.cues[uci].pitch - 1.2f) < 1e-3f;
  studio_audio_mixer_free(&loaded);

  FILE *leg = fopen(tmp_aud, "w");
  if (leg) {
    fputs("mathot-audio-v1\nbus=0 1.000 0 0\nbus=1 0.750 0 0\n", leg);
    fclose(leg);
    StudioAudioMixer leg_mx;
    studio_audio_mixer_init(&leg_mx);
    ok = ok && studio_audio_mixer_load(&leg_mx, tmp_scene) == 1 &&
         !leg_mx.duck_music;
    studio_audio_mixer_free(&leg_mx);
  } else {
    ok = false;
  }
  remove(tmp_aud);

  /* 4. Aygitsiz karisim istatistigi, solo ve siki .audio ayristirma reddi. */
  const float src_tone[8] = {0.5f,  0.5f,  -0.5f,  -0.5f,
                             0.25f, 0.25f, -0.25f, -0.25f};
  float mix_a[8] = {0};
  float mix_b[8] = {0};
  float mix_left[8] = {0};
  float mix_right[8] = {0};
  const StudioStereoGain g_sfx = {0.6f, 0.6f};
  studio_audio_mix_add_stereo(mix_a, src_tone, 4, g_sfx);
  studio_audio_mix_add_stereo(mix_b, src_tone, 4, g_sfx);
  StudioAudioMixStats st_a = {0}, st_b = {0}, st_l = {0}, st_r = {0};
  studio_audio_mix_stats(mix_a, 4, &st_a);
  studio_audio_mix_stats(mix_b, 4, &st_b);
  studio_audio_mix_add_stereo(mix_left, src_tone, 4,
                              (StudioStereoGain){0.8f, 0.2f});
  studio_audio_mix_add_stereo(mix_right, src_tone, 4,
                              (StudioStereoGain){0.2f, 0.8f});
  studio_audio_mix_stats(mix_left, 4, &st_l);
  studio_audio_mix_stats(mix_right, 4, &st_r);
  ok = ok && st_a.sample_hash == st_b.sample_hash &&
       fabsf(st_a.balance) < 1e-5f && st_l.balance < -0.5f &&
       st_r.balance > 0.5f;

  static const char *const kBadAudio[] = {
      "mathot-audio-v1\nduck=1junk\n",
      "mathot-audio-v1\nbus=1 1.500 0 0\n",
      "mathot-audio-v1\nbus=2 0.500 2 0\n",
      "mathot-audio-v1\ncue=Hit|assets/a.wav|2|0.8|1.0|10.0|0junk\n",
  };
  for (size_t i = 0; i < SDL_arraysize(kBadAudio); ++i) {
    FILE *bf = fopen(tmp_aud, "wb");
    if (!bf) {
      ok = false;
      break;
    }
    fputs(kBadAudio[i], bf);
    fclose(bf);
    StudioAudioMixer bad_mx;
    studio_audio_mixer_init(&bad_mx);
    bad_mx.buses[STUDIO_BUS_SFX].volume = 0.42f;
    ok = ok && studio_audio_mixer_load(&bad_mx, tmp_scene) == -1 &&
         fabsf(bad_mx.buses[STUDIO_BUS_SFX].volume - 0.42f) < 1e-4f;
    studio_audio_mixer_free(&bad_mx);
    remove(tmp_aud);
  }

  studio_audio_mixer_free(&mx);
  if (ok)
    puts("STUDIO_AUDIO_D32_OK buses=4 duck=1 loop_cue=1 legacy_io=1");
  return ok;
}

static bool check_empty_boot_and_hub_d151(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  s->drag_asset = -1;
  s->selected_asset = -1;
  s->selected_atlas = -1;
  s->field = -1;
  s->edit_field = -1;
  s->hub_open = true;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init_empty(&s->app, 960, 660) == MT_SUCCESS &&
            mt_editor_app_layout(960, 660, &s->layout) == MT_SUCCESS &&
            editor_empty_scene(s);
  if (ok) {
    SDL_strlcpy(s->edit->hub_recent_path, "/tmp/mathot_d151_recent_none.txt",
                sizeof(s->edit->hub_recent_path));
    studio_hub_init(s);
    ok = s->app.scene.count == 0U && s->app.selected == SIZE_MAX &&
         s->app.rule_count == 0U && s->studio_rule_count == 0 &&
         s->game_ui.count == 0 && s->valley.id == 0U && s->builtin_count == 0 &&
         s->count == 0 && !s->sky && !s->has_project &&
         !s->sample_scene_loaded && !studio_hub_can_close(s);
  }
  if (ok) {
    /* Esc, Ctrl+Shift+H, and HUB_CLOSE must not reveal a hidden sample world.
     */
    ok = studio_hub_key(s, SDLK_ESCAPE, 0) && s->hub_open &&
         s->app.scene.count == 0U && !s->sample_scene_loaded;
    ok = ok && studio_hub_key(s, SDLK_H, SDL_KMOD_CTRL | SDL_KMOD_SHIFT) &&
         s->hub_open && s->app.scene.count == 0U;
    ok = ok && studio_hub_activate(s, (Hit){.action = HUB_CLOSE}) &&
         s->hub_open && s->app.scene.count == 0U;
  }
  if (ok) {
    /* Missing project open must fail safely without creating files. */
    const char *missing = "/tmp/mathot_d151_nonexistent_project";
    (void)SDL_RemovePath(missing);
    ok = !studio_open_project(s, missing) && s->hub_open && !s->has_project &&
         s->app.scene.count == 0U && !SDL_GetPathInfo(missing, NULL);
  }
  if (ok) {
    /* Explicit Sample Scene selection loads 7 sample nodes + data-driven
     * score var, rules, goal timeline, and HUD binding, and closes Hub. */
    ok = studio_hub_activate(s, (Hit){.action = HUB_LOAD_SAMPLE}) &&
         !s->hub_open && !s->has_project && s->sample_scene_loaded && s->sky &&
         s->app.scene.count == 7U && s->var_store.count == 1U &&
         s->studio_rule_count == 3 && s->timeline_bank.count == 1 &&
         s->game_ui.count == 1 && s->game_ui.bindings.count == 1U &&
         studio_hub_can_close(s);
  }
  if (ok) {
    /* Reopening Hub and pressing Esc returns to the active sample workspace. */
    studio_hub_open(s);
    ok = s->hub_open && studio_hub_key(s, SDLK_ESCAPE, 0) && !s->hub_open &&
         s->app.scene.count == 7U;
  }
  if (ok) {
    /* Resetting back to empty scene clears nodes, vars, rules, timelines, HUD.
     */
    ok = editor_empty_scene(s) && s->app.scene.count == 0U &&
         s->var_store.count == 0U && s->score_var_id == 0U &&
         s->studio_rule_count == 0 && s->timeline_bank.count == 0 &&
         s->game_ui.count == 0 && s->game_ui.bindings.count == 0U &&
         !s->sample_scene_loaded && !s->sky && !studio_hub_can_close(s);
  }
  if (ok) {
    /* D17.1: CLI startup mode resolution (arg-less, --hub, direct dir,
     * .mtproj, --project, --new-project). */
    char *const argv_empty[] = {"mathot-editor"};
    char *const argv_hub[] = {"mathot-editor", "--hub"};
    char *const argv_compact[] = {"mathot-editor", "--compact"};
    char *const argv_dir[] = {"mathot-editor", "/tmp/my_game"};
    char *const argv_mtproj[] = {"mathot-editor",
                                 "/tmp/my_game/project.mtproj"};
    char *const argv_flag[] = {"mathot-editor", "--project", "/tmp/my_game"};
    char *const argv_new[] = {"mathot-editor", "--new-project", "/tmp/new_g",
                              "NewGame"};
    StudioStartupCli cli = {0};
    studio_parse_startup_cli(1, argv_empty, &cli);
    ok = cli.hub_open && cli.interactive && !cli.open_proj_cli && !cli.compact;
    studio_parse_startup_cli(2, argv_hub, &cli);
    ok = ok && cli.hub_open && cli.interactive && !cli.open_proj_cli;
    studio_parse_startup_cli(2, argv_compact, &cli);
    ok = ok && cli.hub_open && cli.compact && cli.interactive;
    studio_parse_startup_cli(2, argv_dir, &cli);
    ok = ok && !cli.hub_open && cli.open_proj_cli && cli.interactive &&
         cli.project_path && SDL_strcmp(cli.project_path, "/tmp/my_game") == 0;
    studio_parse_startup_cli(2, argv_mtproj, &cli);
    ok = ok && !cli.hub_open && cli.open_proj_cli && cli.project_path &&
         SDL_strcmp(cli.project_path, "/tmp/my_game/project.mtproj") == 0;
    studio_parse_startup_cli(3, argv_flag, &cli);
    ok = ok && !cli.hub_open && cli.open_proj_cli && cli.project_path &&
         SDL_strcmp(cli.project_path, "/tmp/my_game") == 0;
    studio_parse_startup_cli(4, argv_new, &cli);
    ok = ok && !cli.hub_open && cli.new_proj_cli && cli.project_path &&
         cli.project_name && SDL_strcmp(cli.project_name, "NewGame") == 0;
  }
  if (ok) {
    /* D17.1: Missing recent project click in standalone Hub keeps Hub open with
     * error status, and Close Project returns cleanly to standalone Hub. */
    const char *missing = "/tmp/mathot_d151_nonexistent_project";
    studio_hub_open(s);
    s->edit->hub_recent = (MtHubRecentList){0};
    ok = mt_editor_hub_recent_record(&s->edit->hub_recent, missing, 10ULL) ==
             MT_SUCCESS &&
         studio_hub_activate(s, (Hit){.action = HUB_OPEN_RECENT, .index = 0}) &&
         s->hub_open && s->edit->hub_status_error && !s->has_project &&
         s->app.scene.count == 0U && !SDL_GetPathInfo(missing, NULL);
    ok = ok && studio_hub_activate(s, (Hit){.action = HUB_LOAD_SAMPLE}) &&
         !s->hub_open && s->sample_scene_loaded && studio_close_project(s) &&
         s->hub_open && !s->has_project && !s->sample_scene_loaded &&
         s->app.scene.count == 0U && !studio_hub_can_close(s);
  }
  if (ok)
    puts("STUDIO_EMPTY_BOOT_D151_OK empty=1 esc_blocked=1 sample_explicit=1 "
         "missing_safe=1 standalone_hub_d171=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

static void d155_c23_on_step(void *ctx, float dt) {
  MtSdk2D *sdk = (MtSdk2D *)ctx;
  (void)dt;
  if (!sdk || !sdk->var_find || !sdk->var_set_f32 || !sdk->var_set_bool)
    return;
  const uint64_t hp_id = sdk->var_find(sdk, "vitality");
  const uint64_t warn_id = sdk->var_find(sdk, "low_hp_flag");
  if (hp_id != 0U)
    (void)sdk->var_set_f32(sdk, hp_id, 20.0f);
  if (warn_id != 0U)
    (void)sdk->var_set_bool(sdk, warn_id, true);
  if (sdk->score_add)
    sdk->score_add(sdk, 5);
}

static bool check_hud_bindings_same_frame_d155(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  s->drag_asset = -1;
  s->selected_asset = -1;
  s->selected_atlas = -1;
  s->field = -1;
  s->edit_field = -1;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init_empty(&s->app, 960, 660) == MT_SUCCESS &&
            mt_editor_app_layout(960, 660, &s->layout) == MT_SUCCESS &&
            editor_empty_scene(s);

  /* 1. Empty scene in Play: 0 HUD widgets, 0 auto score var, 0 HUD rect. */
  if (ok) {
    ok = studio_runtime_start_play(s) && s->game_ui.count == 0 &&
         s->var_store.count == 0U && s->score_var_id == 0U &&
         s->last_hud_rect.width == 0.0f;
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }

  /* 2. Define typed variables + UI v2 text/bar/visible bindings + rename. */
  uint64_t score_id = 0U;
  uint64_t hp_id = 0U;
  uint64_t warn_id = 0U;
  uint32_t lbl_id = 0U;
  uint32_t bar_id = 0U;
  uint32_t warn_w_id = 0U;
  uint32_t cmp_w_id = 0U;
  if (ok) {
    ok = mt_var_define(&s->var_store,
                       &(MtVarSpec){.name = "score",
                                    .scope = MT_VAR_SCOPE_SCENE,
                                    .type = MT_VAR_INT64,
                                    .initial_value = mt_var_value_int64(10)},
                       &score_id) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.name = "hp",
                                    .scope = MT_VAR_SCOPE_SCENE,
                                    .type = MT_VAR_FLOAT,
                                    .initial_value = mt_var_value_float(80.0f)},
                       &hp_id) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.name = "low_hp_flag",
                                    .scope = MT_VAR_SCOPE_SCENE,
                                    .type = MT_VAR_BOOL,
                                    .initial_value = mt_var_value_bool(false)},
                       &warn_id) == MT_SUCCESS;
    s->score_var_id = score_id;
  }
  if (ok) {
    lbl_id = studio_game_ui_add(&s->game_ui,
                                (StudioUiWidget){.kind = STUDIO_UI_LABEL,
                                                 .w = 140.0f,
                                                 .h = 24.0f,
                                                 .visible = true,
                                                 .name = "ScoreLbl",
                                                 .text = "init"});
    bar_id = studio_game_ui_add(&s->game_ui,
                                (StudioUiWidget){.kind = STUDIO_UI_PROGRESS,
                                                 .w = 160.0f,
                                                 .h = 20.0f,
                                                 .min_value = 0.0f,
                                                 .max_value = 100.0f,
                                                 .visible = true,
                                                 .name = "HpBar"});
    warn_w_id = studio_game_ui_add(&s->game_ui,
                                   (StudioUiWidget){.kind = STUDIO_UI_LABEL,
                                                    .w = 100.0f,
                                                    .h = 20.0f,
                                                    .visible = false,
                                                    .name = "WarnLbl",
                                                    .text = "LOW HP"});
    cmp_w_id = studio_game_ui_add(&s->game_ui,
                                  (StudioUiWidget){.kind = STUDIO_UI_LABEL,
                                                   .w = 100.0f,
                                                   .h = 20.0f,
                                                   .visible = false,
                                                   .name = "GoalLbl",
                                                   .text = "BONUS"});
    ok = lbl_id != 0U && bar_id != 0U && warn_w_id != 0U && cmp_w_id != 0U;
  }
  if (ok) {
    const MtHudBinding b_txt = {.widget_id = lbl_id,
                                .kind = MT_HUD_BIND_TEXT,
                                .var_id = score_id,
                                .format = "@menu.score {value}"};
    const MtHudBinding b_bar = {
        .widget_id = bar_id,
        .kind = MT_HUD_BIND_BAR,
        .var_id = hp_id,
        .bar_range = {.min_value = 0.0f, .max_value = 100.0f}};
    const MtHudBinding b_vis = {.widget_id = warn_w_id,
                                .kind = MT_HUD_BIND_VISIBLE,
                                .var_id = warn_id,
                                .vis_mode = MT_HUD_VIS_BOOL};
    const MtHudBinding b_cmp = {.widget_id = cmp_w_id,
                                .kind = MT_HUD_BIND_VISIBLE,
                                .var_id = score_id,
                                .vis_mode = MT_HUD_VIS_COMPARE,
                                .cmp_type = MT_VAR_INT64,
                                .cmp_op = MT_RULE_CMP_GE,
                                .cmp_int = 25};
    ok = mt_hud_bank_set(&s->game_ui.bindings, &b_txt) == MT_SUCCESS &&
         mt_hud_bank_set(&s->game_ui.bindings, &b_bar) == MT_SUCCESS &&
         mt_hud_bank_set(&s->game_ui.bindings, &b_vis) == MT_SUCCESS &&
         mt_hud_bank_set(&s->game_ui.bindings, &b_cmp) == MT_SUCCESS;
  }
  /* Rename "hp" -> "vitality" before Play: ID-based bar binding must hold. */
  if (ok)
    ok = mt_var_rename(&s->var_store, hp_id, "vitality") == MT_SUCCESS;

  /* 3. Script 2.0 rule updates score + var in ONE single fixed step (0 lag). */
  const char *proj_dir = "/tmp/mathot_d155_hud_proj";
  char scripts_dir[256];
  char script_file[300];
  SDL_snprintf(scripts_dir, sizeof scripts_dir, "%s/scripts", proj_dir);
  SDL_snprintf(script_file, sizeof script_file, "%s/hud_step.mt2", scripts_dir);
  if (ok) {
    (void)SDL_CreateDirectory(proj_dir);
    (void)SDL_CreateDirectory(scripts_dir);
    FILE *sf = fopen(script_file, "wb");
    if (sf) {
      fputs("fn bump() -> int {\n"
            "  let s = rule_add_score(15);\n"
            "  let h = rule_var_set(1, 55);\n"
            "  return s + h;\n"
            "}\n",
            sf);
      fclose(sf);
    } else {
      ok = false;
    }
  }
  if (ok) {
    s->has_project = true;
    SDL_strlcpy(s->project_dir, proj_dir, sizeof s->project_dir);
    s->studio_rule_count = 1;
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_CALL_SCRIPT,
                                      .interval_ms = 16U};
    SDL_strlcpy(s->studio_rules[0].payload, "scripts/hud_step.mt2#bump()",
                sizeof s->studio_rules[0].payload);
    ok = studio_runtime_start_play(s);
    const int il = studio_game_ui_find(&s->game_ui, lbl_id);
    const int ib = studio_game_ui_find(&s->game_ui, bar_id);
    const int iw = studio_game_ui_find(&s->game_ui, warn_w_id);
    const int ic = studio_game_ui_find(&s->game_ui, cmp_w_id);
    ok = ok && il >= 0 && ib >= 0 && iw >= 0 && ic >= 0 &&
         strcmp(s->game_ui.items[il].text, "Score 10") == 0 &&
         fabsf(s->game_ui.items[ib].value - 80.0f) < 1e-4f &&
         !s->game_ui.items[iw].visible && !s->game_ui.items[ic].visible;
    /* Single fixed step: Script 2.0 adds +15 (10 -> 25), sets vitality=55,
     * visible >= 25 flips in the EXACT SAME STEP. */
    ok = ok && studio_project_step(s, STUDIO_TICK_NS, 0, 0) &&
         s->rule_script_calls == 1U && s->app.preview_score == 25 &&
         strcmp(s->game_ui.items[il].text, "Score 25") == 0 &&
         fabsf(s->game_ui.items[ib].value - 55.0f) < 1e-4f &&
         s->game_ui.items[ic].visible;

    /* 4. C23 module on_step mutates vitality=20, low_hp_flag=true, score+=5
     * -> reflected in the EXACT SAME studio_project_step (0 lag). */
    s->studio_rule_count = 0;
    const StudioHotModuleApi c23_api = {.abi_version = STUDIO_HOT_ABI_V2,
                                        .on_step = d155_c23_on_step};
    studio_sdk2d_bind_host(s);
    ok = ok &&
         studio_hot_module_bind_api(&s->hot_module, &c23_api, &s->sdk2d_host) &&
         studio_project_step(s, STUDIO_TICK_NS, 0, 0) &&
         s->app.preview_score == 30 &&
         strcmp(s->game_ui.items[il].text, "Score 30") == 0 &&
         fabsf(s->game_ui.items[ib].value - 20.0f) < 1e-4f &&
         s->game_ui.items[iw].visible;
    studio_hot_module_unload(&s->hot_module);
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }

  /* 5. UI v1 bind:score loaded in memory without rewriting file on disk +
   * broken variable ID emits safe diagnostic without crashing. */
  if (ok) {
    char v1_scene[280];
    char v1_ui[300];
    SDL_snprintf(v1_scene, sizeof v1_scene, "%s/legacy.mtscene", proj_dir);
    SDL_snprintf(v1_ui, sizeof v1_ui, "%s.ui", v1_scene);
    const char *v1_text =
        "mathot-ui-v1\ncount=1\nlocale=en\ntext_scale=1.00\n"
        "widget=1|0|1|0|12.00|12.00|140.00|24.00|0.00|100.00|141A26|E6EDF7|1|0|"
        "LegacyScore|bind:score|@menu.score\n";
    FILE *uf = fopen(v1_ui, "wb");
    if (uf) {
      fputs(v1_text, uf);
      fclose(uf);
    } else {
      ok = false;
    }
    StudioGameUiBank legacy_ui;
    studio_game_ui_init(&legacy_ui);
    ok = ok && studio_game_ui_load(&legacy_ui, v1_scene) == 1 &&
         legacy_ui.format_version == 1U && legacy_ui.bindings.count == 1U;
    /* File on disk must remain byte-for-byte v1 untouched. */
    if (ok) {
      FILE *rf = fopen(v1_ui, "rb");
      char verify_buf[512] = {0};
      const size_t got =
          rf ? fread(verify_buf, 1, sizeof(verify_buf) - 1, rf) : 0U;
      if (rf)
        fclose(rf);
      ok = got == strlen(v1_text) && memcmp(verify_buf, v1_text, got) == 0;
    }
    if (ok) {
      /* Add a broken ID binding and confirm safe eval + diagnostic. */
      const MtHudBinding broken = {.widget_id = 1U,
                                   .kind = MT_HUD_BIND_VISIBLE,
                                   .var_id = 77777U,
                                   .vis_mode = MT_HUD_VIS_BOOL};
      ok = mt_hud_bank_set(&legacy_ui.bindings, &broken) == MT_SUCCESS &&
           studio_game_ui_eval_bindings(&legacy_ui, &s->var_store) == 1U &&
           strcmp(legacy_ui.items[0].text, "Score 30") == 0 &&
           legacy_ui.bindings.diag_count == 1U &&
           legacy_ui.bindings.diags[0].diag_kind == MT_HUD_DIAG_MISSING_VAR;
    }
    studio_game_ui_free(&legacy_ui);
    (void)SDL_RemovePath(v1_ui);
  }

  (void)SDL_RemovePath(script_file);
  (void)SDL_RemovePath(scripts_dir);
  (void)SDL_RemovePath(proj_dir);
  if (ok)
    puts("STUDIO_HUD_BIND_D155_OK empty_hud=0 rename=1 script2_same_frame=1 "
         "c23_same_frame=1 v1_mem_only=1 broken_diag=1");
  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

typedef struct {
  const char *path;
  const char *prefix;
} D156PrefixCheck;

typedef struct {
  float mid_goal_y;
  uint64_t hash;
  MtVec2 player_pos;
  MtVec2 goal_pos;
  bool goal_vis;
  int64_t score;
  char hud[96];
} D156RunResult;

static bool d156_file_starts_with(D156PrefixCheck chk) {
  FILE *fp = fopen(chk.path, "rb");
  if (!fp)
    return false;
  char buf[64] = {0};
  const size_t need = strlen(chk.prefix);
  const size_t got = fread(buf, 1, need < sizeof(buf) ? need : sizeof(buf), fp);
  fclose(fp);
  return got == need && memcmp(buf, chk.prefix, need) == 0;
}

static MtEditorNode *d156_find_node(MtEditorScene *sc, uint64_t id) {
  if (!sc || id == 0U)
    return NULL;
  for (size_t i = 0U; i < sc->count; ++i) {
    if (sc->nodes[i].id == id)
      return &sc->nodes[i];
  }
  return NULL;
}

static bool d156_run_sample_script(Studio *s, D156RunResult *out) {
  if (!s || !out || !studio_runtime_start_play(s))
    return false;
  *out = (D156RunResult){0};
  /* Phase 1: 30 ticks right -> Explorer moves, Crystal bobs, no collect yet. */
  for (int k = 0; k < 30; ++k) {
    if (!studio_project_step(s, STUDIO_TICK_NS, 1, 0))
      return false;
  }
  const MtEditorNode *pl_mid = d156_find_node(&s->app.preview.runtime, 7U);
  const MtEditorNode *gl_mid = d156_find_node(&s->app.preview.runtime, 6U);
  if (!pl_mid || !gl_mid)
    return false;
  out->mid_goal_y = gl_mid->transform.translation.y;
  /* Phase 2: move right + up until Explorer reaches Crystal and collects it. */
  for (int k = 0; k < 160; ++k) {
    const int dx = k < 110 ? 1 : 0;
    const int dy = k < 70 ? 1 : 0;
    if (!studio_project_step(s, STUDIO_TICK_NS, dx, dy))
      return false;
  }
  const MtEditorNode *pl_end = d156_find_node(&s->app.preview.runtime, 7U);
  const MtEditorNode *gl_end = d156_find_node(&s->app.preview.runtime, 6U);
  if (!pl_end || !gl_end || s->game_ui.count < 1)
    return false;
  out->hash =
      studio_replay_runtime_hash(&s->app.preview.runtime, s->app.preview_score);
  out->player_pos = pl_end->transform.translation;
  out->goal_pos = gl_end->transform.translation;
  out->goal_vis = gl_end->visible;
  out->score = s->app.preview_score;
  SDL_strlcpy(out->hud, s->game_ui.items[0].text, sizeof out->hud);
  mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;
  return true;
}

static bool check_sample_data_driven_d156(void) {
  Studio *s = calloc(1, sizeof *s);
  Studio *re = calloc(1, sizeof *re);
  if (!s || !re) {
    free(s);
    free(re);
    return false;
  }
  s->drag_asset = -1;
  s->selected_asset = -1;
  s->selected_atlas = -1;
  s->field = -1;
  s->edit_field = -1;
  re->drag_asset = -1;
  re->selected_asset = -1;
  re->selected_atlas = -1;
  re->field = -1;
  re->edit_field = -1;

  bool ok = studio_edit_init(s) && studio_edit_init(re) &&
            mt_editor_app_init_empty(&s->app, 960, 660) == MT_SUCCESS &&
            mt_editor_app_init_empty(&re->app, 960, 660) == MT_SUCCESS &&
            mt_editor_app_layout(960, 660, &s->layout) == MT_SUCCESS &&
            mt_editor_app_layout(960, 660, &re->layout) == MT_SUCCESS &&
            editor_empty_scene(s) && editor_empty_scene(re);

  /* 1. Empty scene guarantee: 0 nodes, 0 vars, 0 rules, 0 timelines, 0 HUD
   * even after stepping Play with non-zero input. */
  if (ok) {
    ok = studio_runtime_start_play(s);
    for (int k = 0; ok && k < 30; ++k)
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 1);
    ok = ok && s->app.scene.count == 0U && s->app.preview.runtime.count == 0U &&
         s->var_store.count == 0U && s->score_var_id == 0U &&
         s->app.rule_count == 0U && s->studio_rule_count == 0 &&
         s->timeline_bank.count == 0 && s->game_ui.count == 0 &&
         s->game_ui.bindings.count == 0U && s->app.preview_score == 0;
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }

  /* 2. Negative path: nodes with literal sprites/player.png and
   * sprites/goal.png filenames but NO rules, NO timeline, NO HUD must produce
   * zero automatic movement, zero goal bobbing, zero collection, zero score. */
  if (ok) {
    const MtEditorNode pnode = {
        .id = 1U,
        .name = "PlainPlayer",
        .asset = "sprites/player.png",
        .transform = {.scale = {1.5f, 1.5f}, .translation = {-1.0f, 0.25f}},
        .visible = true};
    const MtEditorNode gnode = {
        .id = 2U,
        .name = "PlainGoal",
        .asset = "sprites/goal.png",
        .transform = {.scale = {1.5f, 1.5f}, .translation = {-0.75f, 0.25f}},
        .visible = true};
    ok = mt_editor_scene_add(&s->app.scene, pnode) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, gnode) == MT_SUCCESS &&
         studio_runtime_start_play(s);
    for (int k = 0; ok && k < 60; ++k)
      ok = studio_project_step(s, STUDIO_TICK_NS, 1, 1);
    if (ok) {
      const MtEditorNode *rp = d156_find_node(&s->app.preview.runtime, 1U);
      const MtEditorNode *rg = d156_find_node(&s->app.preview.runtime, 2U);
      ok = rp != NULL && rg != NULL &&
           fabsf(rp->transform.translation.x - (-1.0f)) < 1e-6f &&
           fabsf(rp->transform.translation.y - 0.25f) < 1e-6f &&
           fabsf(rg->transform.translation.x - (-0.75f)) < 1e-6f &&
           fabsf(rg->transform.translation.y - 0.25f) < 1e-6f && rg->visible &&
           s->app.preview_score == 0 && s->var_store.count == 0U &&
           s->game_ui.count == 0 && s->last_hud_rect.width == 0.0f;
    }
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }

  /* 3. Positive path: Sample scene runs purely from its own data (MtVarStore,
   * mathot-rules-v3, StudioTimelineBank, MtHudBindBank). */
  D156RunResult orig = {0};
  if (ok) {
    ok = editor_load_sample_scene(s) && s->app.scene.count == 7U &&
         s->var_store.count == 1U && s->score_var_id != 0U &&
         s->studio_rule_count == 3 && s->timeline_bank.count == 1 &&
         s->game_ui.count == 1 && s->game_ui.bindings.count == 1U &&
         strcmp(s->game_ui.items[0].text, "Score 0") == 0 && !studio_dirty(s);
  }
  if (ok) {
    ok = d156_run_sample_script(s, &orig) && orig.player_pos.x > 3.0f &&
         orig.player_pos.y > 0.5f && fabsf(orig.mid_goal_y - 1.31f) > 0.05f &&
         !orig.goal_vis && orig.score == 10 &&
         strcmp(orig.hud, "Score 10") == 0;
    const MtVarEntry *sv = mt_var_get(&s->var_store, s->score_var_id);
    ok = ok && sv != NULL && sv->type == MT_VAR_INT64 &&
         sv->current_value.as_int64 == 10;
  }

  /* 4. Rename sprites/player.png -> sprites/hero_renamed.png and
   * sprites/goal.png -> sprites/orb_renamed.png, save bundle to disk, reload
   * into a fresh Studio/Player-equivalent instance, and verify exact parity. */
  const char *sc = "/tmp/mathot_d156_renamed.mtscene";
  static const char *const kSideSuffixes[] = {
      "", ".tiles", ".rules", ".anim", ".fx", ".timeline", ".ui"};
  if (ok) {
    MtEditorNode *goal_n = d156_find_node(&s->app.scene, 6U);
    MtEditorNode *player_n = d156_find_node(&s->app.scene, 7U);
    ok = goal_n != NULL && player_n != NULL;
    if (ok) {
      SDL_strlcpy(goal_n->asset, "sprites/orb_renamed.png",
                  sizeof goal_n->asset);
      SDL_strlcpy(player_n->asset, "sprites/hero_renamed.png",
                  sizeof player_n->asset);
      ok = studio_save_bundle(s, sc) == STUDIO_SAVE_OK;
    }
  }
  if (ok) {
    char rules_p[128];
    char ui_p[128];
    SDL_snprintf(rules_p, sizeof rules_p, "%s.rules", sc);
    SDL_snprintf(ui_p, sizeof ui_p, "%s.ui", sc);
    ok = d156_file_starts_with((D156PrefixCheck){
             .path = rules_p, .prefix = "mathot-rules-v3\n"}) &&
         d156_file_starts_with(
             (D156PrefixCheck){.path = ui_p, .prefix = "mathot-ui-v2\n"});
  }
  if (ok) {
    MtEditorScene loaded = {0};
    mt_editor_scene_init(&loaded);
    ok = mt_editor_scene_load(sc, &loaded) == MT_SUCCESS;
    if (ok) {
      mt_editor_scene_free(&re->app.scene);
      re->app.scene = loaded;
      ok = studio_rules_load(re->studio_rules, STUDIO_RULES_MAX, sc,
                             &re->studio_rule_count) == 1 &&
           studio_timeline_load_full(&re->timeline_bank, &re->anim_events,
                                     sc) == 1 &&
           studio_game_ui_load(&re->game_ui, sc) == 1 &&
           studio_fx_load(&re->fx, sc) == 1 &&
           studio_tiles_load(&re->tiles, sc) == 1;
      if (ok)
        studio_tiles_sync(re);
    } else {
      mt_editor_scene_free(&loaded);
    }
  }
  if (ok) {
    D156RunResult ren = {0};
    ok = d156_run_sample_script(re, &ren) &&
         fabsf(ren.mid_goal_y - orig.mid_goal_y) < 1e-6f &&
         ren.hash == orig.hash &&
         fabsf(ren.player_pos.x - orig.player_pos.x) < 1e-6f &&
         fabsf(ren.player_pos.y - orig.player_pos.y) < 1e-6f &&
         fabsf(ren.goal_pos.x - orig.goal_pos.x) < 1e-6f &&
         fabsf(ren.goal_pos.y - orig.goal_pos.y) < 1e-6f &&
         ren.goal_vis == orig.goal_vis && ren.score == orig.score &&
         strcmp(ren.hud, orig.hud) == 0;
  }
  for (size_t i = 0; i < SDL_arraysize(kSideSuffixes); ++i) {
    char p[128];
    SDL_snprintf(p, sizeof p, "%s%s", sc, kSideSuffixes[i]);
    (void)SDL_RemovePath(p);
  }
  if (ok)
    puts("STUDIO_SAMPLE_DATA_D156_OK empty=1 negative_no_magic=1 sample_flow=1 "
         "rename_parity=1 v3_rules=1 v2_ui=1");

  mt_editor_app_shutdown(&re->app);
  studio_edit_free(re);
  studio_runtime_shutdown(re);
  SDL_free(re->tree_workspace);
  SDL_free(re->multi_sel);
  SDL_free(re->tree_collapsed);
  SDL_free(re->locked_ids);
  free(re);

  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  SDL_free(s->tree_workspace);
  SDL_free(s->multi_sel);
  SDL_free(s->tree_collapsed);
  SDL_free(s->locked_ids);
  free(s);
  return ok;
}

typedef struct {
  int count;
} D157DirCount;

static SDL_EnumerationResult SDLCALL d157_count_cb(void *ud,
                                                   const char *dirname,
                                                   const char *fname) {
  (void)dirname;
  (void)fname;
  D157DirCount *c = (D157DirCount *)ud;
  c->count++;
  return SDL_ENUM_CONTINUE;
}

static int d157_dir_entry_count(const char *dir) {
  D157DirCount c = {0};
  if (!SDL_EnumerateDirectory(dir, d157_count_cb, &c))
    return -1;
  return c.count;
}

static bool d157_write_file(const char *path, const void *data, size_t len) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok =
      (len == 0U || fwrite(data, 1U, len, fp) == len) && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool d157_file_equals(const char *path, const void *data, size_t len) {
  size_t got = 0U;
  void *raw = SDL_LoadFile(path, &got);
  const bool eq = raw != NULL && got == len &&
                  (len == 0U || SDL_memcmp(raw, data, len) == 0);
  SDL_free(raw);
  return eq;
}

static bool d157_write_checked(const char *path, const char *tag,
                               const char *body, char *out_buf, size_t cap,
                               size_t *out_len) {
  const uint64_t sum = mt_rules_checksum(body, SDL_strlen(body));
  const int n = SDL_snprintf(out_buf, cap, "%s\nchecksum=%016llx\n%s", tag,
                             (unsigned long long)sum, body);
  if (n <= 0 || (size_t)n >= cap)
    return false;
  if (out_len)
    *out_len = (size_t)n;
  return d157_write_file(path, out_buf, (size_t)n);
}

static void d157_set_mode(const char *path, unsigned mode) {
#ifndef _WIN32
  (void)chmod(path, (mode_t)mode);
#else
  (void)path;
  (void)mode;
#endif
}

typedef struct {
  int value;
  int restored_from_v1;
  bool fail_restore;
  bool mutate_then_fail_init;
  MtSdkStateSchema schema;
} D157AbiCtx;

static const MtSdkFieldDesc kD157AbiFields[] = {
    MT_EXPORT_FIELD(D157AbiCtx, value),
};

static bool d157_abi_v1_init(void *ctx) {
  D157AbiCtx *c = (D157AbiCtx *)ctx;
  c->value = 17;
  return true;
}

static void d157_abi_v1_step(void *ctx, float dt) {
  (void)dt;
  ((D157AbiCtx *)ctx)->value += 1;
}

static size_t d157_abi_v1_save(void *ctx, void *buf, size_t cap) {
  D157AbiCtx *c = (D157AbiCtx *)ctx;
  if (!buf || cap < sizeof c->value)
    return 0U;
  SDL_memcpy(buf, &c->value, sizeof c->value);
  return sizeof c->value;
}

static bool d157_abi_v2_init(void *ctx) {
  D157AbiCtx *c = (D157AbiCtx *)ctx;
  if (c->mutate_then_fail_init) {
    c->value = -999;
    return false;
  }
  c->value = 0;
  return true;
}

static bool d157_abi_v2_restore(void *ctx, const void *buf, size_t len) {
  D157AbiCtx *c = (D157AbiCtx *)ctx;
  if (c->fail_restore || !buf || len != sizeof c->value)
    return false;
  int v = 0;
  SDL_memcpy(&v, buf, sizeof v);
  c->value = v;
  c->restored_from_v1 = v;
  return true;
}

static const MtSdkStateSchema *d157_abi_v2_schema(void *ctx) {
  return &((D157AbiCtx *)ctx)->schema;
}

static bool check_legacy_migration_zero_write_rollback_d157(void) {
  const char *proj = "/tmp/mathot_d157_ro_proj";
  const char *bad_proj = "/tmp/mathot_d157_bad_proj";
  char p_scenes[160], p_saves[160], p_scripts[160], p_mtproj[192], p_scene[192],
      p_rules[192], p_ui[192], p_save[192], p_meta[192], p_mod_c[192],
      p_mod_so[192];
  char b_scenes[160], b_mtproj[192], b_scene[192], b_rules[192], b_ui[192];
  SDL_snprintf(p_scenes, sizeof p_scenes, "%s/scenes", proj);
  SDL_snprintf(p_saves, sizeof p_saves, "%s/saves", proj);
  SDL_snprintf(p_scripts, sizeof p_scripts, "%s/scripts", proj);
  SDL_snprintf(p_mtproj, sizeof p_mtproj, "%s/project.mtproj", proj);
  SDL_snprintf(p_scene, sizeof p_scene, "%s/scenes/main.mtscene", proj);
  SDL_snprintf(p_rules, sizeof p_rules, "%s/scenes/main.mtscene.rules", proj);
  SDL_snprintf(p_ui, sizeof p_ui, "%s/scenes/main.mtscene.ui", proj);
  SDL_snprintf(p_save, sizeof p_save, "%s/saves/legacy.mtsave", proj);
  SDL_snprintf(p_meta, sizeof p_meta, "%s/project.meta", proj);
  SDL_snprintf(p_mod_c, sizeof p_mod_c, "%s/scripts/game_module.c", proj);
#ifdef _WIN32
  SDL_snprintf(p_mod_so, sizeof p_mod_so, "%s/scripts/game_module.dll", proj);
#else
  SDL_snprintf(p_mod_so, sizeof p_mod_so, "%s/scripts/game_module.so", proj);
#endif
  SDL_snprintf(b_scenes, sizeof b_scenes, "%s/scenes", bad_proj);
  SDL_snprintf(b_mtproj, sizeof b_mtproj, "%s/project.mtproj", bad_proj);
  SDL_snprintf(b_scene, sizeof b_scene, "%s/scenes/main.mtscene", bad_proj);
  SDL_snprintf(b_rules, sizeof b_rules, "%s/scenes/main.mtscene.rules",
               bad_proj);
  SDL_snprintf(b_ui, sizeof b_ui, "%s/scenes/main.mtscene.ui", bad_proj);

  /* Clean any leftovers from interrupted runs. */
  d157_set_mode(proj, 0755U);
  d157_set_mode(p_scenes, 0755U);
  d157_set_mode(p_saves, 0755U);
  d157_set_mode(p_scripts, 0755U);
  (void)SDL_RemovePath(p_mtproj);
  (void)SDL_RemovePath(p_scene);
  (void)SDL_RemovePath(p_rules);
  (void)SDL_RemovePath(p_ui);
  (void)SDL_RemovePath(p_save);
  (void)SDL_RemovePath(p_meta);
  (void)SDL_RemovePath(p_mod_c);
  (void)SDL_RemovePath(p_mod_so);
  (void)SDL_RemovePath(b_mtproj);
  (void)SDL_RemovePath(b_scene);
  (void)SDL_RemovePath(b_rules);
  (void)SDL_RemovePath(b_ui);

  bool ok = SDL_CreateDirectory(proj) && SDL_CreateDirectory(p_scenes) &&
            SDL_CreateDirectory(p_saves) && SDL_CreateDirectory(p_scripts) &&
            SDL_CreateDirectory(bad_proj) && SDL_CreateDirectory(b_scenes);

  char mtproj_raw[512], scene_raw[512], rules_raw[512];
  size_t mtproj_len = 0U, scene_len = 0U, rules_len = 0U;
  static const char *const kMtprojBody =
      "name=LegacyD157\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n";
  static const char *const kSceneBody =
      "1|0|00000000|00000000|00000000|3f800000|3f800000|1|Hero|sprites/"
      "player.png\n"
      "2|0|40000000|00000000|00000000|3f800000|3f800000|1|Gem|sprites/"
      "goal.png\n";
  static const char *const kRulesV1Body =
      "rule|0|0|1|0|3.0000|0|\n"
      "rule|1|5|1|2|0.0000|0|keys+=1\n"
      "rule|1|6|1|2|0.0000|0|keys>=1:restart\n";
  static const char *const kUiV1Text =
      "mathot-ui-v1\ncount=2\nlocale=en\ntext_scale=1.00\n"
      "widget=1|0|1|0|10.00|10.00|120.00|24.00|0.00|100.00|"
      "141A26|E6EDF7|1|0|ScoreLbl|bind:score|Score 0\n"
      "widget=2|0|3|0|10.00|40.00|120.00|16.00|0.00|100.00|"
      "141A26|E6EDF7|1|0|ScoreBar|bind:score|Score\n";
  static const char *const kSaveV1Text =
      "mathot-save-v1\nscene=scenes/main.mtscene\npos=1.250000 0.500000\n"
      "var=points=25\nvar=collected=2\nvar=rv_keys=3\n";
  static const char *const kAbiV1Src =
      "#include <stdbool.h>\n"
      "#include <stddef.h>\n"
      "typedef struct { int abi_version; bool (*on_init)(void *); "
      "void (*on_step)(void *, float); "
      "size_t (*on_save_state)(void *, void *, size_t); "
      "bool (*on_restore_state)(void *, const void *, size_t); } ApiV1;\n"
      "static int g_v1_ticks = 0;\n"
      "static bool v1_init(void *c) { (void)c; g_v1_ticks = 5; return true; }\n"
      "static void v1_step(void *c, float dt) { (void)dt; if (c) *(int *)c = "
      "++g_v1_ticks; }\n"
      "static const ApiV1 kApi = { 1, v1_init, v1_step, NULL, NULL };\n"
      "#ifdef _WIN32\n__declspec(dllexport)\n#endif\n"
      "const ApiV1 *mathot_hot_module_api(void) { return &kApi; }\n";

  ok = ok &&
       d157_write_checked(p_mtproj, "mathot-project-v1", kMtprojBody,
                          mtproj_raw, sizeof mtproj_raw, &mtproj_len) &&
       d157_write_checked(p_scene, "mathot-scene-v1", kSceneBody, scene_raw,
                          sizeof scene_raw, &scene_len) &&
       d157_write_checked(p_rules, "mathot-rules-v1", kRulesV1Body, rules_raw,
                          sizeof rules_raw, &rules_len) &&
       d157_write_file(p_ui, kUiV1Text, SDL_strlen(kUiV1Text)) &&
       d157_write_file(p_save, kSaveV1Text, SDL_strlen(kSaveV1Text)) &&
       d157_write_file(p_mod_c, kAbiV1Src, SDL_strlen(kAbiV1Src));

  char compile_err[128] = {0};
  const bool have_so =
      ok && studio_c23_compile_so(p_mod_c, p_scripts, p_mod_so, compile_err,
                                  sizeof compile_err);
  const int root_entries_before = d157_dir_entry_count(proj);
  const int scenes_entries_before = d157_dir_entry_count(p_scenes);
  const int saves_entries_before = d157_dir_entry_count(p_saves);
  const int scripts_entries_before = d157_dir_entry_count(p_scripts);

  /* Make the entire legacy project strictly read-only before opening. */
  d157_set_mode(p_mtproj, 0444U);
  d157_set_mode(p_scene, 0444U);
  d157_set_mode(p_rules, 0444U);
  d157_set_mode(p_ui, 0444U);
  d157_set_mode(p_save, 0444U);
  d157_set_mode(p_mod_c, 0444U);
  if (have_so)
    d157_set_mode(p_mod_so, 0555U);
  d157_set_mode(p_scenes, 0555U);
  d157_set_mode(p_saves, 0555U);
  d157_set_mode(p_scripts, 0555U);
  d157_set_mode(proj, 0555U);

  Studio *s = calloc(1, sizeof *s);
  if (!s)
    ok = false;
  ok = ok && studio_edit_init(s) &&
       mt_editor_app_init_empty(&s->app, 960, 600) == MT_SUCCESS;

  /* 1. Open read-only legacy project -> in-memory Rules v1->v3 & UI v1->v2,
   *    zero writes anywhere inside project directory. */
  ok = ok && studio_open_project(s, proj) && s->has_project &&
       SDL_strcmp(s->project.name, "LegacyD157") == 0 && !studio_dirty(s) &&
       s->studio_rule_count == 3 &&
       s->studio_rules[2].effect == SR_ACT_SWITCH_SCENE &&
       s->studio_rules[2].condition.kind == MT_RULE_COND_VAR &&
       s->studio_rules[2].condition.op == MT_RULE_CMP_GE &&
       s->studio_rules[2].condition.int_value == 1 &&
       SDL_strcmp(s->studio_rules[2].condition.var_name, "keys") == 0 &&
       SDL_strcmp(s->studio_rules[2].payload, "restart") == 0 &&
       s->game_ui.count == 2 && s->game_ui.bindings.count == 3U &&
       !SDL_GetPathInfo(p_meta, NULL);

  /* Quick-load on missing saves/quick.mtsave must also perform zero writes. */
  ok = ok && !studio_quick_load_game(s);

  /* 2. Load read-only ABI v1 .so without creating any file in scripts/. */
  if (ok && have_so) {
    int out_ticks = 0;
    ok = studio_hot_module_load_so(&s->hot_module, p_mod_so, &out_ticks) &&
         s->hot_module.loaded &&
         s->hot_module.api.abi_version == STUDIO_HOT_ABI_V1;
    if (ok && s->hot_module.api.on_step) {
      s->hot_module.api.on_step(&out_ticks, 0.016f);
      ok = out_ticks == 6;
    }
    studio_hot_module_unload(&s->hot_module);
  }

  /* 3. Read & apply legacy save v1 -> v2 in memory without modifying disk. */
  StudioSaveSlot migrated = {0};
  studio_save_slot_init(&migrated);
  ok = ok &&
       studio_save_slot_read_migrated(&migrated, p_save,
                                      STUDIO_SAVE_VERSION_V2) == 1 &&
       migrated.source_version == STUDIO_SAVE_VERSION_V1 &&
       migrated.version == STUDIO_SAVE_VERSION_V2 &&
       studio_runtime_start_play(s) && studio_save_slot_apply(s, &migrated) &&
       s->app.preview_score == 25 && !s->app.preview.runtime.nodes[1].visible &&
       studio_var_get(s, "keys") == 3 &&
       SDL_strcmp(s->game_ui.items[0].text, "Score 25") == 0;

  /* Verify ZERO files created or modified anywhere in the read-only project. */
  ok = ok && d157_dir_entry_count(proj) == root_entries_before &&
       d157_dir_entry_count(p_scenes) == scenes_entries_before &&
       d157_dir_entry_count(p_saves) == saves_entries_before &&
       d157_dir_entry_count(p_scripts) == scripts_entries_before &&
       d157_file_equals(p_mtproj, mtproj_raw, mtproj_len) &&
       d157_file_equals(p_scene, scene_raw, scene_len) &&
       d157_file_equals(p_rules, rules_raw, rules_len) &&
       d157_file_equals(p_ui, kUiV1Text, SDL_strlen(kUiV1Text)) &&
       d157_file_equals(p_save, kSaveV1Text, SDL_strlen(kSaveV1Text));

  /* 4. Atomic rollback on corrupt save apply (valid player_pos + valid n_1
   *    followed by corrupt n_2 / vis_2 / score -> zero partial mutation). */
  if (ok) {
    const MtVec2 pos0_before =
        s->app.preview.runtime.nodes[0].transform.translation;
    const MtVec2 pos1_before =
        s->app.preview.runtime.nodes[1].transform.translation;
    const bool vis1_before = s->app.preview.runtime.nodes[1].visible;
    StudioSaveSlot partial_bad = {0};
    studio_save_slot_init(&partial_bad);
    partial_bad.player_pos = (MtVec2){9.0f, 9.0f};
    (void)studio_save_slot_set(&partial_bad, "n_1", "8.0 8.0 1");
    (void)studio_save_slot_set(&partial_bad, "score", "999");
    (void)studio_save_slot_set(&partial_bad, "n_2", "nan 0.0 1");
    ok = !studio_save_slot_apply(s, &partial_bad) &&
         s->app.preview_score == 25 &&
         fabsf(s->app.preview.runtime.nodes[0].transform.translation.x -
               pos0_before.x) < 1e-6f &&
         fabsf(s->app.preview.runtime.nodes[1].transform.translation.x -
               pos1_before.x) < 1e-6f &&
         s->app.preview.runtime.nodes[1].visible == vis1_before &&
         SDL_strcmp(s->game_ui.items[0].text, "Score 25") == 0;

    StudioSaveSlot bad_vis = {0};
    studio_save_slot_init(&bad_vis);
    bad_vis.player_pos = (MtVec2){7.0f, 7.0f};
    (void)studio_save_slot_set(&bad_vis, "vis_2", "maybe");
    ok = ok && !studio_save_slot_apply(s, &bad_vis) &&
         s->app.preview_score == 25 &&
         fabsf(s->app.preview.runtime.nodes[1].transform.translation.x -
               pos1_before.x) < 1e-6f;
  }
  if (s && s->app.playing) {
    mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }

  /* Corrupt v1 save file rejected without mutating destination slot. */
  if (ok) {
    const char *bad_sv = "/tmp/mathot_d157_bad.mtsave";
    static const char *const kBadSv =
        "mathot-save-v1\nscene=main\npos=0 0\nvar=points=not_a_number\n";
    StudioSaveSlot keep_slot = migrated;
    ok = d157_write_file(bad_sv, kBadSv, SDL_strlen(kBadSv)) &&
         studio_save_slot_read_migrated(&keep_slot, bad_sv,
                                        STUDIO_SAVE_VERSION_V2) == -1 &&
         keep_slot.version == STUDIO_SAVE_VERSION_V2 &&
         SDL_strcmp(studio_save_slot_get(&keep_slot, "score"), "25") == 0;
    (void)SDL_RemovePath(bad_sv);
  }

  /* 5. Atomic rollback when opening projects with corrupt Rules v1/v2 or UI
   * v1/v2. */
  if (ok) {
    const uint64_t hash_before = studio_edit_hash(s);
    char tmp_buf[512];
    size_t tmp_len = 0U;
    ok = d157_write_checked(
             b_mtproj, "mathot-project-v1",
             "name=BadProj\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n",
             tmp_buf, sizeof tmp_buf, &tmp_len) &&
         d157_write_checked(b_scene, "mathot-scene-v1", kSceneBody, tmp_buf,
                            sizeof tmp_buf, &tmp_len);

    /* Corrupt v1 IF_VAR_SCENE traversal -> open rejected, LegacyD157 intact. */
    ok = ok &&
         d157_write_checked(b_rules, "mathot-rules-v1",
                            "rule|1|6|1|2|0.0000|0|keys>=1:../evil.mtscene\n",
                            tmp_buf, sizeof tmp_buf, &tmp_len) &&
         !studio_open_project(s, bad_proj) &&
         SDL_strcmp(s->project.name, "LegacyD157") == 0 &&
         s->studio_rule_count == 3 && s->game_ui.count == 2 &&
         studio_edit_hash(s) == hash_before;

    /* Valid rules + corrupt v1 .ui (bind:123bad and embedded NUL) -> open
     * rejected. */
    static const char *const kBadUiBind =
        "mathot-ui-v1\ncount=1\n"
        "widget=1|0|1|0|0|0|10|10|0|100|000000|FFFFFF|1|0|A|bind:123bad|B\n";
    ok = ok &&
         d157_write_checked(b_rules, "mathot-rules-v1", kRulesV1Body, tmp_buf,
                            sizeof tmp_buf, &tmp_len) &&
         d157_write_file(b_ui, kBadUiBind, SDL_strlen(kBadUiBind)) &&
         !studio_open_project(s, bad_proj) &&
         SDL_strcmp(s->project.name, "LegacyD157") == 0 &&
         s->studio_rule_count == 3 && s->game_ui.count == 2 &&
         studio_edit_hash(s) == hash_before;

    static const char kNulUi[] = "mathot-ui-v1\ncount=0\0\n";
    ok = ok && d157_write_file(b_ui, kNulUi, sizeof kNulUi - 1U) &&
         !studio_open_project(s, bad_proj) &&
         SDL_strcmp(s->project.name, "LegacyD157") == 0 &&
         studio_edit_hash(s) == hash_before;
  }

  /* 6. C23 ABI v1 <-> v2 migration & atomic rollback (restore failure, aliased
   *    v2 on_init failure, unsupported ABI v3). */
  if (ok) {
    D157AbiCtx ctx = {0};
    ctx.schema = (MtSdkStateSchema){.fields = kD157AbiFields,
                                    .field_count = 1U,
                                    .state = &ctx,
                                    .state_size = sizeof ctx};
    const StudioHotModuleApi api_v1 = {.abi_version = STUDIO_HOT_ABI_V1,
                                       .on_init = d157_abi_v1_init,
                                       .on_step = d157_abi_v1_step,
                                       .on_save_state = d157_abi_v1_save};
    const StudioHotModuleApi api_v2 = {.abi_version = STUDIO_HOT_ABI_V2,
                                       .on_init = d157_abi_v2_init,
                                       .on_step = d157_abi_v1_step,
                                       .on_restore_state = d157_abi_v2_restore,
                                       .state_schema = d157_abi_v2_schema};
    const StudioHotModuleApi api_v3 = {.abi_version = 3};
    StudioHotModule hm;
    studio_hot_module_init(&hm);
    ok = studio_hot_module_bind_api(&hm, &api_v1, &ctx) && ctx.value == 17;
    if (ok)
      hm.api.on_step(&ctx, 0.016f); /* 18 */
    /* Failed v1 -> v2 restore rolls back atomically to v1. */
    ctx.fail_restore = true;
    ok = ok && ctx.value == 18 &&
         !studio_hot_module_hot_swap(&hm, &api_v2, &ctx) &&
         hm.api.abi_version == STUDIO_HOT_ABI_V1 && hm.reload_generation == 1U;
    /* Successful v1 -> v2 migration preserves state 18. */
    ctx.fail_restore = false;
    ok = ok && studio_hot_module_hot_swap(&hm, &api_v2, &ctx) &&
         hm.api.abi_version == STUDIO_HOT_ABI_V2 &&
         hm.reload_generation == 2U && ctx.value == 18 &&
         ctx.restored_from_v1 == 18;
    /* Aliased v2 -> v2 where on_init mutates state then fails restores old
     * state. */
    ctx.mutate_then_fail_init = true;
    ok = ok && !studio_hot_module_hot_swap(&hm, &api_v2, &ctx) &&
         ctx.value == 18 && hm.reload_generation == 2U;
    ctx.mutate_then_fail_init = false;
    /* Unsupported ABI v3 rejected while keeping v2 active. */
    ok = ok && !studio_hot_module_hot_swap(&hm, &api_v3, &ctx) &&
         hm.api.abi_version == STUDIO_HOT_ABI_V2 &&
         hm.reload_generation == 2U && ctx.value == 18;
    studio_hot_module_unload(&hm);
  }

  if (s) {
    mt_editor_app_shutdown(&s->app);
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }

  /* Restore permissions and clean up temp projects. */
  d157_set_mode(proj, 0755U);
  d157_set_mode(p_scenes, 0755U);
  d157_set_mode(p_saves, 0755U);
  d157_set_mode(p_scripts, 0755U);
  d157_set_mode(p_mtproj, 0644U);
  d157_set_mode(p_scene, 0644U);
  d157_set_mode(p_rules, 0644U);
  d157_set_mode(p_ui, 0644U);
  d157_set_mode(p_save, 0644U);
  d157_set_mode(p_mod_c, 0644U);
  d157_set_mode(p_mod_so, 0755U);
  (void)SDL_RemovePath(p_mtproj);
  (void)SDL_RemovePath(p_scene);
  (void)SDL_RemovePath(p_rules);
  (void)SDL_RemovePath(p_ui);
  (void)SDL_RemovePath(p_save);
  (void)SDL_RemovePath(p_meta);
  (void)SDL_RemovePath(p_mod_c);
  (void)SDL_RemovePath(p_mod_so);
  (void)SDL_RemovePath(p_scenes);
  (void)SDL_RemovePath(p_saves);
  (void)SDL_RemovePath(p_scripts);
  (void)SDL_RemovePath(proj);
  (void)SDL_RemovePath(b_mtproj);
  (void)SDL_RemovePath(b_scene);
  (void)SDL_RemovePath(b_rules);
  (void)SDL_RemovePath(b_ui);
  (void)SDL_RemovePath(b_scenes);
  (void)SDL_RemovePath(bad_proj);

  if (ok)
    puts("STUDIO_LEGACY_MIGRATION_D157_OK ro_open=1 zero_writes=1 "
         "rules_v1v2=1 ui_v1=1 save_v1v2=1 abi_v1v2=1 rollback=1");
  return ok;
}

static bool check_persistent_vars_save_parity_d158(void) {
  const char *proj = "/tmp/mathot_d158_pvars_proj";
  char p_scenes[160], p_saves[160], p_assets[160], p_mtproj[192], p_scene[192],
      p_vars[192], p_rules[192], p_tiles[192], p_anim[192], p_fx[192],
      p_fsm[192], p_sel[192], p_qsave[192], p_bad_trunc[192], p_bad_cap[192],
      p_v1[192];
  SDL_snprintf(p_scenes, sizeof p_scenes, "%s/scenes", proj);
  SDL_snprintf(p_saves, sizeof p_saves, "%s/saves", proj);
  SDL_snprintf(p_assets, sizeof p_assets, "%s/assets", proj);
  SDL_snprintf(p_mtproj, sizeof p_mtproj, "%s/project.mtproj", proj);
  SDL_snprintf(p_scene, sizeof p_scene, "%s/scenes/main.mtscene", proj);
  SDL_snprintf(p_vars, sizeof p_vars, "%s/scenes/main.mtscene.vars", proj);
  SDL_snprintf(p_rules, sizeof p_rules, "%s/scenes/main.mtscene.rules", proj);
  SDL_snprintf(p_tiles, sizeof p_tiles, "%s/scenes/main.mtscene.tiles", proj);
  SDL_snprintf(p_anim, sizeof p_anim, "%s/scenes/main.mtscene.anim", proj);
  SDL_snprintf(p_fx, sizeof p_fx, "%s/scenes/main.mtscene.fx", proj);
  SDL_snprintf(p_fsm, sizeof p_fsm, "%s/scenes/main.mtscene.fsm", proj);
  SDL_snprintf(p_sel, sizeof p_sel, "%s/scenes/main.mtscene.selection", proj);
  SDL_snprintf(p_qsave, sizeof p_qsave, "%s/saves/quick.mtsave", proj);
  SDL_snprintf(p_bad_trunc, sizeof p_bad_trunc, "%s/saves/bad_trunc.mtsave",
               proj);
  SDL_snprintf(p_bad_cap, sizeof p_bad_cap, "%s/saves/bad_cap.mtsave", proj);
  SDL_snprintf(p_v1, sizeof p_v1, "%s/saves/legacy_v1.mtsave", proj);

  const char *const kClean[] = {p_qsave, p_bad_trunc, p_bad_cap, p_v1, p_vars,
                                p_rules, p_tiles,     p_anim,    p_fx, p_fsm,
                                p_sel,   p_scene,     p_mtproj};
  for (size_t i = 0U; i < SDL_arraysize(kClean); ++i)
    (void)SDL_RemovePath(kClean[i]);
  (void)SDL_RemovePath(p_scenes);
  (void)SDL_RemovePath(p_saves);
  (void)SDL_RemovePath(p_assets);
  (void)SDL_RemovePath(proj);

  Studio *s = calloc(1, sizeof *s);
  bool ok = s != NULL && studio_edit_init(s) &&
            mt_editor_app_init_empty(&s->app, 960, 600) == MT_SUCCESS;
  ok = ok && studio_new_project(s, proj, "PersistD158");

  /* Add two nodes + FSM + 18 persistent vars (all 4 types, all 3 scopes) + 4
   * non-persistent vars (all 4 types). */
  if (ok) {
    MtEditorNode hero = {
        .id = 10U,
        .visible = true,
        .name = "Hero",
        .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
    MtEditorNode gate = {
        .id = 20U,
        .visible = true,
        .name = "Gate",
        .transform = {.translation = {3.0f, 0.0f}, .scale = {1.0f, 1.0f}}};
    ok = mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, gate) == MT_SUCCESS &&
         studio_fsm_get_or_add(&s->fsm_bank, 10U, "Idle") >= 0 &&
         studio_fsm_add_transition(&s->fsm_bank, 10U, "Idle", "go", "Active");
    s->studio_rule_count = 1;
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                      .effect = SR_ACT_MOVE,
                                      .source_id = 10U,
                                      .speed = 3.0f};
  }

  uint64_t pids[18] = {0};
  uint64_t npids[4] = {0};
  for (size_t i = 0U; ok && i < 18U; ++i) {
    char vname[32];
    if (i == 1U)
      SDL_strlcpy(vname, "score", sizeof vname);
    else
      SDL_snprintf(vname, sizeof vname, "p_%02zu", i);
    MtVarSpec sp = {.name = vname, .persistent = true};
    if ((i % 3U) == 0U) {
      sp.scope = MT_VAR_SCOPE_PROJECT;
      sp.owner_node_id = 0U;
    } else if ((i % 3U) == 1U) {
      sp.scope = MT_VAR_SCOPE_SCENE;
      sp.owner_node_id = 0U;
    } else {
      sp.scope = MT_VAR_SCOPE_NODE;
      sp.owner_node_id = (i & 1U) == 0U ? 10U : 20U;
    }
    if ((i % 4U) == 0U) {
      sp.type = MT_VAR_BOOL;
      sp.initial_value = mt_var_value_bool(false);
    } else if ((i % 4U) == 1U) {
      sp.type = MT_VAR_INT64;
      sp.initial_value = mt_var_value_int64((int64_t)i);
    } else if ((i % 4U) == 2U) {
      sp.type = MT_VAR_FLOAT;
      sp.initial_value = mt_var_value_float(0.5f);
    } else {
      MtVarValue sv;
      ok = mt_var_value_string("init", &sv) == MT_SUCCESS;
      sp.type = MT_VAR_STRING;
      sp.initial_value = sv;
    }
    ok = ok && mt_var_define(&s->var_store, &sp, &pids[i]) == MT_SUCCESS;
  }
  if (ok) {
    MtVarValue s_init;
    ok = mt_var_value_string("temp_init", &s_init) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                    .name = "np_bool",
                                    .type = MT_VAR_BOOL,
                                    .initial_value = mt_var_value_bool(false),
                                    .persistent = false},
                       &npids[0]) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                    .name = "np_i64",
                                    .type = MT_VAR_INT64,
                                    .initial_value = mt_var_value_int64(7),
                                    .persistent = false},
                       &npids[1]) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.scope = MT_VAR_SCOPE_NODE,
                                    .owner_node_id = 10U,
                                    .name = "np_f32",
                                    .type = MT_VAR_FLOAT,
                                    .initial_value = mt_var_value_float(2.0f),
                                    .persistent = false},
                       &npids[2]) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                    .name = "np_str",
                                    .type = MT_VAR_STRING,
                                    .initial_value = s_init,
                                    .persistent = false},
                       &npids[3]) == MT_SUCCESS;
  }

  /* Save bundle (.vars included) and reopen in a clean Studio instance. */
  ok = ok && studio_save_bundle(s, s->scene_path) == STUDIO_SAVE_OK &&
       SDL_GetPathInfo(p_vars, NULL);
  const uint64_t defs_hash = ok ? mt_var_store_hash(&s->var_store) : 0ULL;

  Studio *s2 = calloc(1, sizeof *s2);
  ok = ok && s2 != NULL && studio_edit_init(s2) &&
       mt_editor_app_init_empty(&s2->app, 960, 600) == MT_SUCCESS &&
       studio_open_project(s2, proj) && s2->var_store.count == 22U &&
       mt_var_count_persistent(&s2->var_store) == 18U &&
       mt_var_store_hash(&s2->var_store) == defs_hash;

  /* Mutate all 18 persistent + 4 non-persistent vars in Play and quick-save. */
  uint64_t saved_phash = 0ULL;
  uint64_t saved_rhash = 0ULL;
  size_t qsave_len = 0U;
  void *qsave_bytes = NULL;
  if (ok) {
    ok = studio_runtime_start_play(s2) &&
         studio_project_advance(s2, STUDIO_TICK_NS * 6ULL, 1, 0) &&
         studio_fsm_trigger(&s2->fsm_bank, 10U, "go");
    for (size_t i = 0U; ok && i < 18U; ++i) {
      if ((i % 4U) == 0U)
        ok = mt_var_set(&s2->var_store, pids[i],
                        mt_var_value_bool((i & 4U) == 0U)) == MT_SUCCESS;
      else if ((i % 4U) == 1U)
        ok = mt_var_set(&s2->var_store, pids[i],
                        mt_var_value_int64((int64_t)(1000 + i * 37U))) ==
             MT_SUCCESS;
      else if ((i % 4U) == 2U)
        ok = mt_var_set(&s2->var_store, pids[i],
                        mt_var_value_float((float)i * 1.25f - 4.5f)) ==
             MT_SUCCESS;
      else {
        char buf[64];
        SDL_snprintf(buf, sizeof buf, "B\xc3\xb6l\xc3\xbcm|%zu=ok", i);
        MtVarValue sv;
        ok = mt_var_value_string(buf, &sv) == MT_SUCCESS &&
             mt_var_set(&s2->var_store, pids[i], sv) == MT_SUCCESS;
      }
    }
    MtVarValue dirty_s;
    ok = ok && mt_var_value_string("dirty_np", &dirty_s) == MT_SUCCESS &&
         mt_var_set(&s2->var_store, npids[0], mt_var_value_bool(true)) ==
             MT_SUCCESS &&
         mt_var_set(&s2->var_store, npids[1], mt_var_value_int64(999)) ==
             MT_SUCCESS &&
         mt_var_set(&s2->var_store, npids[2], mt_var_value_float(88.5f)) ==
             MT_SUCCESS &&
         mt_var_set(&s2->var_store, npids[3], dirty_s) == MT_SUCCESS;
    studio_vars_sync_score(s2);
    ok = ok && studio_quick_save_game(s2);
    saved_phash = mt_var_store_persistent_hash(&s2->var_store);
    saved_rhash = studio_runtime_state_hash(s2);
    qsave_bytes = SDL_LoadFile(p_qsave, &qsave_len);
    ok = ok && qsave_bytes != NULL && qsave_len > 64U;
  }

  /* Dirty every var, rename persistent var #0, then quick-load:
   * all 18 persistent vars restore, all 4 non-persistent vars reset! */
  if (ok) {
    ok = mt_var_rename(&s2->var_store, pids[0], "renamed_p00") == MT_SUCCESS &&
         mt_var_set(&s2->var_store, pids[0], mt_var_value_bool(false)) ==
             MT_SUCCESS &&
         mt_var_set(&s2->var_store, pids[1], mt_var_value_int64(-1)) ==
             MT_SUCCESS &&
         mt_var_set(&s2->var_store, pids[17], mt_var_value_int64(-2)) ==
             MT_SUCCESS &&
         studio_quick_load_game(s2) &&
         mt_var_store_persistent_hash(&s2->var_store) == saved_phash &&
         studio_runtime_state_hash(s2) == saved_rhash &&
         s2->app.preview_score == 1037 &&
         mt_var_get(&s2->var_store, npids[0])->current_value.as_bool == false &&
         mt_var_get(&s2->var_store, npids[1])->current_value.as_int64 == 7 &&
         fabsf(mt_var_get(&s2->var_store, npids[2])->current_value.as_float -
               2.0f) < 1e-6f &&
         SDL_strcmp(
             mt_var_get(&s2->var_store, npids[3])->current_value.as_string,
             "temp_init") == 0;
  }

  /* Negative & atomic rollback: missing ID, type mismatch, scope mismatch,
   * non-persistent target, capacity overflow, and truncated file leave live
   * state and existing quick.mtsave untouched. */
  if (ok) {
    const uint64_t live_hash_before = studio_runtime_state_hash(s2);
    const MtVarStore store_before = s2->var_store;

    StudioSaveSlot bad_slot = s2->quick_save;
    bad_slot.persistent_vars.items[0].value = mt_var_value_bool(false);
    bad_slot.persistent_vars.items[bad_slot.persistent_vars.count] =
        bad_slot.persistent_vars.items[0];
    bad_slot.persistent_vars.items[bad_slot.persistent_vars.count].id = 999U;
    bad_slot.persistent_vars.count++;
    ok = !studio_save_slot_apply(s2, &bad_slot) &&
         studio_runtime_state_hash(s2) == live_hash_before &&
         SDL_memcmp(&s2->var_store, &store_before, sizeof store_before) == 0;

    bad_slot = s2->quick_save;
    bad_slot.persistent_vars.items[1].type = MT_VAR_FLOAT;
    bad_slot.persistent_vars.items[1].value = mt_var_value_float(1.0f);
    ok = ok && !studio_save_slot_apply(s2, &bad_slot) &&
         studio_runtime_state_hash(s2) == live_hash_before;

    bad_slot = s2->quick_save;
    bad_slot.persistent_vars.items[2].owner_node_id = 777U;
    ok = ok && !studio_save_slot_apply(s2, &bad_slot) &&
         studio_runtime_state_hash(s2) == live_hash_before;

    /* Truncated file & capacity overflow file rejected by reader. */
    ok = ok && d157_write_file(p_bad_trunc, qsave_bytes, qsave_len / 2U) &&
         studio_save_slot_read_migrated(&bad_slot, p_bad_trunc,
                                        STUDIO_SAVE_VERSION_V2) == -1;
    static const char *const kCapBody = "scene=main\npos=0 0\npvars=65\n";
    char cap_raw[256];
    size_t cap_len = 0U;
    ok = ok &&
         d157_write_checked(p_bad_cap, "mathot-save-v2", kCapBody, cap_raw,
                            sizeof cap_raw, &cap_len) &&
         studio_save_slot_read_migrated(&bad_slot, p_bad_cap,
                                        STUDIO_SAVE_VERSION_V2) == -1;
    ok = ok && d157_file_equals(p_qsave, qsave_bytes, qsave_len);
  }

  /* Legacy v1 save compatibility preserved. */
  if (ok) {
    static const char *const kLegacyV1 =
        "mathot-save-v1\nscene=scenes/main.mtscene\npos=1.500000 0.000000\n"
        "var=points=40\nvar=collected=20\nvar=rv_keys=2\n";
    StudioSaveSlot leg_slot;
    studio_save_slot_init(&leg_slot);
    ok = d157_write_file(p_v1, kLegacyV1, SDL_strlen(kLegacyV1)) &&
         studio_save_slot_read_migrated(&leg_slot, p_v1,
                                        STUDIO_SAVE_VERSION_V2) == 1 &&
         leg_slot.source_version == STUDIO_SAVE_VERSION_V1 &&
         leg_slot.version == STUDIO_SAVE_VERSION_V2 &&
         !leg_slot.has_persistent_vars &&
         SDL_strcmp(studio_save_slot_get(&leg_slot, "score"), "40") == 0 &&
         SDL_strcmp(studio_save_slot_get(&leg_slot, "vis_20"), "0") == 0;
  }

  /* live_debug.c replay digest parity on identical input stream. */
  if (ok) {
    if (s2->app.playing) {
      mt_editor_preview_stop(&s2->app.preview);
      s2->app.playing = false;
    }
    ok = mt_var_reset_all(&s2->var_store, MT_VAR_RESET_ALL, NULL) ==
             MT_SUCCESS &&
         studio_runtime_start_play(s2);
    studio_replay_start_record(&s2->replay, 158ULL);
    for (int t = 0; ok && t < 16; ++t) {
      const int dx = t < 10 ? 1 : -1;
      ok = studio_replay_record_frame(&s2->replay, STUDIO_TICK_NS, dx, 0, 0U) &&
           studio_project_advance(s2, STUDIO_TICK_NS, dx, 0) &&
           mt_var_set(&s2->var_store, pids[1],
                      mt_var_value_int64((int64_t)(t * 5))) == MT_SUCCESS;
    }
    studio_vars_sync_score(s2);
    const uint64_t live_digest = studio_runtime_state_hash(s2);
    studio_replay_stop(&s2->replay);

    mt_editor_preview_stop(&s2->app.preview);
    s2->app.playing = false;
    ok = ok &&
         mt_var_reset_all(&s2->var_store, MT_VAR_RESET_ALL, NULL) ==
             MT_SUCCESS &&
         studio_runtime_start_play(s2);
    studio_replay_start_playback(&s2->replay);
    for (int t = 0; ok && t < 16; ++t) {
      int rdx = 0;
      int rdy = 0;
      uint32_t ract = 0U;
      (void)studio_replay_step_frame(&s2->replay, STUDIO_TICK_NS, &rdx, &rdy,
                                     &ract);
      ok = studio_project_advance(s2, STUDIO_TICK_NS, rdx, rdy) &&
           mt_var_set(&s2->var_store, pids[1],
                      mt_var_value_int64((int64_t)(t * 5))) == MT_SUCCESS;
    }
    studio_vars_sync_score(s2);
    const uint64_t replay_digest = studio_runtime_state_hash(s2);
    ok = ok && live_digest == replay_digest;
  }

  SDL_free(qsave_bytes);
  if (s2) {
    mt_editor_app_shutdown(&s2->app);
    studio_edit_free(s2);
    studio_runtime_shutdown(s2);
    SDL_free(s2->tree_workspace);
    SDL_free(s2->multi_sel);
    SDL_free(s2->tree_collapsed);
    SDL_free(s2->locked_ids);
    free(s2);
  }
  if (s) {
    mt_editor_app_shutdown(&s->app);
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }
  for (size_t i = 0U; i < SDL_arraysize(kClean); ++i)
    (void)SDL_RemovePath(kClean[i]);
  (void)SDL_RemovePath(p_scenes);
  (void)SDL_RemovePath(p_saves);
  (void)SDL_RemovePath(p_assets);
  (void)SDL_RemovePath(proj);

  if (ok)
    puts("STUDIO_PERSIST_VARS_D158_OK pvars=18 types=4 scopes=3 "
         "nonpers_reset=1 rename=1 rollback=1 legacy_v1v2=1 replay_hash=1");
  return ok;
}

static bool check_asset_import_meta_d161(void) {
  const char *leg_dir = "/tmp/mathot_d161_legacy_proj";
  const char *mod_dir = "/tmp/mathot_d161_modern_proj";
  const char *bad_dir = "/tmp/mathot_d161_bad_proj";
  char l_scenes[160], l_assets[160], l_mtproj[192], l_scene[192], l_png[192],
      l_meta[192];
  char m_scenes[160], m_assets[160], m_mtproj[192], m_scene[192], m_smooth[192],
      m_pixel[192], m_wav[192], m_meta[192];
  char b_scenes[160], b_assets[160], b_mtproj[192], b_scene[192], b_png[192],
      b_meta[192];
  SDL_snprintf(l_scenes, sizeof l_scenes, "%s/scenes", leg_dir);
  SDL_snprintf(l_assets, sizeof l_assets, "%s/assets", leg_dir);
  SDL_snprintf(l_mtproj, sizeof l_mtproj, "%s/project.mtproj", leg_dir);
  SDL_snprintf(l_scene, sizeof l_scene, "%s/scenes/main.mtscene", leg_dir);
  SDL_snprintf(l_png, sizeof l_png, "%s/assets/old.png", leg_dir);
  SDL_snprintf(l_meta, sizeof l_meta, "%s/project.meta", leg_dir);

  SDL_snprintf(m_scenes, sizeof m_scenes, "%s/scenes", mod_dir);
  SDL_snprintf(m_assets, sizeof m_assets, "%s/assets", mod_dir);
  SDL_snprintf(m_mtproj, sizeof m_mtproj, "%s/project.mtproj", mod_dir);
  SDL_snprintf(m_scene, sizeof m_scene, "%s/scenes/main.mtscene", mod_dir);
  SDL_snprintf(m_smooth, sizeof m_smooth, "%s/assets/smooth.png", mod_dir);
  SDL_snprintf(m_pixel, sizeof m_pixel, "%s/assets/pixel.png", mod_dir);
  SDL_snprintf(m_wav, sizeof m_wav, "%s/assets/tone.wav", mod_dir);
  SDL_snprintf(m_meta, sizeof m_meta, "%s/project.meta", mod_dir);

  SDL_snprintf(b_scenes, sizeof b_scenes, "%s/scenes", bad_dir);
  SDL_snprintf(b_assets, sizeof b_assets, "%s/assets", bad_dir);
  SDL_snprintf(b_mtproj, sizeof b_mtproj, "%s/project.mtproj", bad_dir);
  SDL_snprintf(b_scene, sizeof b_scene, "%s/scenes/main.mtscene", bad_dir);
  SDL_snprintf(b_png, sizeof b_png, "%s/assets/a.png", bad_dir);
  SDL_snprintf(b_meta, sizeof b_meta, "%s/project.meta", bad_dir);

  const char *kDirs[] = {leg_dir,  l_scenes, l_assets, mod_dir, m_scenes,
                         m_assets, bad_dir,  b_scenes, b_assets};
  for (size_t i = 0U; i < SDL_arraysize(kDirs); ++i)
    d157_set_mode(kDirs[i], 0755U);
  const char *kFiles[] = {l_mtproj, l_scene,  l_png,   l_meta, m_mtproj,
                          m_scene,  m_smooth, m_pixel, m_wav,  m_meta,
                          b_mtproj, b_scene,  b_png,   b_meta};
  for (size_t i = 0U; i < SDL_arraysize(kFiles); ++i)
    (void)SDL_RemovePath(kFiles[i]);

  bool ok = SDL_CreateDirectory(leg_dir) && SDL_CreateDirectory(l_scenes) &&
            SDL_CreateDirectory(l_assets) && SDL_CreateDirectory(mod_dir) &&
            SDL_CreateDirectory(m_scenes) && SDL_CreateDirectory(m_assets) &&
            SDL_CreateDirectory(bad_dir) && SDL_CreateDirectory(b_scenes) &&
            SDL_CreateDirectory(b_assets);

  char buf[512];
  static const char *const kLegScene =
      "1|0|00000000|00000000|00000000|3f800000|3f800000|1|Old|assets/old.png\n";
  static const char *const kModScene =
      "1|0|00000000|00000000|00000000|3f800000|3f800000|1|Sm|assets/"
      "smooth.png\n"
      "2|0|40000000|00000000|00000000|3f800000|3f800000|1|Px|assets/"
      "pixel.png\n";
  ok = ok &&
       d157_write_checked(
           l_mtproj, "mathot-project-v1",
           "name=LegacyD161\nengine=1.43.0\nmain_scene=scenes/main.mtscene\n",
           buf, sizeof buf, NULL) &&
       d157_write_checked(l_scene, "mathot-scene-v1", kLegScene, buf,
                          sizeof buf, NULL) &&
       d157_write_file(l_png, "LEGACY_PNG", 10U) &&
       d157_write_checked(
           m_mtproj, "mathot-project-v1",
           "name=ModernD161\nengine=2.0.0\nmain_scene=scenes/main.mtscene\n",
           buf, sizeof buf, NULL) &&
       d157_write_checked(m_scene, "mathot-scene-v1", kModScene, buf,
                          sizeof buf, NULL) &&
       d157_write_file(m_smooth, "SMOOTH_PNG", 10U) &&
       d157_write_file(m_pixel, "PIXEL_PNG", 9U) &&
       d157_write_file(m_wav, "TONE_WAV", 8U) &&
       d157_write_checked(
           b_mtproj, "mathot-project-v1",
           "name=BadD161\nengine=2.0.0\nmain_scene=scenes/main.mtscene\n", buf,
           sizeof buf, NULL) &&
       d157_write_checked(b_scene, "mathot-scene-v1", kLegScene, buf,
                          sizeof buf, NULL) &&
       d157_write_file(b_png, "BAD_PNG", 7U);

  static const char *const kModMeta =
      "mathot-assets-v1\n"
      "next=1004\n"
      "asset=1001|0|111|1000|assets/smooth.png\n"
      "asset=1002|0|222|1000|assets/pixel.png\n"
      "asset=1003|1|333|1000|assets/tone.wav\n"
      "import=1001|smooth_2d|srgb|straight|on\n"
      "import=1002|pixel_art|linear|premultiplied|off\n";
  ok = ok && d157_write_file(m_meta, kModMeta, SDL_strlen(kModMeta));

  Studio *s = calloc(1, sizeof *s);
  Studio *s2 = calloc(1, sizeof *s2);
  if (!s || !s2)
    ok = false;
  if (ok) {
    ok = studio_edit_init(s) &&
         mt_editor_app_init_empty(&s->app, 960, 600) == MT_SUCCESS &&
         studio_edit_init(s2) &&
         mt_editor_app_init_empty(&s2->app, 960, 600) == MT_SUCCESS;
  }

  /* 1. Legacy project without project.meta opens read-only with zero writes. */
  if (ok) {
    d157_set_mode(l_assets, 0555U);
    d157_set_mode(l_scenes, 0555U);
    d157_set_mode(leg_dir, 0555U);
    MtAssetImportMeta old_meta = mt_asset_import_meta_default_import();
    ok = studio_open_project(s, leg_dir) && !SDL_GetPathInfo(l_meta, NULL) &&
         studio_get_asset_import_meta(s, "assets/old.png", &old_meta) &&
         old_meta.profile == MT_ASSET_PROFILE_LEGACY &&
         old_meta.color_space == MT_ASSET_COLOR_SRGB &&
         old_meta.alpha_mode == MT_ASSET_ALPHA_STRAIGHT &&
         old_meta.mip_mode == MT_ASSET_MIPS_OFF && !old_meta.has_explicit;
    d157_set_mode(leg_dir, 0755U);
    d157_set_mode(l_scenes, 0755U);
    d157_set_mode(l_assets, 0755U);
  }

  /* 2. Legacy v1 project.meta without import= lines preserves legacy defaults
   *    and writes zero bytes on open. */
  if (ok) {
    static const char *const kLegMeta =
        "mathot-assets-v1\nnext=1002\nasset=1001|0|111|1000|assets/old.png\n";
    ok = d157_write_file(l_meta, kLegMeta, SDL_strlen(kLegMeta));
    d157_set_mode(l_meta, 0444U);
    d157_set_mode(leg_dir, 0555U);
    MtAssetImportMeta old_meta = mt_asset_import_meta_default_import();
    ok = ok && studio_open_project(s2, leg_dir) &&
         d157_file_equals(l_meta, kLegMeta, SDL_strlen(kLegMeta)) &&
         studio_get_asset_import_meta(s2, "assets/old.png", &old_meta) &&
         old_meta.profile == MT_ASSET_PROFILE_LEGACY &&
         old_meta.mip_mode == MT_ASSET_MIPS_OFF && !old_meta.has_explicit;
    d157_set_mode(leg_dir, 0755U);
    d157_set_mode(l_meta, 0644U);
  }

  /* 3. Modern project with explicit import= metadata loads cleanly without
   *    disk mutation, updates atomically, and rejects invalid updates. */
  if (ok) {
    MtAssetImportMeta sm = mt_asset_import_meta_legacy();
    MtAssetImportMeta px = mt_asset_import_meta_legacy();
    ok = studio_open_project(s, mod_dir) &&
         d157_file_equals(m_meta, kModMeta, SDL_strlen(kModMeta)) &&
         studio_get_asset_import_meta(s, "assets/smooth.png", &sm) &&
         sm.profile == MT_ASSET_PROFILE_SMOOTH_2D &&
         sm.color_space == MT_ASSET_COLOR_SRGB &&
         sm.alpha_mode == MT_ASSET_ALPHA_STRAIGHT &&
         sm.mip_mode == MT_ASSET_MIPS_ON && sm.has_explicit &&
         studio_get_asset_import_meta(s, "assets/pixel.png", &px) &&
         px.profile == MT_ASSET_PROFILE_PIXEL_ART &&
         px.color_space == MT_ASSET_COLOR_LINEAR &&
         px.alpha_mode == MT_ASSET_ALPHA_PREMULTIPLIED &&
         px.mip_mode == MT_ASSET_MIPS_OFF && px.has_explicit;

    /* Invalid enum and non-image update rejected without mutating memory/disk.
     */
    MtAssetImportMeta bad_m = sm;
    bad_m.mip_mode = (MtAssetMipMode)9U;
    ok = ok && !studio_set_asset_import_meta(s, "assets/pixel.png", bad_m) &&
         !studio_set_asset_import_meta(s, "assets/tone.wav", sm) &&
         !studio_set_asset_import_meta(s, "assets/missing.png", sm) &&
         d157_file_equals(m_meta, kModMeta, SDL_strlen(kModMeta));

    /* Valid update persists atomically and reloads identically in s2. */
    const MtAssetImportMeta updated_px = {
        .profile = MT_ASSET_PROFILE_SMOOTH_2D,
        .color_space = MT_ASSET_COLOR_LINEAR,
        .alpha_mode = MT_ASSET_ALPHA_STRAIGHT,
        .mip_mode = MT_ASSET_MIPS_ON,
        .has_explicit = true,
    };
    MtAssetImportMeta re_px = mt_asset_import_meta_legacy();
    ok = ok &&
         studio_set_asset_import_meta(s, "assets/pixel.png", updated_px) &&
         studio_open_project(s2, mod_dir) &&
         studio_get_asset_import_meta(s2, "assets/pixel.png", &re_px) &&
         mt_asset_import_meta_equal(
             (MtAssetImportMetaPair){&re_px, &updated_px});
  }

  /* 4. Corrupt project.meta files rejected strictly by studio_open_project,
   *    preserving previously open valid project in memory and disk file. */
  if (ok) {
    static const char *const kBadCases[7] = {
        "mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/a.png\n"
        "import=1001|bad_prof|srgb|straight|on\n",
        "mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/a.png\n"
        "import=1001|smooth_2d|bad_cs|straight|on\n",
        "mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/a.png\n"
        "import=1001|smooth_2d|srgb|bad_alpha|on\n",
        "mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/a.png\n"
        "import=1001|smooth_2d|srgb|straight|bad_mip\n",
        "mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/a.png\n"
        "import=9999|smooth_2d|srgb|straight|on\n",
        "mathot-assets-v1\nnext=1002\nasset=1001|0|1|1|assets/a.png\n"
        "import=1001|smooth_2d|srgb|straight|on\n"
        "import=1001|pixel_art|srgb|straight|off\n",
        "mathot-assets-v1\nnext=1002\nasset=1001|1|1|1|assets/a.wav\n"
        "import=1001|smooth_2d|srgb|straight|on\n",
    };
    for (size_t i = 0U; ok && i < SDL_arraysize(kBadCases); ++i) {
      const size_t blen = SDL_strlen(kBadCases[i]);
      MtAssetImportMeta keep_sm = mt_asset_import_meta_legacy();
      MtAssetImportMeta keep_px = mt_asset_import_meta_legacy();
      ok = d157_write_file(b_meta, kBadCases[i], blen) &&
           !studio_open_project(s, bad_dir) &&
           SDL_strcmp(s->project.name, "ModernD161") == 0 &&
           s->asset_registry.count == 3 &&
           studio_get_asset_import_meta(s, "assets/smooth.png", &keep_sm) &&
           keep_sm.profile == MT_ASSET_PROFILE_SMOOTH_2D &&
           keep_sm.mip_mode == MT_ASSET_MIPS_ON &&
           studio_get_asset_import_meta(s, "assets/pixel.png", &keep_px) &&
           keep_px.profile == MT_ASSET_PROFILE_SMOOTH_2D &&
           keep_px.color_space == MT_ASSET_COLOR_LINEAR &&
           d157_file_equals(b_meta, kBadCases[i], blen);
    }
  }

  if (s2) {
    mt_editor_app_shutdown(&s2->app);
    studio_edit_free(s2);
    studio_runtime_shutdown(s2);
    SDL_free(s2->tree_workspace);
    SDL_free(s2->multi_sel);
    SDL_free(s2->tree_collapsed);
    SDL_free(s2->locked_ids);
    free(s2);
  }
  if (s) {
    mt_editor_app_shutdown(&s->app);
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }
  for (size_t i = 0U; i < SDL_arraysize(kDirs); ++i)
    d157_set_mode(kDirs[i], 0755U);
  for (size_t i = 0U; i < SDL_arraysize(kFiles); ++i)
    (void)SDL_RemovePath(kFiles[i]);
  (void)SDL_RemovePath(l_scenes);
  (void)SDL_RemovePath(l_assets);
  (void)SDL_RemovePath(leg_dir);
  (void)SDL_RemovePath(m_scenes);
  (void)SDL_RemovePath(m_assets);
  (void)SDL_RemovePath(mod_dir);
  (void)SDL_RemovePath(b_scenes);
  (void)SDL_RemovePath(b_assets);
  (void)SDL_RemovePath(bad_dir);

  if (ok)
    puts("STUDIO_ASSET_IMPORT_META_D161_OK legacy_ro=1 zero_writes=1 "
         "profiles=3 rollback=1 bad_rejected=7");
  return ok;
}

static bool check_theme_metrics_layout_d173(void) {
  Studio *s = calloc(1, sizeof *s);
  if (!s)
    return false;
  bool ok = studio_edit_init(s) &&
            mt_editor_app_init_empty(&s->app, 1360U, 824U) == MT_SUCCESS;
  const StudioTheme *th = studio_theme_current();
  ok = ok && studio_theme_validate(th);

  const uint32_t widths[4] = {960U, 1360U, 1920U, 2560U};
  const uint32_t heights[4] = {660U, 824U, 1080U, 1440U};
  const float scales[4] = {1.0f, 1.25f, 1.5f, 2.0f};
  for (size_t wi = 0; ok && wi < SDL_arraysize(widths); ++wi) {
    for (size_t si = 0; ok && si < SDL_arraysize(scales); ++si) {
      s->app.width = widths[wi];
      s->app.height = heights[wi];
      studio_set_ui_scale(s, scales[si]);
      const StudioMetrics *m = studio_metrics_current(s);
      const float tb_bot = s->layout.toolbar.y + s->layout.toolbar.height;
      ok = ok && m->ui_scale == scales[si] &&
           s->layout.toolbar.height == m->toolbar_h &&
           s->layout.statusbar.height == m->statusbar_h &&
           fabsf(s->layout.viewport.y - tb_bot) < 0.5f &&
           s->layout.viewport.width >= m->viewport_min_w - 0.5f &&
           s->layout.viewport.height >= m->viewport_min_h - 0.5f &&
           studio_metric_rects_equal(
               s->layout.toolbar, studio_metric_snap_rect(s->layout.toolbar)) &&
           studio_metric_rects_equal(
               s->layout.hierarchy,
               studio_metric_snap_rect(s->layout.hierarchy)) &&
           studio_metric_rects_equal(
               s->layout.viewport,
               studio_metric_snap_rect(s->layout.viewport)) &&
           studio_metric_rects_equal(
               s->layout.inspector,
               studio_metric_snap_rect(s->layout.inspector)) &&
           studio_metric_rects_equal(
               s->layout.statusbar,
               studio_metric_snap_rect(s->layout.statusbar));
      if (widths[wi] == 1360U && scales[si] == 1.0f) {
        ok = ok && !m->compact && m->toolbar_h == 44.0f &&
             m->statusbar_h == 24.0f && m->section_header_h == 32.0f &&
             m->control_h == 28.0f && m->outliner_default_w == 240.0f &&
             m->inspector_default_w == 320.0f && m->bottom_default_h == 240.0f;
      }
      if (widths[wi] == 960U && scales[si] == 1.0f) {
        ok = ok && m->compact && m->control_h == 24.0f &&
             s->layout.hierarchy.width >= m->outliner_min_w &&
             s->layout.inspector.width >= m->inspector_min_w;
      }
    }
  }

  /* Negative / invalid scale and hit-rect boundary checks. */
  if (ok) {
    s->app.width = 1360U;
    s->app.height = 824U;
    studio_set_ui_scale(s, NAN);
    ok = ok && s->metrics.ui_scale == 1.0f;
    studio_set_ui_scale(s, INFINITY);
    ok = ok && s->metrics.ui_scale == 1.0f;
    studio_set_ui_scale(s, -5.0f);
    ok = ok && s->metrics.ui_scale == 1.0f;
    studio_set_ui_scale(s, 4.0f);
    ok = ok && s->metrics.ui_scale == 2.0f;
    studio_set_ui_scale(s, 1.0f);

    const MtRect frac = {12.7f, 24.9f, 80.6f, 28.4f};
    const MtRect snap = studio_metric_snap_rect(frac);
    s->hit_count = 0;
    s->mouse = (MtVec2){snap.x, snap.y};
    ok = ok && studio_ui_hot(s, frac, COMMAND, MT_ECMD_SAVE_SCENE) &&
         s->hit_count == 1 &&
         studio_metric_rects_equal(s->edit->hits[0].area, snap) &&
         studio_metric_rects_equal(s->edit->hits[0].draw_area, snap);
    s->mouse = (MtVec2){snap.x + snap.width, snap.y};
    ok = ok && !studio_ui_hot(s, frac, COMMAND, MT_ECMD_UNDO);
    ok = ok && !studio_ui_hot(s, (MtRect){0.0f, 0.0f, 0.0f, 24.0f}, COMMAND,
                              MT_ECMD_REDO);
    ok = ok && !studio_ui_hot(s, (MtRect){NAN, 0.0f, 20.0f, 24.0f}, COMMAND,
                              MT_ECMD_REDO);
  }

  mt_editor_app_shutdown(&s->app);
  studio_edit_free(s);
  studio_runtime_shutdown(s);
  free(s);
  if (ok)
    puts("STUDIO_THEME_METRICS_D173_OK sizes=4 scales=4 draw_hit_parity=1 "
         "negative=1");
  return ok;
}

static bool check_outliner_row_layout_d174(void) {
  StudioMetrics m_norm = {0}, m_comp = {0};
  bool ok =
      studio_metrics_resolve(studio_theme_current(),
                             (StudioMetricsQuery){.ui_scale = 1.0f,
                                                  .width = 1360U,
                                                  .height = 824U},
                             &m_norm) &&
      studio_metrics_resolve(
          studio_theme_current(),
          (StudioMetricsQuery){.ui_scale = 1.0f, .width = 960U, .height = 660U},
          &m_comp);
  const float widths[4] = {224.0f, 184.0f, 136.0f, 112.0f};
  for (size_t wi = 0; ok && wi < SDL_arraysize(widths); ++wi) {
    const StudioMetrics *m = wi < 2 ? &m_norm : &m_comp;
    const MtRect row =
        studio_metric_row_rect((MtVec2){8.0f, 96.0f}, widths[wi], m);
    for (int depth = 0; ok && depth <= 4; ++depth) {
      for (int hc = 0; ok && hc <= 1; ++hc) {
        for (int filt = 0; ok && filt <= 1; ++filt) {
          StudioOutlinerRowGeom g = {0};
          ok = ok && studio_outliner_row_layout(
                         (StudioOutlinerRowSpec){.row_rect = row,
                                                 .depth = depth,
                                                 .has_children = hc != 0,
                                                 .filtered = filt != 0},
                         m, &g);
          ok = ok && studio_metric_rects_equal(g.row, row) &&
               g.name.width >= 16.0f && g.thumb.width >= 14.0f &&
               g.lock_btn.width >= 18.0f && g.vis_btn.width >= 18.0f;
          /* Strict containment inside row and zero pairwise overlap. */
          ok = ok && g.thumb.x >= g.row.x &&
               g.thumb.x + g.thumb.width <= g.name.x &&
               g.name.x + g.name.width <= g.lock_btn.x &&
               g.lock_btn.x + g.lock_btn.width <= g.vis_btn.x &&
               g.vis_btn.x + g.vis_btn.width <= g.row.x + g.row.width &&
               !studio_metric_rects_overlap(g.thumb, g.name) &&
               !studio_metric_rects_overlap(g.name, g.lock_btn) &&
               !studio_metric_rects_overlap(g.lock_btn, g.vis_btn);
          if (g.show_chevron) {
            ok = ok && g.chevron.x >= g.row.x &&
                 g.chevron.x + g.chevron.width <= g.thumb.x &&
                 !studio_metric_rects_overlap(g.chevron, g.thumb);
          }
        }
      }
    }
  }

  /* Negative / invalid inputs must fail without mutating out. */
  if (ok) {
    StudioOutlinerRowGeom sentinel = {.indent_px = 42.0f};
    StudioOutlinerRowGeom copy = sentinel;
    ok = ok &&
         !studio_outliner_row_layout(
             (StudioOutlinerRowSpec){.row_rect = {0.0f, 0.0f, 200.0f, 30.0f}},
             &m_norm, nullptr) &&
         !studio_outliner_row_layout(
             (StudioOutlinerRowSpec){.row_rect = {0.0f, 0.0f, 80.0f, 30.0f}},
             &m_norm, &copy) &&
         copy.indent_px == sentinel.indent_px &&
         !studio_outliner_row_layout(
             (StudioOutlinerRowSpec){.row_rect = {0.0f, 0.0f, 200.0f, 10.0f}},
             &m_norm, &copy) &&
         copy.indent_px == sentinel.indent_px &&
         !studio_outliner_row_layout(
             (StudioOutlinerRowSpec){.row_rect = {NAN, 0.0f, 200.0f, 30.0f}},
             &m_norm, &copy) &&
         copy.indent_px == sentinel.indent_px;
  }
  /* Keyboard Left/Right collapse-expand, Ctrl+F unhide, layer+text clear. */
  if (ok) {
    Studio *s = calloc(1, sizeof *s);
    ok = s != nullptr && studio_edit_init(s) &&
         mt_editor_app_init_empty(&s->app, 960U, 660U) == MT_SUCCESS;
    if (ok) {
      s->drag_asset = -1;
      s->selected_asset = -1;
      s->selected_atlas = -1;
      s->field = -1;
      s->edit_field = -1;
      s->active_layer_filter = -1;
      studio_apply_layout(s);
      MtEditorNode a = {.id = 10U, .parent_id = 0U, .visible = true};
      MtEditorNode b = {.id = 11U, .parent_id = 10U, .visible = true};
      MtEditorNode c = {.id = 12U, .parent_id = 0U, .visible = true};
      SDL_strlcpy(a.name, "RootParentNode_D174", sizeof(a.name));
      SDL_strlcpy(b.name, "DeeplyNestedChildWithVeryLongName_Stage04_Final",
                  sizeof(b.name));
      SDL_strlcpy(c.name, "SiblingNode_D174", sizeof(c.name));
      ok = mt_editor_scene_add(&s->app.scene, a) == MT_SUCCESS &&
           mt_editor_scene_add(&s->app.scene, b) == MT_SUCCESS &&
           mt_editor_scene_add(&s->app.scene, c) == MT_SUCCESS;
      s->app.selected = 0U;
      /* Plain Left collapses parent, Right expands it, Left on child jumps to
       * parent. */
      ok = ok && !studio_tree_is_collapsed(s, 10U) &&
           editor_key(s, SDLK_LEFT, 0) && studio_tree_is_collapsed(s, 10U) &&
           studio_tree_rows(s, &s->app.scene) == 2 &&
           editor_key(s, SDLK_RIGHT, 0) && !studio_tree_is_collapsed(s, 10U) &&
           studio_tree_rows(s, &s->app.scene) == 3;
      s->app.selected = 1U;
      ok = ok && editor_key(s, SDLK_LEFT, 0) && s->app.selected == 0U;
      /* Ctrl+F reveals hidden Outliner and activates search. */
      s->hide_left = true;
      studio_apply_layout(s);
      ok = ok && s->hide_left && editor_key(s, SDLK_F, SDL_KMOD_CTRL) &&
           !s->hide_left && s->searching_tree;
      /* TREE_SEARCH_CLEAR clears both text filter and layer filter. */
      SDL_strlcpy(s->tree_filter, "Stage04", sizeof(s->tree_filter));
      s->active_layer_filter = 0;
      editor_activate(s, (Hit){.action = TREE_SEARCH_CLEAR, .index = 0});
      ok = ok && s->tree_filter[0] == '\0' && s->active_layer_filter == -1 &&
           !s->searching_tree;
    }
    if (s) {
      mt_editor_app_shutdown(&s->app);
      studio_edit_free(s);
      studio_runtime_shutdown(s);
      SDL_free(s->tree_workspace);
      SDL_free(s->multi_sel);
      SDL_free(s->tree_collapsed);
      SDL_free(s->locked_ids);
      free(s);
    }
  }
  if (ok)
    puts("STUDIO_OUTLINER_LAYOUT_D174_OK widths=4 depths=5 non_overlap=1 "
         "kb_tree=1 negative=1");
  return ok;
}

static bool check_inspector_scope_d175(void) {
  /* Negative / NULL boundary checks leave output untouched. */
  StudioInspectorScopeSummary sentinel = {.mode = STUDIO_INSPECTOR_SCOPE_MULTI,
                                          .selected_count = 77};
  StudioInspectorScopeSummary copy = sentinel;
  bool ok = !studio_inspector_resolve_scope(nullptr, nullptr, &copy) &&
            copy.selected_count == 77 &&
            !studio_inspector_rule_matches_node(nullptr, 1U) &&
            !studio_inspector_rule_is_scene_wide(nullptr);

  Studio *s = calloc(1, sizeof *s);
  ok = ok && s != nullptr && studio_edit_init(s) &&
       mt_editor_app_init_empty(&s->app, 960U, 660U) == MT_SUCCESS;
  if (ok) {
    s->drag_asset = -1;
    s->selected_asset = -1;
    s->selected_atlas = -1;
    s->field = -1;
    s->edit_field = -1;
    s->active_layer_filter = -1;
    studio_apply_layout(s);

    /* 1. Empty scene (0 objects, selected == SIZE_MAX) -> Project/Scene scope.
     */
    StudioInspectorScopeSummary sc = {0};
    ok = studio_inspector_resolve_scope(s, &s->app.scene, &sc) &&
         sc.mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE &&
         sc.selected_count == 0 && sc.primary_node_id == 0U &&
         sc.scene_node_count == 0U && sc.rules.bound_rule_count == 0 &&
         sc.rules.total_project_rules == 0;

    /* 2. Add 3 objects (A=10, B=20, C=30) and 4 rules:
     *    - r0: Input Move on A (source=10)
     *    - r1: Collide A -> B (source=10, target=20)
     *    - r2: Timer scene-wide (source=0)
     *    - r3: Timer on A (source=10)
     */
    MtEditorNode a = {
        .id = 10U, .visible = true, .transform = {.scale = {1, 1}}};
    MtEditorNode b = {
        .id = 20U, .visible = true, .transform = {.scale = {1, 1}}};
    MtEditorNode c = {
        .id = 30U, .visible = true, .transform = {.scale = {1, 1}}};
    SDL_strlcpy(a.name, "PlayerA", sizeof(a.name));
    SDL_strlcpy(b.name, "GoalB", sizeof(b.name));
    SDL_strlcpy(c.name, "PropC", sizeof(c.name));
    ok = ok && mt_editor_scene_add(&s->app.scene, a) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, b) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, c) == MT_SUCCESS;
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                      .effect = SR_ACT_MOVE,
                                      .source_id = 10U,
                                      .speed = 3.0f};
    s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                      .effect = SR_ACT_ADD_SCORE,
                                      .source_id = 10U,
                                      .target_id = 20U};
    s->studio_rules[2] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_SWITCH_SCENE,
                                      .source_id = 0U,
                                      .interval_ms = 500U,
                                      .payload = "restart"};
    s->studio_rules[3] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_ADD_SCORE,
                                      .source_id = 10U,
                                      .interval_ms = 250U};
    s->studio_rule_count = 4;

    /* No selection on populated scene -> Project / Scene scope with 1
     * scene-wide rule out of 4 total project rules. */
    s->app.selected = SIZE_MAX;
    ok = ok && studio_inspector_resolve_scope(s, &s->app.scene, &sc) &&
         sc.mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE &&
         sc.selected_count == 0 && sc.scene_node_count == 3U &&
         sc.rules.total_project_rules == 4 && sc.rules.scene_wide_count == 1 &&
         sc.rules.bound_rule_count == 1 && sc.rules.count == 1 &&
         sc.rules.indices[0] == 2;

    /* Select A (id=10): sees ONLY r0, r1, r3 (3 rules); scene-wide r2 excluded.
     */
    s->app.selected = 0U;
    ok = ok && studio_inspector_resolve_scope(s, &s->app.scene, &sc) &&
         sc.mode == STUDIO_INSPECTOR_SCOPE_SINGLE && sc.selected_count == 1 &&
         sc.primary_node_id == 10U && sc.rules.bound_rule_count == 3 &&
         sc.rules.count == 3 && sc.rules.indices[0] == 0 &&
         sc.rules.indices[1] == 1 && sc.rules.indices[2] == 3;

    /* Select B (id=20): sees ONLY collide r1 (1 rule); A's rules & scene-wide
     * r2 excluded. */
    s->app.selected = 1U;
    ok = ok && studio_inspector_resolve_scope(s, &s->app.scene, &sc) &&
         sc.mode == STUDIO_INSPECTOR_SCOPE_SINGLE && sc.selected_count == 1 &&
         sc.primary_node_id == 20U && sc.rules.bound_rule_count == 1 &&
         sc.rules.count == 1 && sc.rules.indices[0] == 1;

    /* Select C (id=30): sees 0 rules (no other object's or scene-wide rules).
     */
    s->app.selected = 2U;
    ok = ok && studio_inspector_resolve_scope(s, &s->app.scene, &sc) &&
         sc.mode == STUDIO_INSPECTOR_SCOPE_SINGLE && sc.selected_count == 1 &&
         sc.primary_node_id == 30U && sc.rules.bound_rule_count == 0 &&
         sc.rules.count == 0;

    /* Negative: node_id == 0 never matches object rules. */
    ok = ok && !studio_inspector_rule_matches_node(&s->studio_rules[2], 0U);

    /* Multi-selection with a stale/non-existent ID (999) ignores stale IDs and
     * reports exact valid count (2: A + B). */
    s->app.selected = 0U;
    studio_sel_clear(s);
    studio_sel_toggle(s, 10U);
    studio_sel_toggle(s, 20U);
    studio_sel_toggle(s, 999U);
    ok = ok && studio_inspector_resolve_scope(s, &s->app.scene, &sc) &&
         sc.mode == STUDIO_INSPECTOR_SCOPE_MULTI && sc.selected_count == 2 &&
         sc.primary_node_id == 10U && sc.rules.bound_rule_count == 3;

    /* Summary formatter handles valid and broken rules cleanly. */
    char sum[96] = {0};
    studio_inspector_format_rule_summary(&s->studio_rules[1], &s->app.scene,
                                         10U, sum, sizeof(sum));
    ok = ok && SDL_strstr(sum, "GoalB") != nullptr &&
         SDL_strstr(sum, "[!]") == nullptr;
    StudioRule broken = {.trigger = SR_TRIG_COLLIDE,
                         .effect = SR_ACT_ADD_SCORE,
                         .source_id = 10U,
                         .target_id = 9999U};
    studio_inspector_format_rule_summary(&broken, &s->app.scene, 10U, sum,
                                         sizeof(sum));
    ok = ok && SDL_strncmp(sum, "[!]", 3) == 0;
  }

  if (s) {
    mt_editor_app_shutdown(&s->app);
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }
  if (ok)
    puts("STUDIO_INSPECTOR_SCOPE_D175_OK empty=1 project_scope=1 "
         "rule_filter=1 multi=1 negative=1");
  return ok;
}

static bool rect_disjoint_d176(MtRect a, MtRect b) {
  return a.x + a.width <= b.x + 0.5f || b.x + b.width <= a.x + 0.5f ||
         a.y + a.height <= b.y + 0.5f || b.y + b.height <= a.y + 0.5f;
}

static bool rect_inside_d176(MtRect inner, MtRect outer) {
  return inner.x >= outer.x - 0.5f && inner.y >= outer.y - 0.5f &&
         inner.x + inner.width <= outer.x + outer.width + 0.5f &&
         inner.y + inner.height <= outer.y + outer.height + 0.5f;
}

static bool check_drawer_tabs_and_assets_layout_d176(void) {
  /* 1) Positive layout verification across normal (1040px), compact (708px),
   *    and minimum (608px) drawer widths with and without search/paging. */
  static const struct {
    float w;
    float h;
    float nav_w;
    bool search;
    bool scroll;
  } kCases[5] = {
      {1040.0f, 240.0f, 196.0f, false, false},
      {1040.0f, 240.0f, 196.0f, true, true},
      {708.0f, 220.0f, 176.0f, false, false},
      {708.0f, 220.0f, 176.0f, true, true},
      {608.0f, 154.0f, 176.0f, true, true},
  };
  bool ok = true;
  for (size_t c = 0; ok && c < SDL_arraysize(kCases); ++c) {
    const MtRect panel = {0.0f, 400.0f, kCases[c].w, kCases[c].h};
    const StudioDrawerAssetsSpec spec = {
        .panel_rect = panel,
        .tab_bar_h = 30.0f,
        .folder_nav_w = kCases[c].nav_w,
        .toolbar_h = 30.0f,
        .has_search_text = kCases[c].search,
        .scrollable = kCases[c].scroll,
        .filter_widths = {36.0f, 58.0f, 50.0f}};
    StudioDrawerAssetsGeom g = {0};
    ok = studio_drawer_assets_layout(spec, &g) &&
         rect_inside_d176(g.folder_pane, panel) &&
         rect_inside_d176(g.toolbar_rect, panel) &&
         rect_inside_d176(g.file_area_rect, panel) &&
         rect_inside_d176(g.type_filter_rect, g.toolbar_rect) &&
         rect_inside_d176(g.search_rect, g.toolbar_rect) &&
         rect_disjoint_d176(g.folder_pane, g.toolbar_rect) &&
         rect_disjoint_d176(g.folder_pane, g.file_area_rect) &&
         rect_disjoint_d176(g.toolbar_rect, g.file_area_rect) &&
         rect_disjoint_d176(g.type_filter_rect, g.search_rect) &&
         rect_disjoint_d176(g.type_btn_rects[0], g.type_btn_rects[1]) &&
         rect_disjoint_d176(g.type_btn_rects[1], g.type_btn_rects[2]);
    if (ok && kCases[c].search)
      ok = g.search_clear_rect.width > 0.0f &&
           rect_inside_d176(g.search_clear_rect, g.toolbar_rect) &&
           rect_disjoint_d176(g.search_rect, g.search_clear_rect);
    if (ok && kCases[c].scroll)
      ok = g.page_prev_rect.width > 0.0f && g.page_next_rect.width > 0.0f &&
           rect_disjoint_d176(g.page_prev_rect, g.page_next_rect) &&
           rect_disjoint_d176(g.search_rect, g.page_prev_rect);
    if (ok && g.hint_rect.width > 0.0f)
      ok = rect_disjoint_d176(g.search_rect, g.hint_rect) &&
           (!kCases[c].scroll ||
            rect_disjoint_d176(g.hint_rect, g.page_prev_rect));
  }

  /* 2) Negative layout checks leave output untouched. */
  if (ok) {
    StudioDrawerAssetsGeom sentinel = {
        .folder_pane = {9.0f, 9.0f, 99.0f, 99.0f}};
    StudioDrawerAssetsGeom copy = sentinel;
    ok =
        !studio_drawer_assets_layout((StudioDrawerAssetsSpec){0}, nullptr) &&
        !studio_drawer_assets_layout(
            (StudioDrawerAssetsSpec){.panel_rect = {0.0f, 0.0f, 200.0f, 200.0f},
                                     .tab_bar_h = 30.0f,
                                     .folder_nav_w = 176.0f,
                                     .toolbar_h = 30.0f},
            &copy) &&
        copy.folder_pane.width == 99.0f &&
        !studio_drawer_assets_layout(
            (StudioDrawerAssetsSpec){.panel_rect = {NAN, 0.0f, 708.0f, 220.0f},
                                     .tab_bar_h = 30.0f,
                                     .folder_nav_w = 176.0f,
                                     .toolbar_h = 30.0f},
            &copy) &&
        copy.folder_pane.width == 99.0f;
  }

  /* 3) Independent 5-tab switching, Assets type filter retention, Alt+1..5,
   *    collapse-on-reclick, and invalid tab index rejection. */
  if (ok) {
    Studio *s = calloc(1, sizeof *s);
    ok = s != nullptr && studio_edit_init(s) &&
         mt_editor_app_init_empty(&s->app, 960U, 660U) == MT_SUCCESS;
    if (ok) {
      s->drag_asset = -1;
      s->selected_asset = -1;
      s->selected_atlas = -1;
      s->field = -1;
      s->edit_field = -1;
      s->active_layer_filter = -1;
      s->hide_bottom = true;
      studio_apply_layout(s);

      /* Negative tab indices rejected safely. */
      ok = !studio_drawer_tab_activate(s, -1) &&
           !studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_COUNT) &&
           !studio_drawer_tab_select(s, (StudioBottomTab)99) && s->hide_bottom;

      /* Open Assets and pick Audio filter (2), switch through Rules, Animation,
       * Systems, Console, then return to Assets -> Audio filter preserved! */
      ok = ok && studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_ASSETS) &&
           !s->hide_bottom &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_ASSETS;
      editor_activate(s, (Hit){.action = FILTER, .index = 2});
      ok = ok && s->filter == 2 && s->edit->asset_type_filter == 2 &&
           studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_RULES) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_RULES &&
           s->filter == 6 && !s->show_log &&
           studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_ANIMATION) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_ANIMATION &&
           s->filter == 4 && !s->show_log &&
           studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_SYSTEMS) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_SYSTEMS &&
           s->filter == 5 && !s->show_log &&
           studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_CONSOLE) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_CONSOLE &&
           s->show_log &&
           studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_ASSETS) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_ASSETS &&
           s->filter == 2 && !s->show_log;

      /* Clicking active tab again collapses bottom panel. */
      ok = ok && studio_drawer_tab_activate(s, STUDIO_BOTTOM_TAB_ASSETS) &&
           s->hide_bottom;

      /* Alt+1..5 direct keyboard tab selection opens and switches cleanly. */
      ok = ok && editor_key(s, SDLK_2, SDL_KMOD_ALT) && !s->hide_bottom &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_RULES &&
           editor_key(s, SDLK_3, SDL_KMOD_ALT) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_ANIMATION &&
           editor_key(s, SDLK_4, SDL_KMOD_ALT) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_SYSTEMS &&
           editor_key(s, SDLK_5, SDL_KMOD_ALT) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_CONSOLE &&
           editor_key(s, SDLK_1, SDL_KMOD_ALT) &&
           studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_ASSETS &&
           s->filter == 2;
    }
    if (s) {
      mt_editor_app_shutdown(&s->app);
      studio_edit_free(s);
      studio_runtime_shutdown(s);
      SDL_free(s->tree_workspace);
      SDL_free(s->multi_sel);
      SDL_free(s->tree_collapsed);
      SDL_free(s->locked_ids);
      free(s);
    }
  }
  if (ok)
    puts("STUDIO_DRAWER_TABS_D176_OK tabs=5 assets_split=1 alt_keys=5 "
         "filter_retain=1 negative=1");
  return ok;
}

static bool check_rule_authoring_d177(void) {
  Studio *s = calloc(1, sizeof *s);
  bool ok = s != nullptr && studio_edit_init(s) &&
            mt_editor_app_init_empty(&s->app, 1360U, 824U) == MT_SUCCESS;
  if (ok) {
    s->drag_asset = -1;
    s->selected_asset = -1;
    s->selected_atlas = -1;
    s->field = -1;
    s->edit_field = -1;
    s->active_layer_filter = -1;
    studio_apply_layout(s);

    /* Add two scene nodes and two typed variables (INT64 + BOOL). */
    const uint64_t id1 = 1U, id2 = 2U;
    MtEditorNode n1 = {
        .id = id1, .name = "Hero", .transform = {.scale = {1.0f, 1.0f}}};
    MtEditorNode n2 = {
        .id = id2, .name = "Coin", .transform = {.scale = {1.0f, 1.0f}}};
    uint64_t v_score = 0U, v_flag = 0U;
    ok = mt_editor_scene_add(&s->app.scene, n1) == MT_SUCCESS &&
         mt_editor_scene_add(&s->app.scene, n2) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.scope = MT_VAR_SCOPE_SCENE,
                                    .type = MT_VAR_INT64,
                                    .name = "score",
                                    .initial_value = mt_var_value_int64(10)},
                       &v_score) == MT_SUCCESS &&
         mt_var_define(&s->var_store,
                       &(MtVarSpec){.scope = MT_VAR_SCOPE_PROJECT,
                                    .type = MT_VAR_BOOL,
                                    .name = "has_key",
                                    .initial_value = mt_var_value_bool(false),
                                    .persistent = true},
                       &v_flag) == MT_SUCCESS;
    s->app.selected = 0U;
    studio_sys_hist_reset(s);
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0);

    /* 1) Single unified Add Rule flow (shared by Inspector & Rules tab). */
    ok = ok && studio_rule_authoring_add(s, true) &&
         s->studio_rule_count == 1 && s->edit->selected_rule == 0 &&
         s->edit->rule_editor_open &&
         studio_bottom_active_tab(s) == STUDIO_BOTTOM_TAB_RULES;

    /* 2) Direct Event / Condition / Action editing + single-step Ctrl+Z/Y. */
    ok = ok && studio_rule_cycle_trigger(s, 0) &&
         s->studio_rules[0].trigger == SR_TRIG_VAR_CHANGED &&
         s->studio_rules[0].condition.kind == MT_RULE_COND_VAR &&
         s->studio_rules[0].condition.var_id == v_score &&
         studio_rule_cycle_cond_var(s, 0) &&
         s->studio_rules[0].condition.var_id == v_flag &&
         s->studio_rules[0].condition.value_type == MT_VAR_BOOL &&
         studio_rule_cycle_cond_op(s, 0) &&
         s->studio_rules[0].condition.op == MT_RULE_CMP_NE &&
         studio_rule_step_cond_value(s, 0) &&
         s->studio_rules[0].condition.int_value == 0 &&
         studio_rule_cycle_effect(s, 0) &&
         s->studio_rules[0].effect == SR_ACT_SET_VAR;

    /* Undo effect change -> back to ADD_SCORE, then Redo -> SET_VAR. */
    ok = ok && editor_key(s, SDLK_Z, SDL_KMOD_CTRL) &&
         s->studio_rules[0].effect == SR_ACT_ADD_SCORE &&
         editor_key(s, SDLK_Y, SDL_KMOD_CTRL) &&
         s->studio_rules[0].effect == SR_ACT_SET_VAR;

    /* 3) Negative / invalid target detection (non-color textual diagnostics).
     */
    StudioRuleDiag d = {0};
    ok = ok &&
         studio_rule_validate(s, &s->app.scene, &s->studio_rules[0], &d) &&
         d.ok && d.kind == STUDIO_RULE_DIAG_OK;

    /* 3a) Deleted variable ID -> MISSING_VAR + repairable. */
    StudioRule broken = s->studio_rules[0];
    broken.condition.var_id = 9999U;
    ok = ok && !studio_rule_validate(s, &s->app.scene, &broken, &d) && !d.ok &&
         d.kind == STUDIO_RULE_DIAG_MISSING_VAR && d.repairable &&
         SDL_strncmp(d.summary, "[!] ", 4) == 0;

    /* 3b) Variable type mismatch -> VAR_TYPE_MISMATCH + repairable. */
    broken = s->studio_rules[0];
    broken.condition.var_id = v_flag;
    broken.condition.value_type = MT_VAR_INT64;
    ok = ok && !studio_rule_validate(s, &s->app.scene, &broken, &d) && !d.ok &&
         d.kind == STUDIO_RULE_DIAG_VAR_TYPE_MISMATCH && d.repairable &&
         SDL_strncmp(d.summary, "[!] ", 4) == 0;

    /* 3c) Missing collide target node -> MISSING_TARGET + repairable. */
    StudioRule col_bad = {.trigger = SR_TRIG_COLLIDE,
                          .effect = SR_ACT_ADD_SCORE,
                          .source_id = id1,
                          .target_id = 8888U};
    ok = ok && !studio_rule_validate(s, &s->app.scene, &col_bad, &d) && !d.ok &&
         d.kind == STUDIO_RULE_DIAG_MISSING_TARGET && d.repairable &&
         SDL_strstr(d.summary, "[!] Missing target") != NULL;

    /* 3d) Missing source node -> MISSING_SOURCE + repairable. */
    StudioRule src_bad = {.trigger = SR_TRIG_INPUT,
                          .effect = SR_ACT_MOVE,
                          .source_id = 7777U,
                          .speed = 3.0f};
    ok = ok && !studio_rule_validate(s, &s->app.scene, &src_bad, &d) && !d.ok &&
         d.kind == STUDIO_RULE_DIAG_MISSING_SOURCE && d.repairable &&
         SDL_strstr(d.summary, "[!] Missing source") != NULL;

    /* 3e) Repair broken collide target in-place, then Ctrl+Z / Ctrl+Y. */
    s->studio_rules[0] = col_bad;
    editor_record(s);
    ok = ok && studio_rule_fix_target(s, 0) &&
         s->studio_rules[0].target_id == id2 &&
         studio_rule_validate(s, &s->app.scene, &s->studio_rules[0], &d) &&
         d.ok && editor_key(s, SDLK_Z, SDL_KMOD_CTRL) &&
         s->studio_rules[0].target_id == 8888U &&
         editor_key(s, SDLK_Y, SDL_KMOD_CTRL) &&
         s->studio_rules[0].target_id == id2;

    /* 4) Reject out-of-bounds rule indices safely without mutating state. */
    ok = ok && !studio_rule_cycle_trigger(s, -1) &&
         !studio_rule_cycle_trigger(s, 99) &&
         !studio_rule_toggle_cond_mode(s, -1) &&
         !studio_rule_cycle_effect(s, 99) && !studio_rule_fix_target(s, -1) &&
         !studio_rule_authoring_select(s, 99, false);

    /* 5) Delete rule + single-step Ctrl+Z restores it + Ctrl+Y deletes again.
     */
    editor_delete_rule(s, 0);
    ok = ok && s->studio_rule_count == 0 &&
         editor_key(s, SDLK_Z, SDL_KMOD_CTRL) && s->studio_rule_count == 1 &&
         s->studio_rules[0].target_id == id2 &&
         editor_key(s, SDLK_Y, SDL_KMOD_CTRL) && s->studio_rule_count == 0;
  }
  if (s) {
    mt_editor_app_shutdown(&s->app);
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }
  if (ok)
    puts("STUDIO_RULE_AUTHORING_D177_OK unified_add=1 edit_eca=1 "
         "invalid_diag=4 fix=1 undo_redo=1 negative=1");
  return ok;
}

static bool check_vars_and_hud_bindings_d178(void) {
  Studio *s = calloc(1, sizeof *s);
  bool ok = s != nullptr && studio_edit_init(s) &&
            mt_editor_app_init_empty(&s->app, 1360U, 824U) == MT_SUCCESS;
  if (ok) {
    s->drag_asset = -1;
    s->selected_asset = -1;
    s->selected_atlas = -1;
    s->field = -1;
    s->edit_field = -1;
    s->active_layer_filter = -1;
    studio_apply_layout(s);
    studio_sys_hist_reset(s);
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0);

    /* 1) Negative: NODE-scoped variable rejected cleanly when no node selected.
     */
    s->edit->var_draft_type = (int)MT_VAR_INT64;
    s->edit->var_draft_scope = (int)MT_VAR_SCOPE_NODE;
    s->edit->var_draft_persist = true;
    ok = !studio_vars_panel_add(s, NULL) && s->var_store.count == 0U;

    /* Add a scene node so NODE scope succeeds too. */
    const uint64_t hero_id = 11U;
    MtEditorNode hero = {
        .id = hero_id, .name = "Hero", .transform = {.scale = {1.0f, 1.0f}}};
    ok = ok && mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS;
    s->app.selected = 0U;
    studio_sys_hist_reset(s);
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0);

    /* 2) Create all 4 types (BOOL, INT64, FLOAT, STRING) across all 3 scopes
     *    (PROJECT, SCENE, NODE) with persistent + session-only flags. */
    uint64_t id_bool = 0U, id_int = 0U, id_float = 0U, id_str = 0U;
    s->edit->var_draft_type = (int)MT_VAR_BOOL;
    s->edit->var_draft_scope = (int)MT_VAR_SCOPE_PROJECT;
    s->edit->var_draft_persist = true;
    ok = ok && studio_vars_panel_add(s, &id_bool);

    s->edit->var_draft_type = (int)MT_VAR_INT64;
    s->edit->var_draft_scope = (int)MT_VAR_SCOPE_SCENE;
    s->edit->var_draft_persist = true;
    ok = ok && studio_vars_panel_add(s, &id_int);

    s->edit->var_draft_type = (int)MT_VAR_FLOAT;
    s->edit->var_draft_scope = (int)MT_VAR_SCOPE_NODE;
    s->edit->var_draft_persist = false;
    ok = ok && studio_vars_panel_add(s, &id_float);

    s->edit->var_draft_type = (int)MT_VAR_STRING;
    s->edit->var_draft_scope = (int)MT_VAR_SCOPE_PROJECT;
    s->edit->var_draft_persist = true;
    ok = ok && studio_vars_panel_add(s, &id_str);

    const MtVarEntry *vb = mt_var_get(&s->var_store, id_bool);
    const MtVarEntry *vi = mt_var_get(&s->var_store, id_int);
    const MtVarEntry *vf = mt_var_get(&s->var_store, id_float);
    const MtVarEntry *vs = mt_var_get(&s->var_store, id_str);
    ok = ok && s->var_store.count == 4U && vb && vb->type == MT_VAR_BOOL &&
         vb->scope == MT_VAR_SCOPE_PROJECT && vb->persistent && vi &&
         vi->type == MT_VAR_INT64 && vi->scope == MT_VAR_SCOPE_SCENE &&
         vi->persistent && vf && vf->type == MT_VAR_FLOAT &&
         vf->scope == MT_VAR_SCOPE_NODE && vf->owner_node_id == hero_id &&
         !vf->persistent && vs && vs->type == MT_VAR_STRING &&
         vs->scope == MT_VAR_SCOPE_PROJECT && vs->persistent;

    /* 3) Value edit, persistence toggle, rename (ID preserved), Ctrl+Z/Y. */
    s->edit->selected_var_idx = 1; /* INT64 var */
    ok = ok && studio_vars_hud_activate(s, (Hit){.action = VAR_VAL_INC}) &&
         mt_var_get(&s->var_store, id_int)->current_value.as_int64 == 20 &&
         studio_vars_hud_activate(s, (Hit){.action = VAR_RENAME}) &&
         mt_var_get(&s->var_store, id_int) != NULL &&
         SDL_strstr(mt_var_get(&s->var_store, id_int)->name, "_r1") != NULL &&
         editor_key(s, SDLK_Z, SDL_KMOD_CTRL) &&
         SDL_strstr(mt_var_get(&s->var_store, id_int)->name, "_r1") == NULL &&
         editor_key(s, SDLK_Y, SDL_KMOD_CTRL) &&
         SDL_strstr(mt_var_get(&s->var_store, id_int)->name, "_r1") != NULL;

    /* 4) HUD Bindings: Text ({value}), Bar (min..max), Visible (BOOL) live
     *    preview + mathot-vars-v1 / mathot-ui-v2 persistence round-trip. */
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 0}); /* Bar id=1 */
    editor_activate(s, (Hit){.action = SYS_UI_ADD, .index = 3}); /* Lbl id=2 */
    ok = ok && s->game_ui.count == 2;
    const uint32_t bar_id = s->game_ui.items[0].id;
    const uint32_t lbl_id = s->game_ui.items[1].id;
    s->game_ui.items[1].action[0] = '\0';
    const size_t expected_vars = s->var_store.count;

    MtHudBinding b_text = {.widget_id = lbl_id,
                           .kind = MT_HUD_BIND_TEXT,
                           .var_id = id_int,
                           .format = "HP: {value}"};
    MtHudBinding b_bar = {
        .widget_id = bar_id,
        .kind = MT_HUD_BIND_BAR,
        .var_id = id_int,
        .bar_range = {.min_value = 0.0f, .max_value = 100.0f}};
    MtHudBinding b_vis = {.widget_id = bar_id,
                          .kind = MT_HUD_BIND_VISIBLE,
                          .var_id = id_bool,
                          .vis_mode = MT_HUD_VIS_BOOL};
    ok = ok && mt_hud_bank_set(&s->game_ui.bindings, &b_text) == MT_SUCCESS &&
         mt_hud_bank_set(&s->game_ui.bindings, &b_bar) == MT_SUCCESS &&
         mt_hud_bank_set(&s->game_ui.bindings, &b_vis) == MT_SUCCESS;
    studio_sync_hud_bindings(s);
    ok = ok && SDL_strcmp(s->game_ui.items[1].text, "HP: 20") == 0 &&
         fabsf(s->game_ui.items[0].value - 20.0f) < 0.01f &&
         s->game_ui.items[0].visible;

    /* Flip BOOL variable -> bar visibility updates immediately to false! */
    s->edit->selected_var_idx = 0; /* BOOL var */
    ok = ok && studio_vars_hud_activate(s, (Hit){.action = VAR_VAL_INC}) &&
         !mt_var_get(&s->var_store, id_bool)->current_value.as_bool &&
         !s->game_ui.items[0].visible;

    /* Save & reload mathot-vars-v1 (.vars) and mathot-ui-v2 (.ui). */
    {
      const char *base = "mathot_d178_vars_hud_tmp.mtscene";
      MtVarStore reloaded_vars;
      mt_var_store_init(&reloaded_vars);
      StudioGameUiBank reloaded_ui;
      studio_game_ui_init(&reloaded_ui);
      const bool saved =
          studio_vars_save(&s->var_store, base) &&
          studio_game_ui_save(&s->game_ui, base) &&
          studio_vars_load(&reloaded_vars, base) == 1 &&
          studio_game_ui_load(&reloaded_ui, base) == 1 &&
          reloaded_vars.count == expected_vars &&
          mt_var_get(&reloaded_vars, id_bool) != NULL &&
          mt_var_get(&reloaded_vars, id_int) != NULL &&
          mt_var_get(&reloaded_vars, id_float) != NULL &&
          mt_var_get(&reloaded_vars, id_str) != NULL &&
          reloaded_ui.format_version == 2U &&
          reloaded_ui.bindings.count == 3U &&
          studio_game_ui_eval_bindings(&reloaded_ui, &reloaded_vars) == 3U &&
          SDL_strcmp(reloaded_ui.items[1].text, "HP: 20") == 0 &&
          !reloaded_ui.items[0].visible;
      studio_game_ui_free(&reloaded_ui);
      (void)remove("mathot_d178_vars_hud_tmp.mtscene.vars");
      (void)remove("mathot_d178_vars_hud_tmp.mtscene.ui");
      ok = ok && saved;
    }

    /* 5) Negative: Type-mismatched Bar binding (STRING -> BAR) & broken missing
     *    var ID trigger diagnostics, and one-click repair fixes both cleanly!
     */
    MtHudBinding bad_type = b_bar;
    bad_type.var_id = id_str;
    SDL_strlcpy(bad_type.var_name, mt_var_get(&s->var_store, id_str)->name,
                sizeof(bad_type.var_name));
    MtHudEvalOut ev = {0};
    MtHudDiag dg = {0};
    ok = ok && mt_hud_bank_set(&s->game_ui.bindings, &bad_type) == MT_SUCCESS &&
         mt_hud_eval_binding(&bad_type, &s->var_store, NULL, &ev, &dg) !=
             MT_SUCCESS &&
         dg.diag_kind == MT_HUD_DIAG_TYPE_MISMATCH;
    editor_diagnose_scene(s);
    ok = ok && s->edit->diag_count >= 1 && studio_hud_panel_repair(s) &&
         s->game_ui.bindings.diag_count == 0U;

    /* Missing variable after deleting bound variable -> diagnosed + repaired.
     */
    s->edit->selected_var_idx = 1; /* INT64 var */
    ok = ok && studio_vars_hud_activate(s, (Hit){.action = VAR_DELETE}) &&
         mt_var_get(&s->var_store, id_int) == NULL &&
         s->game_ui.bindings.diag_count == 2U && studio_hud_panel_repair(s) &&
         studio_hud_panel_repair(s) && s->game_ui.bindings.diag_count == 0U;
  }
  if (s) {
    mt_editor_app_shutdown(&s->app);
    studio_edit_free(s);
    studio_runtime_shutdown(s);
    SDL_free(s->tree_workspace);
    SDL_free(s->multi_sel);
    SDL_free(s->tree_collapsed);
    SDL_free(s->locked_ids);
    free(s);
  }
  if (ok)
    puts("STUDIO_VARS_HUD_D178_OK types=4 scopes=3 persist=1 live_preview=1 "
         "v1_v2_io=1 broken_diag=2 repair=1 undo_redo=1");
  return ok;
}

bool studio_foundation_test_systems(void) {
  return check_live_systems_integration() && check_undo_and_play_restore() &&
         check_c23_sdk_live_compile_reload() &&
         check_pak_unpack_and_security() && check_collect_rule_sim() &&
         check_atlas_slicer_76() && check_particles_camera_d14() &&
         check_tilemap_studio_d21() && check_physics_ccd_controllers_d22() &&
         check_physics_debug_draw_d23() && check_timeline_events_parity_d31() &&
         check_audio_mixer_studio_d32() && check_empty_boot_and_hub_d151() &&
         check_hud_bindings_same_frame_d155() &&
         check_sample_data_driven_d156() &&
         check_legacy_migration_zero_write_rollback_d157() &&
         check_persistent_vars_save_parity_d158() &&
         check_asset_import_meta_d161() && check_theme_metrics_layout_d173() &&
         check_outliner_row_layout_d174() && check_inspector_scope_d175() &&
         check_drawer_tabs_and_assets_layout_d176() &&
         check_rule_authoring_d177() && check_vars_and_hud_bindings_d178();
}
